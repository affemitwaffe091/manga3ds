#ifndef MANGA_KEI_READER_H
#define MANGA_KEI_READER_H
#include "kei_apk.h"
#include "kei_index.h"
#include <stdbool.h>
typedef struct KeiReader KeiReader;
/* Receives the already signature-verified archive and its SHA-256. A
 * separately pinned DEX digest is checked before any internal ABI binding. */
KeiReader *kei_reader_compile(const apk_extension *apk,const char *archive_hash,bool newer,char err[256]);
json_t *kei_reader_catalogue(KeiReader *r,atomic_bool *cancel,char err[256]);
bool kei_factory_catalogue_available(const apk_extension *apk,const char *hex);
KeiReader *kei_factory_reader_compile(const apk_extension *apk,const char *hex,size_t variant,
    bool newer,atomic_bool *cancel,char err[256]);
bool kei_reader_ready(const KeiReader *r);
void kei_reader_close(KeiReader *r);
json_t *kei_reader_list(KeiReader *r,bool pages,json_t *input,atomic_bool *cancel,char err[256]);
int kei_reader_image(KeiReader *r,json_t *page,atomic_bool *cancel,unsigned char **bytes,size_t *len,char err[256]);
#ifndef __3DS__
json_t *kei_reader_list_fixture(KeiReader *r,bool pages,json_t *input,const char *fixture,char err[256]);
#endif
#endif
