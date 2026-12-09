#ifndef MANGA_DEX_AOT_H
#define MANGA_DEX_AOT_H
#include <stddef.h>
#include <stdint.h>
/* Compile one concrete DEX method into a JavaScript function expression.
 * Caller owns output. Unsupported bytecode fails closed; no Android runtime. */
int dex_aot_compile(const void *image,size_t size,const char *class_desc,
                    const char *name,const char *signature,char **js,char err[256]);
/* Trusted, host-defined no-argument interface getters. JS input records use
 * own data properties. Class and method descriptors must match the DEX. */
typedef struct {
 const char *owner,*method,*result,*property;
} DexProperty;
int dex_aot_compile_bound(const void *image,size_t size,const char *class_desc,
                          const char *name,const char *signature,
                          const DexProperty *properties,size_t property_count,
                          char **js,char err[256]);
/* Compile a Kotlin suspend entry. One configured no-argument suspend interface
 * method yields a request. Call resume(value) or fail(error) once per request.
 * Its receiver is an entry argument of the configured interface type. */
typedef struct {const char *owner,*method;} DexSuspendPoint;
int dex_aot_compile_resumable(const void *image,size_t size,const char *class_desc,
                             const char *name,const char *signature,const DexSuspendPoint *point,
                             char **js,char err[256]);
#endif
