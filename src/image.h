#ifndef MANGA_IMAGE_H
#define MANGA_IMAGE_H
#include <stddef.h>
#include <stdint.h>
typedef struct { uint8_t *rgb; unsigned w,h; } MangaImage;
typedef struct { unsigned max_w,max_h; size_t max_pixels; unsigned jpeg_memory_mib; } MangaImageLimit;
MangaImageLimit manga_image_limit(int newer);
int manga_image_decode(const uint8_t *src,size_t len,MangaImageLimit limit,MangaImage *out,char err[128]);
void manga_image_free(MangaImage *image);
#endif
