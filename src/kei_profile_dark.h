#ifndef MANGA_KEI_PROFILE_DARK_H
#define MANGA_KEI_PROFILE_DARK_H
#include "kei_reader_host.h"
#include <stdbool.h>
#include "dex_serialization.h"
/* Exact, authenticated v1.6.1 ABI compatibility profile. Only the generated
 * Keiyoushi framework's HTTP client/await service and its concurrency map
 * are adapted. All provider-specific DEX (including URLs, selectors,
 * catalogue, chapter extraction, sorting, page mapping) is compiled.
 * This is not a generic APK patcher. Never use these bindings on another DEX. */
#define DARK_DEX_SHA "f740106942c11bdf03cfd7ccab7f1cefad25464754c73d48350e43c915baf660"
#define DARK_APK_SHA "dfa1bc0e33951cc623be6957d0056bef270079e4fbaddf4953c4f47a927cb58f"
#define DARK_PKG "eu.kanade.tachiyomi.extension.en.darklegacycomics"
#define DARK_ENTRY "Lkeiyoushi/source/Generated;"
/* Common adapter implementations. Obfuscated identifiers are selected only
 * after checking both original APK and DEX hashes against reviewed profiles. */
static const DexHostBinding reader_common_bindings[]={
 JAVA_BINDINGS,JAVA_MORE_BINDINGS,HTTP_BINDINGS,CORO_BINDINGS,KEI_MODEL_BINDINGS,KEI_READER_MODEL_BINDINGS,SERIALIZATION_BINDINGS
};
#define FRAMEWORK_AWAIT_SIG "(" HTTP_CLIENT HTTP_REQUEST "ZLkotlin/coroutines/jvm/internal/ContinuationImpl;)Ljava/lang/Object;"
#define FRAMEWORK_AWAIT_UNCHECKED_SIG "(" HTTP_CLIENT HTTP_REQUEST "Lkotlin/coroutines/jvm/internal/ContinuationImpl;)Ljava/lang/Object;"
#define FRAMEWORK_AWAIT_UNCHECKED "(client,request,frame)=>{hostData(client,'client');const q=hostData(request,'request');if(q.method!=='GET'||q.tags.size!==1||[...q.tags.values()].some(t=>enums.get(t)?.name!=='DOCUMENT'))throw Error('Unsupported request profile');const r=__aotFetch(q.url,q.headers);return hostTag('response',{...r,closed:false})}"
#define FRAMEWORK_AWAIT "(client,request,check,frame)=>{hostData(client,'client');const q=hostData(request,'request');if(q.method!=='GET'||q.tags.size!==1||[...q.tags.values()].some(t=>enums.get(t)?.name!=='DOCUMENT'))throw Error('Unsupported request profile');const r=__aotFetch(q.url,q.headers);if(check&&(r.status<200||r.status>=300))throw javaError('IOException','HTTP '+r.status);return hostTag('response',{...r,closed:false})}"
typedef struct {
 const char *package,*apk_sha,*dex_sha,*entry,*framework,*map_field,*await_owner,*await_name;
 uint32_t version;
 const DexHostCallback *callbacks;size_t callback_count;
 const DexHostBinding *extra;size_t extra_count;bool text_pages;
 bool unchecked_await;
} KeiReaderProfile;
static const DexHostCallback dark_chapter_callbacks[]={
 {DARK_ENTRY,"headersBuilder","()" HTTP_HEADERS_BUILDER,"headers"},
 {"Lk;","compare","(Ljava/lang/Object;Ljava/lang/Object;)I","compare"},
 {"Ly;","invoke","(Ljava/lang/Object;Ljava/lang/Object;)Ljava/lang/Object;","invoke2"},
 {"Lx;","invoke","(Ljava/lang/Object;Ljava/lang/Object;)Ljava/lang/Object;","invoke2"}
};
static const DexHostCallback existential_callbacks[]={
 {DARK_ENTRY,"headersBuilder","()" HTTP_HEADERS_BUILDER,"headers"},
 {"Lh;","compare","(Ljava/lang/Object;Ljava/lang/Object;)I","compare"},
 {"Lv;","invoke","(Ljava/lang/Object;Ljava/lang/Object;)Ljava/lang/Object;","invoke2"},
 {"Lw;","invoke","(Ljava/lang/Object;Ljava/lang/Object;)Ljava/lang/Object;","invoke2"}
};
static const DexHostCallback swords_callbacks[]={
 {DARK_ENTRY,"headersBuilder","()" HTTP_HEADERS_BUILDER,"headers"},
 {"Lh;","compare","(Ljava/lang/Object;Ljava/lang/Object;)I","compare"},
 {"Lt;","invoke","(Ljava/lang/Object;Ljava/lang/Object;)Ljava/lang/Object;","invoke2"},
 {"Lu;","invoke","(Ljava/lang/Object;Ljava/lang/Object;)Ljava/lang/Object;","invoke2"}
};
/* This exact field is initialized by the original constructor with the
 * format dd MMM yyyy and Locale.US; no HTML/URL/provider logic is replaced. */
