#ifndef MANGA_KEI_PROFILE_DARK_H
#define MANGA_KEI_PROFILE_DARK_H
#include "kei_reader_host.h"
/* Exact, authenticated v1.6.1 ABI compatibility profile. Only the generated
 * Keiyoushi framework's HTTP client/await service and its concurrency map
 * are adapted. All provider-specific DEX (including URLs, selectors,
 * catalogue, chapter extraction, sorting, page mapping) is compiled.
 * This is not a generic APK patcher. Never use these bindings on another DEX. */
#define DARK_DEX_SHA "f740106942c11bdf03cfd7ccab7f1cefad25464754c73d48350e43c915baf660"
#define DARK_APK_SHA "dfa1bc0e33951cc623be6957d0056bef270079e4fbaddf4953c4f47a927cb58f"
#define DARK_PKG "eu.kanade.tachiyomi.extension.en.darklegacycomics"
#define DARK_ENTRY "Lkeiyoushi/source/Generated;"
static const DexHostBinding dark_bindings[]={
 JAVA_BINDINGS,JAVA_MORE_BINDINGS,HTTP_BINDINGS,CORO_BINDINGS,KEI_MODEL_BINDINGS,KEI_READER_MODEL_BINDINGS,
 {DEX_HOST_PROFILE|DEX_HOST_SEED,"Ld0;","b","Ljava/util/concurrent/ConcurrentHashMap;","()=>hostTag('concurrentMap',{map:new Map()})"},
 {DEX_HOST_PROFILE|DEX_HOST_VIRTUAL,"Ld0;","getClient","()" HTTP_CLIENT,"v=>{if(v!==sourceReceiver)throw Error('Unexpected source');return hostTag('client',{})}"},
 {DEX_HOST_PROFILE|DEX_HOST_STATIC,"Lk0;","a","(" HTTP_CLIENT HTTP_REQUEST "ZLkotlin/coroutines/jvm/internal/ContinuationImpl;)Ljava/lang/Object;",
   "(client,request,check,frame)=>{hostData(client,'client');const q=hostData(request,'request');if(q.method!=='GET'||q.tags.size!==1||[...q.tags.values()].some(t=>enums.get(t)?.name!=='DOCUMENT'))throw Error('Unsupported request profile');"
   "const r=__aotFetch(q.url,q.headers);if(check&&(r.status<200||r.status>=300))throw javaError('IOException','HTTP '+r.status);return hostTag('response',{...r,closed:false})}"}
};
static const DexHostCallback dark_page_callbacks[]={
 {DARK_ENTRY,"headersBuilder","()" HTTP_HEADERS_BUILDER,"headers"}
};
static const DexHostCallback dark_chapter_callbacks[]={
 {DARK_ENTRY,"headersBuilder","()" HTTP_HEADERS_BUILDER,"headers"},
 {"Lk;","compare","(Ljava/lang/Object;Ljava/lang/Object;)I","compare"},
 {"Ly;","invoke","(Ljava/lang/Object;Ljava/lang/Object;)Ljava/lang/Object;","invoke2"},
 {"Lx;","invoke","(Ljava/lang/Object;Ljava/lang/Object;)Ljava/lang/Object;","invoke2"}
};
#define DARK_CHAPTER_INPUT "(a)=>{const v=a[0];if(!v||typeof v.url!=='string'||typeof v.title!=='string')throw Error('Invalid manga input');v.memo=hostTag('json',Object.create(null));return [hostTag('manga',v),hostTag('list',{items:[],mutable:false}),0,1]}"
#define DARK_PAGE_INPUT "(a)=>{const v=a[0];if(!v||typeof v.url!=='string'||typeof v.name!=='string'||!Number.isSafeInteger(v.dateUpload))throw Error('Invalid chapter input');v.dateUpload=BigInt(v.dateUpload);v.memo=hostTag('json',Object.create(null));return [hostTag('chapter',v)]}"
#define DARK_IMAGE_INPUT "(a)=>{const v=a[0];if(!v||typeof v.imageUrl!=='string'||typeof v.url!=='string'||!Number.isInteger(v.index))throw Error('Invalid page input');return [hostTag('page',v)]}"
#endif
