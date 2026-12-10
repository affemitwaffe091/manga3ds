#include "../src/image.h"
#include "../src/viewport.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <limits.h>
static uint8_t *readall(const char *p,size_t *n){FILE *f=fopen(p,"rb");assert(f);assert(!fseek(f,0,SEEK_END));long z=ftell(f);assert(z>0);rewind(f);uint8_t *b=malloc((size_t)z);assert(b&&fread(b,1,(size_t)z,f)==(size_t)z);fclose(f);*n=(size_t)z;return b;}
static void check(const char *path,unsigned expected_w,unsigned expected_h,int tall){
 size_t n;uint8_t *b=readall(path,&n);char e[128];MangaImage im={0};
 for(int newer=0;newer<=1;newer++){
  MangaImageLimit lim=manga_image_limit(newer);int rc=manga_image_decode(b,n,lim,&im,e);if(rc)fprintf(stderr,"%s: %s\n",path,e);assert(!rc);
  assert(im.rgb&&im.w<=lim.max_w&&im.h<=lim.max_h&&(size_t)im.w*im.h<=lim.max_pixels);
  if(!tall)assert(im.w==expected_w&&im.h==expected_h);else assert(im.h>im.w*5);
  uint8_t *dst=malloc(800*240*3);assert(dst);
  for(unsigned rot=0;rot<4;rot++){MangaView v={800,INT_MAX,INT_MAX,rot};assert(!manga_view_render(&im,&v,dst,800,240,1));assert(v.pan_x>=0&&v.pan_y>=0);}
  free(dst);printf("PASS %s (%s): %ux%u\n",path,newer?"N3DS budget":"O3DS budget",im.w,im.h);manga_image_free(&im);
 }
 assert(manga_image_decode(b,n/2,manga_image_limit(0),&im,e)!=0);assert(!im.rgb);free(b);
}
int main(void){
 check("fixtures/small.jpg",128,96,0);check("fixtures/small.png",128,96,0);check("fixtures/small.webp",128,96,0);check("fixtures/small.adam7.png",128,96,0);check("fixtures/tall.png",800,12000,1);
 /* Compare the complete decoded Adam7 output against an ordinary PNG,
  * including downscaled output. */
 size_t na,nb;uint8_t *a=readall("fixtures/small.adam7.png",&na),*b=readall("fixtures/small.png",&nb);
 char ea[128],eb[128];MangaImage ia={0},ib={0};
 for(unsigned k=0;k<2;k++){
  MangaImageLimit limit=k?(MangaImageLimit){32,24,768}:manga_image_limit(1);
  assert(!manga_image_decode(a,na,limit,&ia,ea));
  assert(!manga_image_decode(b,nb,limit,&ib,eb));
  assert(ia.w==ib.w&&ia.h==ib.h&&!memcmp(ia.rgb,ib.rgb,(size_t)ia.w*ia.h*3));
  manga_image_free(&ia);manga_image_free(&ib);
 }
 free(a);free(b);
#ifdef MANGA_AVIF
 check("fixtures/small.avif",128,96,0);
 a=readall("fixtures/small.avif",&na);
 assert(!manga_image_decode(a,na,(MangaImageLimit){32,24,768},&ia,ea));
 assert(ia.w==32&&ia.h==24);
 assert(ia.rgb[3*(6*32+8)]>170&&ia.rgb[3*(6*32+8)+1]<90);
 assert(ia.rgb[3*(18*32+8)+2]>170);
 manga_image_free(&ia);free(a);
#endif
 /* Progressive coefficient working set: strict old budget, larger New
  * 3DS budget. libjpeg's no-backing-store implementation must reject
  * the former and decode successfully under the latter. */
 a=readall("fixtures/progressive.jpg",&na);
 assert(manga_image_decode(a,na,manga_image_limit(0),&ia,ea));
 assert(strstr(ea,"Memory limit exceeded")||strstr(ea,"Backing store not supported")||strstr(ea,"backing store"));
 assert(!ia.rgb);
 assert(!manga_image_decode(a,na,manga_image_limit(1),&ia,ea));
 assert(ia.w&&ia.h&&(size_t)ia.w*ia.h<=3000000);
 manga_image_free(&ia);free(a);
 puts("PASS progressive JPEG memory profiles");
 uint8_t pixels[]={255,0,0,0,255,0,0,0,255,255,255,255};MangaImage im={pixels,2,2};uint8_t out[12];MangaView v={100,0,0,0};assert(!manga_view_render(&im,&v,out,2,2,0));assert(!memcmp(pixels,out,12));
 v.rotate=1;uint8_t rotated[]={0,0,255,255,0,0,255,255,255,0,255,0};assert(!manga_view_render(&im,&v,out,2,2,0));assert(!memcmp(rotated,out,12));
 v.rotate=0;uint8_t ctr[]={255,0,0,0,0,255,255,255,255,0,255,0};assert(!manga_view_render(&im,&v,out,2,2,1));assert(!memcmp(ctr,out,12));
 char e[128];MangaImage bad={0};uint8_t junk[64]={0};assert(manga_image_decode(junk,sizeof junk,manga_image_limit(0),&bad,e));assert(!bad.rgb);
 size_t n;uint8_t *big=readall("fixtures/oversize.png",&n);assert(manga_image_decode(big,n,manga_image_limit(0),&bad,e));assert(!bad.rgb);free(big);
 puts("PASS image decoding, output limits, malformed inputs, portrait rotation and CTR framebuffer layout");return 0;
}
