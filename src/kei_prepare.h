#ifndef MANGA_KEI_PREPARE_H
#define MANGA_KEI_PREPARE_H
#include "kei_index.h"
#include "kei_reader.h"
#define KEI_CACHE "sdmc:/3ds/manga3ds/kei-aot"
/* Experimental preparation: metadata getter AOT and optional stateless catalogue. Never marks an APK
 * as a usable source. No network or filesystem capabilities in converted JS. */
json_t *kei_prepare_bytes(json_t *meta,const void *apk,size_t len,atomic_bool *cancel,char err[256]);
json_t *kei_prepare(json_t *meta,const char *dir,atomic_bool *cancel,char err[256]);
/* Optional live session; generated reader code is kept in memory only. */
json_t *kei_prepare_session(json_t *meta,const char *dir,bool newer,KeiReader **reader,atomic_bool *cancel,char err[256]);
json_t *kei_prepare_bytes_session(json_t *meta,const void *apk,size_t len,bool newer,KeiReader **reader,atomic_bool *cancel,char err[256]);
json_t *kei_prepare_factory_catalogue_bytes(json_t *meta,const void *bytes,size_t len,size_t variant,
    bool newer,KeiReader **reader,atomic_bool *cancel,char err[256]);
json_t *kei_prepare_factory_catalogue(json_t *meta,size_t variant,bool newer,KeiReader **reader,atomic_bool *cancel,char err[256]);
/* Keep only verified DEX and validated metadata on the worker, never
 * execute untrusted cached JS from SD. */
typedef struct KeiPreparedFactory KeiPreparedFactory;
void kei_prepared_factory_close(KeiPreparedFactory *prepared);
json_t *kei_prepare_session_retain(json_t *meta,const char *dir,bool newer,KeiReader **reader,
    KeiPreparedFactory **prepared,atomic_bool *cancel,char err[256]);
json_t *kei_prepare_factory_open(KeiPreparedFactory *prepared,json_t *meta,size_t variant,
    bool newer,KeiReader **reader,atomic_bool *cancel,char err[256]);
#endif
