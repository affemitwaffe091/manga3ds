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
#define TILE 510
#define TILE_LIMIT 128
#define TEXTURE_LIMIT (12u*1024u*1024u)
typedef struct { C3D_Tex tex; Tex3DS_SubTexture sub; unsigned x,y,w,h; } Tile;
static Tile tiles[TILE_LIMIT];
static unsigned count,target_width,filter_x,filter_y,texture_w,texture_h;
static bool initialized,unavailable,attempted;
static C3D_RenderTarget *target;
static void gpu_log(const char *msg){
 FILE *f=fopen("sdmc:/3ds/manga3ds/reader-gpu.log","a");if(f){fprintf(f,"%s tiles=%u linear=%lu\n",msg,count,(unsigned long)linearSpaceFree());fclose(f);}
}
static unsigned pow2(unsigned n){unsigned p=8;while(p<n)p*=2;return p;}
static unsigned morton(unsigned x,unsigned y){
 return (x&1)|((y&1)<<1)|((x&2)<<1)|((y&2)<<2)|((x&4)<<2)|((y&4)<<3);
}
static void release_tiles(void){
 for(unsigned i=0;i<count;i++)C3D_TexDelete(&tiles[i].tex);
 count=0;attempted=false;filter_x=filter_y=texture_w=texture_h=0;if(!target)target_width=0;
}
void reader_gpu_reset(void){
 if(aptShouldClose())return;
 if(initialized)C3D_FrameSync();
 release_tiles();
}
void reader_gpu_close(void){
 /* HOME suspension drains the queue and disables Citro3D's VBlank
  * callbacks. Target deletion works in that state and keeps the queued
  * draw's textures live until the target is released. */
 if(target){C3D_RenderTargetDelete(target);target=NULL;target_width=0;}
 release_tiles();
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
static bool upload(const MangaImage *im){
 if(attempted)return count!=0;
 attempted=true;size_t bytes=0;
 for(unsigned y=0;y<im->h;y+=TILE)for(unsigned x=0;x<im->w;x+=TILE){
  unsigned w=im->w-x<TILE?im->w-x:TILE,h=im->h-y<TILE?im->h-y:TILE;
  unsigned tw=pow2(w+2),th=pow2(h+2);size_t n=tw*th*2u;
  if(count==TILE_LIMIT||n>TEXTURE_LIMIT-bytes||linearSpaceFree()<n+1024*1024){gpu_log("tile budget failed");goto fail;}
  Tile *t=&tiles[count];if(!C3D_TexInit(&t->tex,tw,th,GPU_RGB565)){gpu_log("texture allocation failed");goto fail;}
  count++;bytes+=n;t->x=x;t->y=y;t->w=w;t->h=h;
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
 gpu_log("tile upload succeeded");return count!=0;
fail:reader_gpu_reset();attempted=true;return false;
}
int reader_gpu_draw(const MangaImage *im,MangaView *v,unsigned width,uint8_t *fb){
 if(aptShouldClose()||!im||!im->rgb||!fb||!ensure(width))return -1;
 MangaLayout l;if(manga_view_layout(im,v,width,240,1,&l))return -1;
 unsigned fx,fy;reader_scale_factors(im,&l,v->rotate,&fx,&fy);
 if(fx!=filter_x||fy!=filter_y){
  reader_gpu_reset();filter_x=fx;filter_y=fy;
  MangaImage reduced={0};const MangaImage *tex=im;
  if((fx>1||fy>1)&&!reader_scale_box(im,fx,fy,&reduced))tex=&reduced;
  texture_w=tex->w;texture_h=tex->h;
  bool loaded=upload(tex);free(reduced.rgb);
  if(!loaded){filter_x=fx;filter_y=fy;return -1;}
  char info[100];snprintf(info,sizeof info,"prefilter %ux%u -> %ux%u",fx,fy,texture_w,texture_h);gpu_log(info);
 }
 if(aptShouldClose()||!count)return -1;
 /* The app loop already waits for VBlank after presenting. FrameBegin(0)
  * still drains the preceding GPU queue, without waiting a second VBlank. */
 if(!C3D_FrameBegin(0)){gpu_log("frame begin failed");return -1;}
 C2D_TargetClear(target,0);C3D_FrameDrawOn(target);
 C2D_SceneSize(240,width,true);C2D_ViewReset();
 C3D_DepthTest(false,GPU_ALWAYS,GPU_WRITE_COLOR);
 /* Scale in the screen's logical coordinates, including wide-mode's
  * double horizontal sample density. Rotation transforms tile centres. */
 unsigned sw=(v->rotate&1)?texture_h:texture_w,sh=(v->rotate&1)?texture_w:texture_h;
 float aspect=width==800?2.f:1.f,sx=l.w/(aspect*sw),sy=(float)l.h/sh;
 /* Citro2D uses the same cached 400x240 logical projection for both
  * tilted 400- and 800-sample screen targets. Do not double-scale it. */
 bool ok=true;
 for(unsigned i=0;i<count;i++){
  Tile *t=&tiles[i];float x=t->x+t->w*.5f,y=t->y+t->h*.5f,rx=x,ry=y;
  switch(v->rotate){case 1:rx=texture_h-y;ry=x;break;case 2:rx=texture_w-x;ry=texture_h-y;break;case 3:rx=y;ry=texture_w-x;break;}
  float cx=l.x/aspect+rx*sx,cy=l.y+ry*sy;
  float qw=t->w*((v->rotate&1)?sy:sx),qh=t->h*((v->rotate&1)?sx:sy);
  float bw=(v->rotate&1)?qh:qw,bh=(v->rotate&1)?qw:qh;
  if(cx+bw/2<=0||cy+bh/2<=0||cx-bw/2>=width/aspect||cy-bh/2>=240)continue;
  C2D_Image img={&t->tex,&t->sub};
  C2D_DrawParams p={{cx,cy,qw,qh},{qw*.5f,qh*.5f},0,C3D_AngleFromDegrees(90*v->rotate)};
  if(!C2D_DrawImage(img,&p,NULL))ok=false;
 }
 C2D_Flush();C3D_FrameEnd(0);
 C3D_SyncDisplayTransfer((u32*)target->frameBuf.colorBuf,GX_BUFFER_DIM(240,width),(u32*)fb,GX_BUFFER_DIM(240,width),
   GX_TRANSFER_FLIP_VERT(0)|GX_TRANSFER_OUT_TILED(0)|GX_TRANSFER_RAW_COPY(0)|GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGB8)|GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8)|GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO));
 GSPGPU_InvalidateDataCache(fb,width*240*3);
 if(!ok)gpu_log("draw submission failed");return ok?0:-1;
}
