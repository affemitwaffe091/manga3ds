#ifndef MANGA_WEB_SOURCES_H
#define MANGA_WEB_SOURCES_H
#include <jansson.h>
#include <stdbool.h>
#define WEB_SOURCE_SD "sdmc:/3ds/manga3ds/web-sources"
#define WEB_SOURCE_ROM "romfs:/web-sources"
json_t *web_sources_list(const char *sd,const char *rom,bool adult,char err[256]);
int web_source_load(json_t *meta,const char *sd,const char *rom,char **code,size_t *len,char err[256]);
#endif
