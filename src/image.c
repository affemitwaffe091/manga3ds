#include "image.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <limits.h>
#include <stdbool.h>
#include <jpeglib.h>
#include <png.h>
#include <webp/decode.h>
#ifdef MANGA_AVIF
#include <avif/avif.h>
#endif
#define ENCODED_MAX (4u*1024u*1024u)
#define SOURCE_SIDE 32768u
#define SOURCE_PIXELS (48u*1024u*1024u)
#define OUTPUT_PIXELS (8u*1024u*1024u)
MangaImageLimit manga_image_limit(int newer){return (MangaImageLimit){newer?1600u:1000u,newer?16384u:8192u,newer?3000000u:1400000u,newer?24u:8u};}
void manga_image_free(MangaImage *im){if(im){free(im->rgb);memset(im,0,sizeof(*im));}}
static int fail(char err[128],const char *s){snprintf(err,128,"%s",s);return -1;}
static int source_ok(unsigned w,unsigned h){return w&&h&&w<=SOURCE_SIDE&&h<=SOURCE_SIDE&&(uint64_t)w*h<=SOURCE_PIXELS;}
static int fit(unsigned w,unsigned h,MangaImageLimit l,unsigned *ow,unsigned *oh){
 if(!source_ok(w,h)||!l.max_w||!l.max_h||!l.max_pixels||l.max_pixels>OUTPUT_PIXELS)return -1;
 unsigned lo=1,hi=w>h?w:h,best=0,large=hi;
 while(lo<=hi){unsigned mid=lo+(hi-lo)/2;
  unsigned x=(unsigned)((uint64_t)w*mid/large),y=(unsigned)((uint64_t)h*mid/large);if(!x)x=1;if(!y)y=1;
  if(x<=l.max_w&&y<=l.max_h&&(uint64_t)x*y<=l.max_pixels){best=mid;lo=mid+1;}else hi=mid-1;
 }
 if(!best)return -1;
 *ow=(unsigned)((uint64_t)w*best/large);*oh=(unsigned)((uint64_t)h*best/large);if(!*ow)*ow=1;if(!*oh)*oh=1;return 0;
}
static int alloc_image(MangaImage *im,unsigned w,unsigned h){
 if(!w||!h||(uint64_t)w*h>OUTPUT_PIXELS)return -1;
 im->rgb=malloc((size_t)w*h*3);if(!im->rgb)return -1;im->w=w;im->h=h;return 0;
}
static void sample_row(MangaImage *im,const uint8_t *row,unsigned sw,unsigned sh,unsigned sy,unsigned *next){
 while(*next<im->h&&(uint64_t)(*next)*sh/im->h==sy){
  uint8_t *dst=im->rgb+(size_t)(*next)*im->w*3;
  if(sw==im->w)memcpy(dst,row,(size_t)sw*3);
  else{
   /* Incremental nearest-neighbour mapping, identical to floor(x*sw/w).
    * Avoid 64-bit division per pixel on ARM11. */
   unsigned sx=0,rem=0,step=sw/im->w,extra=sw%im->w;
   for(unsigned x=0;x<im->w;x++){
    const uint8_t *p=row+3*sx;
    dst[3*x]=p[0];dst[3*x+1]=p[1];dst[3*x+2]=p[2];
    sx+=step;rem+=extra;if(rem>=im->w){rem-=im->w;sx++;}
   }
  }
  ++*next;
 }
}
typedef struct {struct jpeg_error_mgr base;jmp_buf jump;char message[JMSG_LENGTH_MAX];} JpegError;
typedef struct {struct jpeg_decompress_struct d;JpegError e;uint8_t *row;MangaImage im;int created;} JpegState;
static void jpeg_die(j_common_ptr c){JpegError *e=(JpegError*)c->err;(*c->err->format_message)(c,e->message);longjmp(e->jump,1);}
static void jpeg_warn(j_common_ptr c,int level){if(level<0)jpeg_die(c);}
static int decode_jpeg(const uint8_t *src,size_t len,MangaImageLimit l,MangaImage *out,char err[128]){
 JpegState *s=calloc(1,sizeof(*s));if(!s)return fail(err,"JPEG state allocation");int rc=-1;
 s->d.err=jpeg_std_error(&s->e.base);s->e.base.error_exit=jpeg_die;s->e.base.emit_message=jpeg_warn;
 if(setjmp(s->e.jump)){
  snprintf(err,128,"JPEG %.72s (%ux%u%s)",s->e.message,(unsigned)s->d.image_width,(unsigned)s->d.image_height,s->d.progressive_mode?", progressive":"");
  goto done;
 }
 jpeg_create_decompress(&s->d);s->created=1;/* libjpeg cannot spill coefficient buffers to disk on 3DS.
  * Keep the existing source pixel cap, allow a larger bounded
  * coefficient working set on the New 3DS reader profile. */
 s->d.mem->max_memory_to_use=(l.jpeg_memory_mib>=24?24L:8L)*1024*1024;
 jpeg_mem_src(&s->d,(unsigned char*)src,len);if(jpeg_read_header(&s->d,TRUE)!=JPEG_HEADER_OK){fail(err,"JPEG header");goto done;}
 unsigned w,h;if(fit(s->d.image_width,s->d.image_height,l,&w,&h)){fail(err,"JPEG dimensions exceed limits");goto done;}
 if(s->d.progressive_mode&&(uint64_t)s->d.image_width*s->d.image_height>4000000u){fail(err,"large progressive JPEG unsupported");goto done;}
 if(s->d.jpeg_color_space==JCS_CMYK||s->d.jpeg_color_space==JCS_YCCK){fail(err,"CMYK JPEG unsupported");goto done;}
 s->d.out_color_space=JCS_RGB;s->d.do_fancy_upsampling=FALSE;s->d.dct_method=JDCT_IFAST;
 for(unsigned den=8;den>=1;den/=2){s->d.scale_num=1;s->d.scale_denom=den;jpeg_calc_output_dimensions(&s->d);if(s->d.output_width>=w&&s->d.output_height>=h)break;}
 jpeg_start_decompress(&s->d);
 unsigned sw=s->d.output_width,sh=s->d.output_height;
 if(!source_ok(sw,sh)||s->d.output_components!=3||alloc_image(&s->im,w,h)){fail(err,"JPEG output allocation");goto done;}
 unsigned next=0;
 if(sw==w&&sh==h){
  /* Decode straight into the final image; no row copies or resampling. */
  while(s->d.output_scanline<sh){
   JSAMPROW row=s->im.rgb+(size_t)s->d.output_scanline*sw*3;
   if(jpeg_read_scanlines(&s->d,&row,1)!=1){fail(err,"JPEG scanline");goto done;}
  }
  next=h;
 }else{
  s->row=malloc((size_t)sw*3);if(!s->row){fail(err,"JPEG row allocation");goto done;}
  while(s->d.output_scanline<sh){unsigned y=s->d.output_scanline;JSAMPROW row=s->row;if(jpeg_read_scanlines(&s->d,&row,1)!=1){fail(err,"JPEG scanline");goto done;}sample_row(&s->im,s->row,sw,sh,y,&next);}
 }
 if(next!=h||!jpeg_finish_decompress(&s->d)){fail(err,"JPEG incomplete");goto done;}
 *out=s->im;memset(&s->im,0,sizeof(s->im));rc=0;
 done:if(s->created)jpeg_destroy_decompress(&s->d);free(s->row);manga_image_free(&s->im);free(s);return rc;
}
typedef struct {const uint8_t *src;size_t len,pos;uint8_t *row;MangaImage im;char *err;} PngState;
static void png_die(png_structp p,png_const_charp message){PngState *s=png_get_error_ptr(p);fail(s->err,message);png_longjmp(p,1);}
static void png_warn(png_structp p,png_const_charp message){(void)p;(void)message;}
static void png_read(png_structp p,png_bytep dst,png_size_t n){PngState *s=png_get_io_ptr(p);if(n>s->len-s->pos)png_error(p,"truncated PNG");memcpy(dst,s->src+s->pos,n);s->pos+=n;}
static int decode_png(const uint8_t *src,size_t len,MangaImageLimit l,MangaImage *out,char err[128]){
 PngState *s=calloc(1,sizeof(*s));if(!s)return fail(err,"PNG state allocation");s->src=src;s->len=len;s->err=err;
 png_structp p=png_create_read_struct(PNG_LIBPNG_VER_STRING,s,png_die,png_warn);if(!p){free(s);return fail(err,"PNG initialization");}
 png_infop info=png_create_info_struct(p);if(!info){png_destroy_read_struct(&p,NULL,NULL);free(s);return fail(err,"PNG info allocation");}
 int rc=-1;if(setjmp(png_jmpbuf(p)))goto done;
 png_set_read_fn(p,s,png_read);png_set_user_limits(p,SOURCE_SIDE,SOURCE_SIDE);
 png_set_chunk_cache_max(p,64);png_set_chunk_malloc_max(p,1024*1024);
 png_read_info(p,info);unsigned sw=png_get_image_width(p,info),sh=png_get_image_height(p,info),w,h;
 if(fit(sw,sh,l,&w,&h)){fail(err,"PNG dimensions exceed limits");goto done;}
 int interlaced=png_get_interlace_type(p,info)!=PNG_INTERLACE_NONE;
 /* Adam7 needs persistent rows across passes. Bound the scratch image
  * separately from the final scaled output. */
 if(interlaced&&(uint64_t)sw*sh>(l.max_pixels<=1400000u?3000000u:6000000u)){
  fail(err,"interlaced PNG dimensions exceed limits");goto done;
 }
 int color=png_get_color_type(p,info),depth=png_get_bit_depth(p,info);
 if(depth==16)png_set_strip_16(p);
 if(color==PNG_COLOR_TYPE_PALETTE)png_set_palette_to_rgb(p);
 if(color==PNG_COLOR_TYPE_GRAY&&depth<8)png_set_expand_gray_1_2_4_to_8(p);
 if(png_get_valid(p,info,PNG_INFO_tRNS))png_set_tRNS_to_alpha(p);
 if(color==PNG_COLOR_TYPE_GRAY||color==PNG_COLOR_TYPE_GRAY_ALPHA)png_set_gray_to_rgb(p);
 png_set_strip_alpha(p);int passes=png_set_interlace_handling(p);png_read_update_info(p,info);
 if(png_get_channels(p,info)!=3||png_get_rowbytes(p,info)!=(size_t)sw*3||alloc_image(&s->im,w,h)){fail(err,"PNG output allocation");goto done;}
 unsigned next=0;
 if(interlaced){
  bool direct=sw==w&&sh==h;
  if(!direct){s->row=calloc((size_t)sw*sh,3);if(!s->row){fail(err,"PNG interlace allocation");goto done;}}
  uint8_t *rows=direct?s->im.rgb:s->row;
  if(direct)memset(rows,0,(size_t)sw*sh*3);
  for(int pass=0;pass<passes;pass++)for(unsigned y=0;y<sh;y++)
   png_read_row(p,rows+(size_t)y*sw*3,NULL);
  if(direct)next=h;
  else for(unsigned y=0;y<sh;y++)sample_row(&s->im,rows+(size_t)y*sw*3,sw,sh,y,&next);
 }else{
  s->row=malloc((size_t)sw*3);if(!s->row){fail(err,"PNG row allocation");goto done;}
  for(unsigned y=0;y<sh;y++){png_read_row(p,s->row,NULL);sample_row(&s->im,s->row,sw,sh,y,&next);}
 }
 png_read_end(p,info);
 if(next!=h){fail(err,"PNG incomplete");goto done;}*out=s->im;memset(&s->im,0,sizeof(s->im));rc=0;
 done:png_destroy_read_struct(&p,&info,NULL);free(s->row);manga_image_free(&s->im);free(s);return rc;
}
static int decode_webp(const uint8_t *src,size_t len,MangaImageLimit l,MangaImage *out,char err[128]){
 WebPDecoderConfig c;if(!WebPInitDecoderConfig(&c))return fail(err,"WebP initialization");
 if(WebPGetFeatures(src,len,&c.input)!=VP8_STATUS_OK)return fail(err,"WebP header");
 unsigned w,h;if(c.input.width<=0||c.input.height<=0||fit((unsigned)c.input.width,(unsigned)c.input.height,l,&w,&h))return fail(err,"WebP dimensions exceed limits");
 if(c.input.has_animation)return fail(err,"animated WebP unsupported");
 if(c.input.format==2&&(uint64_t)c.input.width*c.input.height>4000000u)return fail(err,"large lossless WebP unsupported");
 if(alloc_image(out,w,h))return fail(err,"WebP output allocation");
 c.options.use_scaling=(w!=(unsigned)c.input.width||h!=(unsigned)c.input.height);c.options.scaled_width=w;c.options.scaled_height=h;c.options.use_threads=0;
 c.output.colorspace=MODE_RGB;c.output.is_external_memory=1;c.output.u.RGBA.rgba=out->rgb;c.output.u.RGBA.stride=(int)w*3;c.output.u.RGBA.size=(size_t)w*h*3;
 VP8StatusCode rc=WebPDecode(src,len,&c);WebPFreeDecBuffer(&c.output);if(rc!=VP8_STATUS_OK){manga_image_free(out);return fail(err,"WebP decode failed");}return 0;
}
#ifdef MANGA_AVIF
/* AV1 still images; CPU-only ARMv6 build, no NEON or external conversion.
 * Limit full-resolution decode separately from the final RGB allocation. */
