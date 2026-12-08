#ifndef MANGA_VIEWPORT_H
#define MANGA_VIEWPORT_H
#include "image.h"
typedef struct { unsigned zoom; int pan_x,pan_y; unsigned rotate; } MangaView;
int manga_view_render(const MangaImage *image,MangaView *view,uint8_t *dst,unsigned w,unsigned h,int ctr_layout);
#endif
