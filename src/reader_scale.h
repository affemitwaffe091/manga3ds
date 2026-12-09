#ifndef MANGA_READER_SCALE_H
#define MANGA_READER_SCALE_H
#include "viewport.h"
/* Choose independent power-of-two prefilter factors in physical samples. */
void reader_scale_factors(const MangaImage *im,const MangaLayout *l,unsigned rotate,unsigned *fx,unsigned *fy);
int reader_scale_box(const MangaImage *im,unsigned fx,unsigned fy,MangaImage *out);
#endif
