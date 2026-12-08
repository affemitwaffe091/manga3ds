#ifndef MANGA_REGISTRY_H
#define MANGA_REGISTRY_H
#include "net.h"
#include <jansson.h>
#define MANGA_REPO "https://kirielios.github.io/tsuyoushi/"
#define MANGA_STORE "sdmc:/3ds/manga3ds/extensions"
int registry_entry_valid(json_t *e);
json_t *registry_parse(const unsigned char *data,size_t len,char err[256]);
json_t *registry_fetch(atomic_bool *cancel,char err[256]);
json_t *store_list(const char *dir);
int store_install(const char *dir,json_t *meta,atomic_bool *cancel,char err[256]);
int store_load(const char *dir,json_t *meta,char **bundle,size_t *len,char err[256]);
int store_remove(const char *dir,json_t *meta);
#endif
