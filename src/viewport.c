#include "viewport.h"
#include <stdint.h>
#include <stddef.h>
#include <string.h>
static int clamp(int x,int a,int b){return x<a?a:x>b?b:x;}
int manga_view_render(const MangaImage *im,MangaView *v,uint8_t *dst,unsigned w,unsigned h,int ctr){
 if(!im||!im->rgb||!im->w||!im->h||!v||!dst||!w||!h||w>1024||h>1024||im->w>32768||im->h>32768)return -1;
 if(v->rotate>3)v->rotate=0;
 if(v->zoom<100)v->zoom=100;if(v->zoom>800)v->zoom=800;
 unsigned sw=(v->rotate&1)?im->h:im->w,sh=(v->rotate&1)?im->w:im->h;
 unsigned dw,dh,aspect=(ctr&&w==800)?2:1,logical_w=w/aspect;
 if((uint64_t)logical_w*sh<=(uint64_t)h*sw){dw=logical_w;dh=(unsigned)((uint64_t)logical_w*sh/sw);}else{dh=h;dw=(unsigned)((uint64_t)h*sw/sh);}
 if(!dw)dw=1;if(!dh)dh=1;dw=dw*v->zoom/100*aspect;dh=dh*v->zoom/100;
 int mx=dw>w?(int)(dw-w):0,my=dh>h?(int)(dh-h):0;
 v->pan_x=clamp(v->pan_x,0,mx);v->pan_y=clamp(v->pan_y,0,my);
 int ox=dw>w?-v->pan_x:(int)(w-dw)/2,oy=dh>h?-v->pan_y:(int)(h-dh)/2;
 memset(dst,0,(size_t)w*h*3);
 for(unsigned y=0;y<h;y++){int ry=(int)y-oy;if(ry<0||(unsigned)ry>=dh)continue;
  unsigned sy=(unsigned)((uint64_t)(unsigned)ry*sh/dh);
  for(unsigned x=0;x<w;x++){int rx=(int)x-ox;if(rx<0||(unsigned)rx>=dw)continue;
   unsigned sx=(unsigned)((uint64_t)(unsigned)rx*sw/dw),ix,iy;
   switch(v->rotate){case 1:ix=sy;iy=im->h-1-sx;break;case 2:ix=im->w-1-sx;iy=im->h-1-sy;break;case 3:ix=im->w-1-sy;iy=sx;break;default:ix=sx;iy=sy;break;}
   const uint8_t *p=im->rgb+((size_t)iy*im->w+ix)*3;
   uint8_t *q=dst+3*(ctr?((size_t)x*h+(h-1-y)):((size_t)y*w+x));
   if(ctr){q[0]=p[2];q[1]=p[1];q[2]=p[0];}else memcpy(q,p,3);
  }
 }
 return 0;
}