static const DexHostBinding swords_fields[]={
 {DEX_HOST_PROFILE|DEX_HOST_SEED,DARK_ENTRY,"c","Ljava/time/format/DateTimeFormatter;","()=>hostTag('dateFmt',{pattern:'dd MMM yyyy'})"}
};
static const KeiReaderProfile reader_profiles[]={
 {DARK_PKG,DARK_APK_SHA,DARK_DEX_SHA,DARK_ENTRY,"Ld0;","b","Lk0;","a",106001,
  dark_chapter_callbacks,sizeof dark_chapter_callbacks/sizeof *dark_chapter_callbacks},
 {"eu.kanade.tachiyomi.extension.en.existentialcomics",
  "3457f04ce67a18bb63a058981949ad19c2bb9f66f98b775a7cd267debcad2669",
  "6efb494bb94f87cce79882c1f34ffce19ee588658ea659b5e2704c0cbebec622",
  DARK_ENTRY,DARK_ENTRY,"b","Lh0;","a",106001,
  existential_callbacks,sizeof existential_callbacks/sizeof *existential_callbacks},
 {"eu.kanade.tachiyomi.extension.en.swordscomic",
  "b2799ab479ef6666a17d8a0a240673b0df5b08bca7046888da515e72c11f0831",
  "120e9610a658a6ac96c10f59e19601d8bc4f1e0fa5be382b13ee5529d6ac92c8",
  DARK_ENTRY,DARK_ENTRY,"b","Lf0;","a",106002,
  swords_callbacks,sizeof swords_callbacks/sizeof *swords_callbacks,
  swords_fields,sizeof swords_fields/sizeof *swords_fields,true},
 {"eu.kanade.tachiyomi.extension.en.saturdaymorningbreakfastcomics",
  "8a513f16a7ded7faf1ffea06c8ad5826e45c94a675f4e3fc1ef7d8e97e8ea377",
  "726d970df086e2256639177333695121515c3a7d1efc1c4b8eb5dd4a33b4c600",
  DARK_ENTRY,DARK_ENTRY,"b","Lf0;","a",106002,
  swords_callbacks,sizeof swords_callbacks/sizeof *swords_callbacks,
  NULL,0,true,true}
};
#define READER_CHAPTER_INPUT "(a)=>{const v=a[0];if(!v||typeof v.url!=='string'||typeof v.title!=='string')throw Error('Invalid manga input');v.memo=hostTag('json',Object.create(null));return [hostTag('manga',v),hostTag('list',{items:[],mutable:false}),0,1]}"
#define READER_PAGE_INPUT "(a)=>{const v=a[0];if(!v||typeof v.url!=='string'||typeof v.name!=='string'||!Number.isSafeInteger(v.dateUpload))throw Error('Invalid chapter input');v.dateUpload=BigInt(v.dateUpload);v.memo=hostTag('json',Object.create(null));return [hostTag('chapter',v)]}"
#define READER_IMAGE_INPUT "(a)=>{const v=a[0];if(!v||typeof v.imageUrl!=='string'||typeof v.url!=='string'||!Number.isInteger(v.index))throw Error('Invalid page input');return [hostTag('page',v)]}"
#endif
