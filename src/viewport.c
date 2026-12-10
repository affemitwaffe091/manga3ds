#include "viewport.h"
#include <stdint.h>
#include <stddef.h>
#include <string.h>
static int clamp(int x,int a,int b){return x<a?a:x>b?b:x;}
int manga_view_layout(const MangaImage *im,MangaView *v,unsigned w,unsigned h,int wide,MangaLayout *out){
 if(!im||!im->rgb||!im->w||!im->h||!v||!out||!w||!h||w>1024||h>1024||im->w>32768||im->h>32768)return -1;
 if(v->rotate>3)v->rotate=0;
 if(v->zoom<100)v->zoom=100;if(v->zoom>800)v->zoom=800;
 unsigned sw=(v->rotate&1)?im->h:im->w,sh=(v->rotate&1)?im->w:im->h;
 unsigned dw,dh,aspect=(wide&&w==800)?2:1,logical_w=w/aspect;
 /* Fit to the page's reading width, not the LCD's physical long
  * axis. With the console held sideways, the 240-pixel LCD axis
  * is the reader's width; scrolling then follows the long axis. */
 if(v->fit_width&&(v->rotate&1)){dh=h;dw=(unsigned)((uint64_t)h*sw/sh);}
 else if(v->fit_width||(uint64_t)logical_w*sh<=(uint64_t)h*sw){dw=logical_w;dh=(unsigned)((uint64_t)logical_w*sh/sw);}else{dh=h;dw=(unsigned)((uint64_t)h*sw/sh);}
 if(!dw)dw=1;if(!dh)dh=1;dw=dw*v->zoom/100*aspect;dh=dh*v->zoom/100;
 int mx=dw>w?(int)(dw-w):0,my=dh>h?(int)(dh-h):0;
 v->pan_x=clamp(v->pan_x,0,mx);v->pan_y=clamp(v->pan_y,0,my);
 *out=(MangaLayout){dw>w?-v->pan_x:(int)(w-dw)/2,dh>h?-v->pan_y:(int)(h-dh)/2,dw,dh,sw,sh};return 0;
}
void manga_view_start(const MangaImage *im,MangaView *v,unsigned top_width){
 MangaLayout l;
 v->pan_x=v->pan_y=0;
 if(manga_view_layout(im,v,top_width,240,1,&l))return;
 int mx=l.w>top_width?(int)(l.w-top_width):0,my=l.h>240?(int)(l.h-240):0;
 /* Begin at the original page top, not its bottom after rotation. */
 switch(v->rotate){
  case 1:v->pan_x=mx;v->pan_y=my/2;break;
  case 2:v->pan_x=mx/2;v->pan_y=my;break;
  case 3:v->pan_y=my/2;break;
  default:v->pan_x=mx/2;break;
 }
}
void manga_view_zoom(const MangaImage *im,MangaView *v,unsigned top_width,unsigned zoom){
 MangaLayout old,next;
 if(manga_view_layout(im,v,top_width,240,1,&old))return;
 v->zoom=zoom;
 if(manga_view_layout(im,v,top_width,240,1,&next))return;
 /* Preserve the source point at the centre of the visible screen. */
 int64_t x=((int64_t)top_width/2-old.x)*next.w/old.w;
 int64_t y=((int64_t)120-old.y)*next.h/old.h;
 v->pan_x=(int)(x-top_width/2);v->pan_y=(int)(y-120);
 manga_view_layout(im,v,top_width,240,1,&next);
}
static const uint8_t *pixel(const MangaImage *im,unsigned rot,unsigned sx,unsigned sy){
 unsigned ix,iy;
 switch(rot){case 1:ix=sy;iy=im->h-1-sx;break;case 2:ix=im->w-1-sx;iy=im->h-1-sy;break;case 3:ix=im->w-1-sy;iy=sx;break;default:ix=sx;iy=sy;break;}
 return im->rgb+((size_t)iy*im->w+ix)*3;
}
int manga_view_render(const MangaImage *im,MangaView *v,uint8_t *dst,unsigned w,unsigned h,int ctr){
 MangaLayout l;if(!dst||manga_view_layout(im,v,w,h,ctr,&l))return -1;
 unsigned sw=l.sw,sh=l.sh,dw=l.w,dh=l.h;int ox=l.x,oy=l.y;
 memset(dst,0,(size_t)w*h*3);
 for(unsigned y=0;y<h;y++){int ry=(int)y-oy;if(ry<0||(unsigned)ry>=dh)continue;
  unsigned sy=(unsigned)((uint64_t)(unsigned)ry*sh/dh);
  for(unsigned x=0;x<w;x++){int rx=(int)x-ox;if(rx<0||(unsigned)rx>=dw)continue;
   unsigned sx=(unsigned)((uint64_t)(unsigned)rx*sw/dw);
   const uint8_t *p=pixel(im,v->rotate,sx,sy);
   uint8_t *q=dst+3*(ctr?((size_t)x*h+(h-1-y)):((size_t)y*w+x));
   if(ctr){q[0]=p[2];q[1]=p[1];q[2]=p[0];}else memcpy(q,p,3);
  }
 }
 return 0;
}

