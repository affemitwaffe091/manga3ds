#ifndef MANGA_KEI_TEXT_PAGE_H
#define MANGA_KEI_TEXT_PAGE_H
#include <stddef.h>
int kei_text_url_valid(const char *url);
int kei_text_page_png(const char *url,unsigned char **bytes,size_t *len,char err[256]);
#endif
