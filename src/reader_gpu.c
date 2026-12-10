#include <3ds.h>
#include <citro2d.h>
#include <citro3d.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "reader_gpu.h"
#include "reader_scale.h"
#include <stdlib.h>
#include <string.h>
#define TILE 510
#define TILE_LIMIT 128
#define TEXTURE_LIMIT (12u*1024u*1024u)
#define TEXTURE_TOTAL (22u*1024u*1024u)
#define TEXTURE_SETS 3
typedef struct { C3D_Tex tex; Tex3DS_SubTexture sub; unsigned x,y,w,h; } Tile;
typedef struct {
 Tile tiles[TILE_LIMIT];unsigned count,filter_x,filter_y,texture_w,texture_h;
 const uint8_t *key;bool attempted;size_t bytes;
} TextureSet;
static TextureSet sets[TEXTURE_SETS];
static unsigned target_width;
static bool initialized,unavailable;
static C3D_RenderTarget *target;
static void gpu_log(const char *msg){
 FILE *f=fopen("sdmc:/3ds/manga3ds/reader-gpu.log","a");if(f){fprintf(f,"%s tiles=%u linear=%lu\n",msg,sets[0].count+sets[1].count+sets[2].count,(unsigned long)linearSpaceFree());fclose(f);}
}
static unsigned pow2(unsigned n){unsigned p=8;while(p<n)p*=2;return p;}
static unsigned morton(unsigned x,unsigned y){
 return (x&1)|((y&1)<<1)|((x&2)<<1)|((y&2)<<2)|((x&4)<<2)|((y&4)<<3);
}
static void release_tiles(TextureSet *s){
 for(unsigned i=0;i<s->count;i++)C3D_TexDelete(&s->tiles[i].tex);
 memset(s,0,sizeof *s);
}
void reader_gpu_forget(const MangaImage *im){
 if(!im||!im->rgb)return;
 bool released=false;
 for(unsigned i=0;i<TEXTURE_SETS;i++)if(sets[i].key==im->rgb){release_tiles(&sets[i]);released=true;}
 if(released)for(unsigned i=0;i<TEXTURE_SETS;i++)if(sets[i].key&&!sets[i].count)release_tiles(&sets[i]);
}
void reader_gpu_reset(void){
 if(aptShouldClose())return;
 if(initialized)C3D_FrameSync();
 for(unsigned i=0;i<TEXTURE_SETS;i++)release_tiles(&sets[i]);
}
void reader_gpu_close(void){
 /* HOME suspension drains the queue and disables Citro3D's VBlank
  * callbacks. Target deletion works in that state and keeps the queued
  * draw's textures live until the target is released. */
 if(target){C3D_RenderTargetDelete(target);target=NULL;target_width=0;}
 for(unsigned i=0;i<TEXTURE_SETS;i++)release_tiles(&sets[i]);
 if(initialized){C2D_Fini();C3D_Fini();initialized=false;}
}
static bool ensure(unsigned width){
 if(unavailable)return false;
 if(!initialized){
  if(!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE)){gpu_log("C3D init failed");unavailable=true;return false;}
  if(!C2D_Init(256)){gpu_log("C2D init failed");C3D_Fini();unavailable=true;return false;}
  C2D_Prepare();initialized=true;gpu_log("GPU init succeeded");
 }
 if(target_width!=width){
  C3D_FrameSync();if(target)C3D_RenderTargetDelete(target);
  target=C3D_RenderTargetCreate(240,width,GPU_RB_RGB8,-1);target_width=width;gpu_log(target?"render target created":"render target failed");
 }
 return target!=NULL;
}
static unsigned clamp_source(int a,unsigned max){return a<0?0:(unsigned)a>=max?max-1:(unsigned)a;}
static bool upload(TextureSet *s,const MangaImage *im){
 if(s->attempted)return s->count!=0;
 s->attempted=true;size_t bytes=0,other=0;
 for(unsigned i=0;i<TEXTURE_SETS;i++)if(&sets[i]!=s)other+=sets[i].bytes;
 for(unsigned y=0;y<im->h;y+=TILE)for(unsigned x=0;x<im->w;x+=TILE){
  unsigned w=im->w-x<TILE?im->w-x:TILE,h=im->h-y<TILE?im->h-y:TILE;
  unsigned tw=pow2(w+2),th=pow2(h+2);size_t n=tw*th*2u;
  if(s->count==TILE_LIMIT||n>TEXTURE_LIMIT-bytes||other+bytes+n>TEXTURE_TOTAL||linearSpaceFree()<n+4*1024*1024){gpu_log("tile budget failed");goto fail;}
  Tile *t=&s->tiles[s->count];if(!C3D_TexInit(&t->tex,tw,th,GPU_RGB565)){gpu_log("texture allocation failed");goto fail;}
  s->count++;bytes+=n;s->bytes=bytes;t->x=x;t->y=y;t->w=w;t->h=h;
  t->sub=(Tex3DS_SubTexture){w,h,1.f/tw,1.f-1.f/th,(w+1.f)/tw,1.f-(h+1.f)/th};
  uint16_t *dst=t->tex.data;
  /* PICA200's 8x8 Morton tiles, with a one-pixel replicated halo.
   * Keep source row zero at v=1 (Tex3DS convention). */
  for(unsigned ty=0;ty<th;ty++)for(unsigned tx=0;tx<tw;tx++){
   unsigned sx=clamp_source((int)x+(int)(tx>w+1?w+1:tx)-1,im->w);
   unsigned sy=clamp_source((int)y+(int)(ty>h+1?h+1:ty)-1,im->h);
   const uint8_t *p=im->rgb+3*((size_t)sy*im->w+sx);
   unsigned idx=((ty/8)*(tw/8)+tx/8)*64+morton(tx,ty);
   dst[idx]=((p[0]>>3)<<11)|((p[1]>>2)<<5)|(p[2]>>3);
  }
  C3D_TexSetFilter(&t->tex,GPU_LINEAR,GPU_LINEAR);
  C3D_TexSetWrap(&t->tex,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
  C3D_TexFlush(&t->tex);
 }
 gpu_log("tile upload succeeded");return s->count!=0;
fail:release_tiles(s);return false;
}
static TextureSet *prepare(const MangaImage *im,const MangaLayout *l,unsigned rotate,TextureSet *keep,TextureSet *keep2){
 unsigned fx,fy;reader_scale_factors(im,l,rotate,&fx,&fy);
 TextureSet *s=NULL;
 for(unsigned i=0;i<TEXTURE_SETS;i++)if(&sets[i]!=keep&& &sets[i]!=keep2&&sets[i].key==im->rgb){s=&sets[i];break;}
 if(!s)for(unsigned i=0;i<TEXTURE_SETS;i++)if(&sets[i]!=keep&& &sets[i]!=keep2&&!sets[i].key){s=&sets[i];break;}
 if(!s)for(unsigned i=0;i<TEXTURE_SETS;i++)if(&sets[i]!=keep&& &sets[i]!=keep2){s=&sets[i];break;}
 if(!s)return NULL;
 if(s->key==im->rgb&&s->filter_x==fx&&s->filter_y==fy)return s->count?s:NULL;
 release_tiles(s);s->key=im->rgb;s->filter_x=fx;s->filter_y=fy;
 MangaImage reduced={0};const MangaImage *tex=im;
 if((fx>1||fy>1)&&!reader_scale_box(im,fx,fy,&reduced))tex=&reduced;
 s->texture_w=tex->w;s->texture_h=tex->h;
 bool loaded=upload(s,tex);free(reduced.rgb);
 if(!loaded){s->key=im->rgb;s->filter_x=fx;s->filter_y=fy;return NULL;}
 char info[100];snprintf(info,sizeof info,"prefilter %ux%u -> %ux%u",fx,fy,s->texture_w,s->texture_h);gpu_log(info);
 return s;
}
static bool draw_tiles(TextureSet *s,const MangaLayout *l,unsigned rotate,unsigned width){
 unsigned sw=(rotate&1)?s->texture_h:s->texture_w,sh=(rotate&1)?s->texture_w:s->texture_h;
 float aspect=width==800?2.f:1.f,sx=l->w/(aspect*sw),sy=(float)l->h/sh;
 bool ok=true;
 for(unsigned i=0;i<s->count;i++){
  Tile *t=&s->tiles[i];float x=t->x+t->w*.5f,y=t->y+t->h*.5f,rx=x,ry=y;
  switch(rotate){case 1:rx=s->texture_h-y;ry=x;break;case 2:rx=s->texture_w-x;ry=s->texture_h-y;break;case 3:rx=y;ry=s->texture_w-x;break;}
  float cx=l->x/aspect+rx*sx,cy=l->y+ry*sy;
  float qw=t->w*((rotate&1)?sy:sx),qh=t->h*((rotate&1)?sx:sy);
  float bw=(rotate&1)?qh:qw,bh=(rotate&1)?qw:qh;
  if(cx+bw/2<=0||cy+bh/2<=0||cx-bw/2>=width/aspect||cy-bh/2>=240)continue;
  C2D_Image img={&t->tex,&t->sub};
  C2D_DrawParams p={{cx,cy,qw,qh},{qw*.5f,qh*.5f},0,C3D_AngleFromDegrees(90*rotate)};
  if(!C2D_DrawImage(img,&p,NULL))ok=false;
 }
 return ok;
}
static bool begin_frame(unsigned width){
 if(aptShouldClose()||!C3D_FrameBegin(0))return false;
 C2D_TargetClear(target,0);C3D_FrameDrawOn(target);
 C2D_SceneSize(240,width,true);C2D_ViewReset();
 C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);
 return true;
}
static int end_frame(unsigned width,uint8_t *fb,bool ok){
 C2D_Flush();C3D_FrameEnd(0);
 C3D_SyncDisplayTransfer((u32*)target->frameBuf.colorBuf,GX_BUFFER_DIM(240,width),(u32*)fb,GX_BUFFER_DIM(240,width),
   GX_TRANSFER_FLIP_VERT(0)|GX_TRANSFER_OUT_TILED(0)|GX_TRANSFER_RAW_COPY(0)|GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGB8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8)|GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO));
 GSPGPU_InvalidateDataCache(fb,width*240*3);
 return ok?0:-1;
}
int reader_gpu_draw(const MangaImage *im,MangaView *v,unsigned width,uint8_t *fb){
 if(aptShouldClose()||!im||!im->rgb||!fb||!ensure(width))return -1;
 MangaLayout l;if(manga_view_layout(im,v,width,240,1,&l))return -1;
 TextureSet *s=prepare(im,&l,v->rotate,NULL,NULL);
 if(!s||!begin_frame(width))return -1;
 return end_frame(width,fb,draw_tiles(s,&l,v->rotate,width));
}
int reader_gpu_draw_strip(const MangaImage *im,const MangaImage *next,const MangaImage *next2,unsigned offset,unsigned width,uint8_t *fb){
 if(aptShouldClose()||!fb||!ensure(width))return -1;
 unsigned span=manga_strip_span(im,width);MangaLayout a,b;
 if(!span||offset>=span||manga_strip_layout(im,width,-(int)offset,&a))return -1;
 TextureSet *s=prepare(im,&a,0,NULL,NULL),*t=NULL;
 if(!s)return -1;
 if(next&&next->rgb){
  if(manga_strip_layout(next,width,(int)(span-offset),&b))return -1;
  t=prepare(next,&b,0,s,NULL);if(!t&&span-offset<240)return -1;
 }
 /* Warm the third texture while it is still off screen. Protect the
  * two drawable pages; a failed speculative allocation is harmless. */
 if(t&&next2&&next2->rgb){
  MangaLayout c;
  if(!manga_strip_layout(next2,width,(int)(span-offset+manga_strip_span(next,width)),&c))
   prepare(next2,&c,0,s,t);
 }
 if(!begin_frame(width))return -1;
 bool ok=draw_tiles(s,&a,0,width);if(t)ok=draw_tiles(t,&b,0,width)&&ok;
 return end_frame(width,fb,ok);
}