/* Preview lives in a reserved rectangle below the reader HUD. */
static MangaLayout preview_layout(const MangaImage *im,MangaView *v){
 MangaLayout l={0};MangaView pv={100,0,0,v->rotate,0};
 manga_view_layout(im,&pv,300,132,0,&l);l.x+=10;l.y+=44;return l;
}
void manga_view_preview(const MangaImage *im,MangaView *v,uint16_t *dst,unsigned top_width){
 MangaLayout l,p;if(!dst||manga_view_layout(im,v,top_width,240,1,&l))return;
 p=preview_layout(im,v);if(!p.w||!p.h)return;
 int x0=p.x+(int)((uint64_t)v->pan_x*p.w/l.w),y0=p.y+(int)((uint64_t)v->pan_y*p.h/l.h);
 int x1=p.x+(int)((uint64_t)(v->pan_x+top_width)*p.w/l.w)-1,y1=p.y+(int)((uint64_t)(v->pan_y+240)*p.h/l.h)-1;
 x1=clamp(x1,x0,p.x+p.w-1);y1=clamp(y1,y0,p.y+p.h-1);
 /* Avoid two 64-bit divisions per preview pixel. The rotated LCD
  * framebuffer is column-major, so write contiguous columns. */
 unsigned sx[300],sy[132];
 for(unsigned x=0;x<p.w;x++)sx[x]=(uint64_t)x*p.sw/p.w;
 for(unsigned y=0;y<p.h;y++)sy[y]=(uint64_t)y*p.sh/p.h;
 for(unsigned x=0;x<p.w;x++)for(unsigned y=0;y<p.h;y++){
  int xx=p.x+x,yy=p.y+y;uint16_t *q=dst+((size_t)xx*240+239-yy);
  if(xx>=x0&&xx<=x1&&yy>=y0&&yy<=y1&&(xx==x0||xx==x1||yy==y0||yy==y1)){*q=0x07ff;}
  else {
   const uint8_t *src=pixel(im,v->rotate,sx[x],sy[y]);
   *q=((src[0]>>3)<<11)|((src[1]>>2)<<5)|(src[2]>>3);
  }
 }
}
void manga_view_touch(const MangaImage *im,MangaView *v,unsigned top_width,int x,int y){
 MangaLayout l,p;if(manga_view_layout(im,v,top_width,240,1,&l))return;
 p=preview_layout(im,v);if(!p.w||!p.h||y<44||y>=176)return;
 x=clamp(x-p.x,0,p.w-1);y=clamp(y-p.y,0,p.h-1);
 v->pan_x=(int)((uint64_t)x*l.w/p.w)-(int)top_width/2;
 v->pan_y=(int)((uint64_t)y*l.h/p.h)-120;
 manga_view_layout(im,v,top_width,240,1,&l);
}


unsigned manga_strip_span(const MangaImage *im,unsigned w){
 if(!im||!im->rgb||!im->w||!im->h||(w!=400&&w!=800))return 0;
 unsigned h=(unsigned)((uint64_t)400*im->h/im->w);
 return h<240?240:h;
}
int manga_strip_layout(const MangaImage *im,unsigned w,int y,MangaLayout *out){
 unsigned span=manga_strip_span(im,w);if(!span||!out)return -1;
 unsigned h=(unsigned)((uint64_t)400*im->h/im->w);if(!h)h=1;
 *out=(MangaLayout){0,y+(int)(span-h)/2,w,h,im->w,im->h};return 0;
}
static void strip_blit(const MangaImage *im,const MangaLayout *l,uint8_t *dst,unsigned w){
 unsigned sx[800],sy[240];
 int y0=l->y<0?0:l->y,y1=l->y+(int)l->h;if(y1>240)y1=240;
 if(y0>=y1)return;
 for(unsigned x=0;x<w;x++)sx[x]=(uint64_t)x*im->w/l->w;
 for(int y=y0;y<y1;y++)sy[y]=(uint64_t)(y-l->y)*im->h/l->h;
 for(unsigned x=0;x<w;x++)for(int y=y0;y<y1;y++){
  const uint8_t *p=im->rgb+3*((size_t)sy[y]*im->w+sx[x]);
  uint8_t *q=dst+3*((size_t)x*240+239-y);q[0]=p[2];q[1]=p[1];q[2]=p[0];
 }
}
int manga_strip_render(const MangaImage *im,const MangaImage *next,unsigned offset,uint8_t *dst,unsigned w){
 MangaLayout a,b;unsigned span=manga_strip_span(im,w);
 if(!dst||!span||offset>=span||manga_strip_layout(im,w,-(int)offset,&a))return -1;
 memset(dst,0,(size_t)w*240*3);strip_blit(im,&a,dst,w);
 if(span-offset<240&&!manga_strip_layout(next,w,(int)(span-offset),&b))strip_blit(next,&b,dst,w);
 return 0;
}
