#include "../src/viewport.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
int main(void){
 MangaImage im={malloc(100*500*3),100,500};assert(im.rgb);memset(im.rgb,180,100*500*3);
 MangaView v={100,0,0,0,1};MangaLayout l;
 assert(!manga_view_layout(&im,&v,400,240,1,&l)&&l.w==400&&l.h==2000);
 assert(!manga_view_layout(&im,&v,800,240,1,&l)&&l.w==800&&l.h==2000);
 manga_view_touch(&im,&v,800,160,175);assert(v.pan_y==1760);
 manga_view_touch(&im,&v,800,160,44);assert(v.pan_y==0);
 v.rotate=1;assert(!manga_view_layout(&im,&v,400,240,1,&l)&&l.w==400&&l.h==80);
 v.rotate=0;v.fit_width=0;assert(!manga_view_layout(&im,&v,400,240,1,&l)&&l.w==48&&l.h==240);
 uint16_t *fb=calloc(320*240+2,sizeof(*fb));assert(fb);fb[0]=0x1234;fb[320*240+1]=0x4321;
 for(unsigned r=0;r<4;r++){v.rotate=r;v.zoom=800;v.fit_width=1;manga_view_preview(&im,&v,fb+1,800);manga_view_touch(&im,&v,800,0,175);}
 assert(fb[0]==0x1234&&fb[320*240+1]==0x4321);
 free(fb);free(im.rgb);puts("Viewport fit, rotation, wide geometry, touch and framebuffer bounds PASS");
}
