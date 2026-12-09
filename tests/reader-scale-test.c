#include "../src/reader_scale.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
int main(void){
 MangaImage im={malloc(1280*1813*3),1280,1813},out={0};assert(im.rgb);
 MangaLayout l={0,0,400,566,1280,1813};unsigned x,y;
 reader_scale_factors(&im,&l,0,&x,&y);assert(x==2&&y==2);
 l.w=800;reader_scale_factors(&im,&l,0,&x,&y);assert(x==1&&y==2);
 l.w=3200;l.h=2266;reader_scale_factors(&im,&l,0,&x,&y);assert(x==1&&y==1);
 l.w=680;l.h=240;reader_scale_factors(&im,&l,1,&x,&y);assert(x==4&&y==2);
 for(unsigned j=0;j<im.h;j++)for(unsigned i=0;i<im.w;i++)memset(im.rgb+3*((size_t)j*im.w+i),((i+j)&1)?255:0,3);
 assert(!reader_scale_box(&im,2,2,&out)&&out.w==640&&out.h==907);
 for(size_t i=0;i<(size_t)out.w*out.h*3;i++)assert(out.rgb[i]==127||out.rgb[i]==128);
 free(out.rgb);free(im.rgb);
 uint8_t odd[]={0,0,0,90,90,90,240,240,240};
 im=(MangaImage){odd,3,1};assert(!reader_scale_box(&im,2,1,&out)&&out.w==2&&out.h==1);
 assert(out.rgb[0]==30&&out.rgb[3]==190);free(out.rgb);
 puts("Reader prefilter: checkerboard, odd edges, rotation, wide mode and zoom PASS");
}
