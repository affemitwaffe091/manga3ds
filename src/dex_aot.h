#ifndef MANGA_DEX_AOT_H
#define MANGA_DEX_AOT_H
#include <stddef.h>
#include <stdint.h>
/* Compile one concrete DEX method into a JavaScript function expression.
 * Caller owns output. Unsupported bytecode fails closed; no Android runtime. */
int dex_aot_compile(const void *image,size_t size,const char *class_desc,
                    const char *name,const char *signature,char **js,char err[256]);
#endif
