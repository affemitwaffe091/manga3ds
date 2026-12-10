#ifndef MANGA_RUNTIME_H
#define MANGA_RUNTIME_H
#include "net.h"
#include <stdbool.h>
typedef struct Runtime Runtime;
Runtime *runtime_open(bool newer,const char *bundle,size_t bundlelen,const char *meta,char err[256]);
void runtime_close(Runtime *r);
int runtime_catalog(Runtime *r,const char *mode,unsigned page,const char *query,char **json,char err[256]);
int runtime_list(Runtime *r,bool pages,unsigned index,char **json,char err[256]);
int runtime_image(Runtime *r,unsigned index,unsigned char **bytes,size_t *len,char err[256]);
/* 1: no alternate image, 0: downloaded, -1: failed. */
int runtime_image_fallback(Runtime *r,unsigned index,unsigned char **bytes,size_t *len,char err[256]);
void runtime_cancel(Runtime *r);
void runtime_set_cancel_flag(Runtime *r,atomic_bool *flag);
#ifndef MANGA_WEB_ONLY
const char *runtime_fixture_bundle(size_t *len);
const char *runtime_fixture_meta(void);
int runtime_eval_pure(const char *source,size_t len,atomic_bool *cancel,char **json,char err[256]);
/* Isolated AOT execution with bounded native HTTPS and HTML/URL adapters.
 * Source must be freshly generated from an authenticated APK. */
int runtime_eval_aot(const char *source,size_t len,bool newer,atomic_bool *cancel,char **json,char err[256]);
/* Worker-owned reusable AOT runtime. Each compiled function creates fresh
 * DEX receiver/static state on invocation. Slots belong to one APK variant. */
typedef struct AotRuntime AotRuntime;
int runtime_aot_call(AotRuntime **session,unsigned slot,const char *function,
    const char *input,bool newer,CURL **connection,atomic_bool *cancel,char **json,char err[256]);
void runtime_aot_close(AotRuntime *session);
#ifndef __3DS__
int runtime_eval_aot_fixture(const char *source,size_t len,const char *fixture,char **json,char err[256]);
#endif
#endif
#endif
