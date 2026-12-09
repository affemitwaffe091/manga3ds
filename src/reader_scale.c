#include "reader_scale.h"
#include <stdlib.h>
#include <stdint.h>
static unsigned factor(unsigned src,unsigned dst){
 unsigned f=1;
 while(dst&&f<=src/2&&src/(f*2)>=dst)f*=2;
 return f;
}
void reader_scale_factors(const MangaImage *im,const MangaLayout *l,unsigned rotate,unsigned *fx,unsigned *fy){
 *fx=factor(im->w,(rotate&1)?l->h:l->w);
 *fy=factor(im->h,(rotate&1)?l->w:l->h);
}
/* Area average before final GPU bilinear filtering. Uniform destination
 * cells cover the whole page, including odd source dimensions. Integer
 * overlap weights avoid subpixel shifts at texture or page boundaries. */
int reader_scale_box(const MangaImage *im,unsigned fx,unsigned fy,MangaImage *out){
 *out=(MangaImage){0};
 if(!im||!im->rgb||!im->w||!im->h||!fx||!fy||fx>im->w||fy>im->h||
    im->w>32768||im->h>32768||(uint64_t)im->w*im->h>3000000)return -1;
 unsigned w=(im->w+fx-1)/fx,h=(im->h+fy-1)/fy;
 uint8_t *rgb=malloc((size_t)w*h*3);if(!rgb)return -1;
 /* Coordinates are in units of 1/w and 1/h source pixel. */
 unsigned denom=im->w*im->h;
 for(unsigned y=0;y<h;y++){
  unsigned ya=y*im->h,yb=(y+1)*im->h,first=ya/h,last=(yb-1)/h;
  for(unsigned x=0;x<w;x++){
   unsigned xa=x*im->w,xb=(x+1)*im->w,lo=xa/w,hi=(xb-1)/w;
   unsigned s[3]={0,0,0};
   for(unsigned sy=first;sy<=last;sy++){
    unsigned wy=(yb<(sy+1)*h?yb:(sy+1)*h)-(ya>sy*h?ya:sy*h);
    const uint8_t *p=im->rgb+3*((size_t)sy*im->w+lo);
    for(unsigned sx=lo;sx<=hi;sx++,p+=3){
     unsigned wx=(xb<(sx+1)*w?xb:(sx+1)*w)-(xa>sx*w?xa:sx*w);
     unsigned weight=wx*wy;
     s[0]+=p[0]*weight;s[1]+=p[1]*weight;s[2]+=p[2]*weight;
    }
   }
   uint8_t *q=rgb+3*((size_t)y*w+x);
   for(unsigned c=0;c<3;c++)q[c]=(s[c]+denom/2)/denom;
  }
 }
 *out=(MangaImage){rgb,w,h};return 0;
}
