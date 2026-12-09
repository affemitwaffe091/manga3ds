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
       DEX_HOST_INTERFACE, DEX_HOST_NEW, DEX_HOST_SGET, DEX_HOST_CAST,
       DEX_HOST_TYPE, DEX_HOST_SEED,
       DEX_HOST_PROFILE=0x100 }; /* Only an authenticated, explicitly selected ABI profile. */
typedef struct {
 unsigned kind;
 const char *owner,*member,*signature,*function;
} DexHostBinding;
typedef struct {
 const char *owner,*method,*signature,*key;
} DexHostCallback;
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
 /* Optional authenticated ABI profile: internal shared framework replacements,
  * explicit receiver field seeds, callback entry points, and input adaptation.
  * Never populate from extension metadata. No profile defaults are enabled. */
 unsigned trusted_profile;
 unsigned fuel;
 const DexHostCallback *callbacks; size_t callback_count;
 const char *input_adapter;
} DexAotOptions;
int dex_aot_compile_ex(const void *image,size_t size,const char *class_desc,
                       const char *name,const char *signature,const DexAotOptions *options,
                       char **js,char err[256]);
/* Developer probe for a narrow R8 source-factory pattern. This discovers
 * constant byte selectors, not full source constructor semantics. Only use
 * for metadata evaluation after authenticating the APK. */
#define DEX_FACTORY_MAX 32
typedef struct {
 char source[240],field[128];
 int value;
} DexFactoryVariant;
int dex_aot_factory_variants(const void *image,size_t size,const char *factory,
    DexFactoryVariant variants[DEX_FACTORY_MAX],size_t *count,char err[256]);
int dex_aot_factory_getter(const void *image,size_t size,const char *factory,
    size_t index,const char *getter,char **js,char err[256]);
#endif
