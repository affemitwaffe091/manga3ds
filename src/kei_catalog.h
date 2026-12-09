#ifndef MANGA_KEI_CATALOG_H
#define MANGA_KEI_CATALOG_H
#include "kei_apk.h"
#include "kei_index.h"
/* Pure, stateless first-page probe. No native network/FS bindings. */
int kei_catalog_compile(const apk_extension *apk,char **expression,char err[256]);
json_t *kei_catalog_eval(const char *expression,atomic_bool *cancel,char err[256]);
json_t *kei_catalog_validate(json_t *result,char err[256]);
#endif
