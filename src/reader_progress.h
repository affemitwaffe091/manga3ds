#ifndef MANGA_READER_PROGRESS_H
#define MANGA_READER_PROGRESS_H
#include <stddef.h>
/* Keys identify the chapter, not an unstable catalogue/list position. */
int reader_progress_key(const char *source,const char *title,const char *chapter,char key[65]);
int reader_progress_load(const char *dir,const char *key,unsigned total,unsigned *page);
int reader_progress_save(const char *dir,const char *key,unsigned total,unsigned page);
#endif