static int decode_avif(const uint8_t *src,size_t len,MangaImageLimit l,MangaImage *out,char err[128]){
 avifDecoder *d=avifDecoderCreate();
 if(!d)return fail(err,"AVIF initialization");
 int rc=-1;unsigned w,h;
 d->codecChoice=AVIF_CODEC_CHOICE_DAV1D;d->maxThreads=1;
 d->ignoreExif=AVIF_TRUE;d->ignoreXMP=AVIF_TRUE;
 d->imageSizeLimit=l.max_pixels<=1400000u?3000000u:6000000u;
 d->imageDimensionLimit=16384;d->imageCountLimit=1;
 avifResult r=avifDecoderSetIOMemory(d,src,len);
 if(r==AVIF_RESULT_OK)r=avifDecoderParse(d);
 if(r!=AVIF_RESULT_OK||d->imageCount!=1){fail(err,r==AVIF_RESULT_OK?"animated AVIF unsupported":avifResultToString(r));goto done;}
 if(fit(d->image->width,d->image->height,l,&w,&h)){fail(err,"AVIF dimensions exceed limits");goto done;}
 r=avifDecoderNextImage(d);
 if(r!=AVIF_RESULT_OK){fail(err,avifResultToString(r));goto done;}
 if(fit(d->image->width,d->image->height,l,&w,&h)){fail(err,"AVIF decoded dimensions exceed limits");goto done;}
 if(w!=d->image->width||h!=d->image->height){
  r=avifImageScale(d->image,w,h,&d->diag);
  if(r!=AVIF_RESULT_OK){fail(err,avifResultToString(r));goto done;}
 }
 if(alloc_image(out,w,h)){fail(err,"AVIF output allocation");goto done;}
 avifRGBImage rgb;avifRGBImageSetDefaults(&rgb,d->image);
 rgb.depth=8;rgb.format=AVIF_RGB_FORMAT_RGB;rgb.ignoreAlpha=AVIF_TRUE;
 rgb.maxThreads=1;rgb.chromaUpsampling=AVIF_CHROMA_UPSAMPLING_NEAREST;
 rgb.pixels=out->rgb;rgb.rowBytes=w*3;
 r=avifImageYUVToRGB(d->image,&rgb);
 if(r!=AVIF_RESULT_OK){fail(err,avifResultToString(r));goto done;}
 rc=0;
 done:avifDecoderDestroy(d);if(rc)manga_image_free(out);return rc;
}
#endif
int manga_image_decode(const uint8_t *src,size_t len,MangaImageLimit l,MangaImage *out,char err[128]){
 if(!out||!err)return -1;
 memset(out,0,sizeof(*out));err[0]=0;if(!src||len<12||len>ENCODED_MAX)return fail(err,"encoded image size exceeds limits");
 if(src[0]==0xff&&src[1]==0xd8)return decode_jpeg(src,len,l,out,err);
 if(!png_sig_cmp(src,0,8))return decode_png(src,len,l,out,err);
 if(!memcmp(src,"RIFF",4)&&!memcmp(src+8,"WEBP",4))return decode_webp(src,len,l,out,err);
#ifdef MANGA_AVIF
 avifROData data={src,len};
 if(avifPeekCompatibleFileType(&data))return decode_avif(src,len,l,out,err);
#endif
 return fail(err,"unsupported image format");
}
