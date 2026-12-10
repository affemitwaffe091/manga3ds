#ifndef MANGA_VIEWPORT_H
#define MANGA_VIEWPORT_H
#include "image.h"
typedef struct { unsigned zoom; int pan_x,pan_y; unsigned rotate; unsigned fit_width; } MangaView;
typedef struct {int x,y;unsigned w,h,sw,sh;} MangaLayout;
int manga_view_layout(const MangaImage *image,MangaView *view,unsigned w,unsigned h,int wide,MangaLayout *out);
void manga_view_start(const MangaImage *image,MangaView *view,unsigned top_width);
void manga_view_zoom(const MangaImage *image,MangaView *view,unsigned top_width,unsigned zoom);
void manga_view_preview(const MangaImage *image,MangaView *view,uint16_t *dst,unsigned top_width);
void manga_view_touch(const MangaImage *image,MangaView *view,unsigned top_width,int x,int y);
int manga_view_render(const MangaImage *image,MangaView *view,uint8_t *dst,unsigned w,unsigned h,int ctr_layout);
/* Strip pages fit the logical reading width. Short images occupy at
 * least one screen-height slot, without stretching the image. */
unsigned manga_strip_span(const MangaImage *image,unsigned top_width);
int manga_strip_layout(const MangaImage *image,unsigned top_width,int slot_y,MangaLayout *out);
int manga_strip_render(const MangaImage *current,const MangaImage *next,unsigned offset,uint8_t *dst,unsigned width);
#endif
