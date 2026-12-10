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
 v.rotate=1;manga_view_start(&im,&v,400);
 assert(!manga_view_layout(&im,&v,400,240,1,&l)&&l.w==1200&&l.h==240&&l.x==-800&&l.y==0);
 manga_view_start(&im,&v,800);
 assert(!manga_view_layout(&im,&v,800,240,1,&l)&&l.w==2400&&l.h==240&&l.x==-1600);
 manga_view_zoom(&im,&v,800,125);
 assert(!manga_view_layout(&im,&v,800,240,1,&l)&&l.w==3000&&l.h==300&&l.x==-2100&&l.y==-30);
 v.zoom=100;v.rotate=3;manga_view_start(&im,&v,800);
 assert(!manga_view_layout(&im,&v,800,240,1,&l)&&l.w==2400&&l.h==240&&l.x==0);
 v.rotate=1;v.fit_width=0;manga_view_start(&im,&v,800);
 assert(!manga_view_layout(&im,&v,800,240,1,&l)&&l.w==800&&l.h==80&&l.x==0&&l.y==80);
 v.fit_width=1;v.rotate=2;manga_view_start(&im,&v,400);
 assert(!manga_view_layout(&im,&v,400,240,1,&l)&&l.y==-1760);

 /* A red source top row and blue bottom row verify actual rotated
  * framebuffer orientation, not only the bounding rectangle. */
 for(unsigned x=0;x<im.w;x++){
  uint8_t *top=im.rgb+3*x,*bottom=im.rgb+3*((im.h-1)*im.w+x);
  top[0]=255;top[1]=top[2]=0;bottom[0]=bottom[1]=0;bottom[2]=255;
 }
 uint8_t *screen=malloc(800*240*3);assert(screen);
 for(unsigned w=400;w<=800;w+=400){
  v.fit_width=1;v.zoom=100;v.rotate=1;manga_view_start(&im,&v,w);
  assert(!manga_view_render(&im,&v,screen,w,240,1));
  assert(screen[3*((w-1)*240+239)+2]==255);
  manga_view_touch(&im,&v,w,10,110);assert(v.pan_x==0);
  assert(!manga_view_render(&im,&v,screen,w,240,1)&&screen[3*239]==255);
  v.rotate=3;manga_view_start(&im,&v,w);
  assert(!manga_view_render(&im,&v,screen,w,240,1)&&screen[3*239+2]==255);
  manga_view_touch(&im,&v,w,309,110);
  assert(!manga_view_render(&im,&v,screen,w,240,1)&&screen[3*((w-1)*240+239)]==255);
 }
 free(screen);
 v.rotate=0;v.fit_width=0;assert(!manga_view_layout(&im,&v,400,240,1,&l)&&l.w==48&&l.h==240);
 uint16_t *fb=calloc(320*240+2,sizeof(*fb));assert(fb);fb[0]=0x1234;fb[320*240+1]=0x4321;
 for(unsigned r=0;r<4;r++){v.rotate=r;v.zoom=800;v.fit_width=1;manga_view_preview(&im,&v,fb+1,800);manga_view_touch(&im,&v,800,0,175);}
 assert(fb[0]==0x1234&&fb[320*240+1]==0x4321);
 /* Two colored pages cross the screen without a page-turn gap. */
 uint8_t red[]={255,0,0},blue[]={0,0,255},square[3*2*2];
 memset(square,255,sizeof square);
 MangaImage a={red,1,1},b={blue,1,1},shortPage={square,2,1};
 uint8_t *strip=malloc(800*240*3+2);assert(strip);
 for(unsigned w=400;w<=800;w+=400){
  assert(manga_strip_span(&a,w)==400);
  assert(!manga_strip_render(&a,&b,280,strip,w));
  for(unsigned x=0;x<w;x++){
   uint8_t *seam=strip+3*((size_t)x*240+239-119);
   assert(seam[2]==255&&seam[0]==0);
   seam-=3;assert(seam[0]==255&&seam[2]==0);
  }
  assert(manga_strip_span(&shortPage,w)==240);
  MangaLayout shortLayout;assert(!manga_strip_layout(&shortPage,w,0,&shortLayout));
  assert(shortLayout.y==20&&shortLayout.h==200);
  assert(manga_strip_render(&a,&b,400,strip,w));
 }
 free(strip);
 free(fb);free(im.rgb);puts("Viewport fit, rotation, wide geometry, touch and framebuffer bounds PASS");
}
