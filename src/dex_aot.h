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
/* Trusted adapter expressions are supplied by the embedding application,
 * never by an APK. Each expression is a function taking the exact DEX
 * arguments (receiver first for instance methods). Array/host helpers are
 * private to the generated bundle. */
enum { DEX_HOST_VIRTUAL, DEX_HOST_SUPER, DEX_HOST_DIRECT, DEX_HOST_STATIC,
       DEX_HOST_INTERFACE, DEX_HOST_NEW, DEX_HOST_SGET, DEX_HOST_CAST };
typedef struct {
 unsigned kind;
 const char *owner,*member,*signature,*function;
} DexHostBinding;
typedef struct {
 const DexProperty *properties; size_t property_count;
 /* A non-NULL point with NULL owner/method allows only synchronous
  * completion of a Kotlin suspend entry (no bound I/O). */
 const DexSuspendPoint *suspend;
 const DexHostBinding *bindings; size_t binding_count;
 /* Resolve an inherited instance method on the manifest entry class.
  * The synthetic receiver has identity but NO usable instance state.
  * Any field access fails, so this is not Android source initialization. */
 unsigned stateless_receiver;
} DexAotOptions;
int dex_aot_compile_ex(const void *image,size_t size,const char *class_desc,
                       const char *name,const char *signature,const DexAotOptions *options,
                       char **js,char err[256]);
#endif
