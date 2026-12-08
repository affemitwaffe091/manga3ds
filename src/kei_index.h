#ifndef MANGA_KEI_INDEX_H
#define MANGA_KEI_INDEX_H
#include "net.h"
#include <jansson.h>
#define KEI_INDEX_URL "https://raw.githubusercontent.com/keiyoushi/extensions/repo/index.pb"
#define KEI_APK_PREFIX "https://github.com/keiyoushi/extensions/releases/download/"
json_t *kei_index_parse(const unsigned char *data,size_t len,char err[256]);
json_t *kei_index_fetch(atomic_bool *cancel,char err[256]);
int kei_entry_valid(json_t *e);
#endif
