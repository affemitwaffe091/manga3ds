#ifndef MANGA_READER_GPU_H
#define MANGA_READER_GPU_H
#include "viewport.h"
/* GPU resources belong exclusively to the UI thread. CPU image remains
 * available for the fallback path and the touch overview. */
int reader_gpu_draw(const MangaImage *image,MangaView *view,unsigned width,uint8_t *fb);
int reader_gpu_draw_strip(const MangaImage *current,const MangaImage *next,const MangaImage *next2,unsigned offset,unsigned width,uint8_t *fb);
void reader_gpu_forget(const MangaImage *image);
void reader_gpu_reset(void);
void reader_gpu_close(void);
#endif
