#ifndef MANGA_KEI_INDEX_H
#define MANGA_KEI_INDEX_H
#include "net.h"
#include <jansson.h>
#include <stdbool.h>
#define KEI_INDEX_URL "https://raw.githubusercontent.com/keiyoushi/extensions/repo/index.pb"
#define KEI_APK_PREFIX "https://github.com/keiyoushi/extensions/releases/download/"
json_t *kei_index_parse(const unsigned char *data,size_t len,char err[256]);
json_t *kei_index_fetch(atomic_bool *cancel,char err[256]);
/* Metadata validity is independent of the user's content preference. */
enum KeiContentWarning { KEI_SAFE=1, KEI_MIXED=2, KEI_NSFW=3 };
int kei_entry_valid(json_t *e);
bool kei_entry_visible(json_t *e,bool include_adult);
json_t *kei_index_parse_all(const unsigned char *data,size_t len,char err[256]);
json_t *kei_index_fetch_all(atomic_bool *cancel,char err[256]);
#endif
