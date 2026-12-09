#ifndef MANGA_KEI_READER_HOST_H
#define MANGA_KEI_READER_HOST_H
#include "kei_host.h"
#include "kei_bindings.h"
#include "dex_http.h"
#include "dex_coroutines.h"
#define CHAPTER "Leu/kanade/tachiyomi/source/model/SChapter;"
#define CHAPTER_COMP "Leu/kanade/tachiyomi/source/model/SChapter$Companion;"
#define CHAPTER_PAGE "Leu/kanade/tachiyomi/source/model/Page;"
#define UPDATE "Leu/kanade/tachiyomi/source/model/SMangaUpdate;"
#define HTTP_SOURCE "Leu/kanade/tachiyomi/source/online/HttpSource;"
#define STRATEGY_CONST "(n)=>{const v=hostConstant(n,'updateStrategy',{name:n});enums.set(v,{ordinal:n==='ALWAYS_UPDATE'?0:1,name:n});return v}"
#define STRATEGY_MAKE "(n)=>{const v=hostConstant(n,'updateStrategy',{name:n});enums.set(v,{ordinal:n==='ALWAYS_UPDATE'?0:1,name:n});return v}"
#define CH_SET(member,key) {DEX_HOST_INTERFACE,CHAPTER,member,STR,"(v,x)=>{if(x!==0&&typeof x!=='string')throw Error('SChapter string');hostData(v,'chapter')." key "=x===0?null:x}"}
#define KEI_READER_MODEL_BINDINGS \
 STR_GET("getArtist","artist"),STR_GET("getAuthor","author"),STR_GET("getDescription","description"),STR_GET("getGenre","genre"), \
 {DEX_HOST_INTERFACE,SMANGA,"getStatus","()I","v=>hostData(v,'manga').status|0"}, \
 {DEX_HOST_INTERFACE,SMANGA,"getInitialized","()Z","v=>Number(!!hostData(v,'manga').initialized)"}, \
 {DEX_HOST_INTERFACE,SMANGA,"getUpdate_strategy","()" STRATEGY,"v=>(" STRATEGY_MAKE ")(hostData(v,'manga').updateStrategy)"}, \
 {DEX_HOST_STATIC,STRATEGY,"values","()[" STRATEGY,"()=>{const a=makeArray(6,0,2);arrSet(a,0,(" STRATEGY_MAKE ")('ALWAYS_UPDATE'),1);arrSet(a,1,(" STRATEGY_MAKE ")('ONLY_FETCH_ONCE'),1);return a}"}, \
 {DEX_HOST_INTERFACE,SMANGA,"getMemo","()Lkotlinx/serialization/json/JsonObject;","v=>hostData(hostData(v,'manga').memo,'json')"}, \
 {DEX_HOST_SGET,CHAPTER,"Companion",CHAPTER_COMP,"()=>hostConstant('SChapter.Companion','chapterCompanion',{})"}, \
 {DEX_HOST_VIRTUAL,CHAPTER_COMP,"create","()" CHAPTER,"v=>{hostData(v,'chapterCompanion');return hostTag('chapter',{url:'',name:'',chapterNumber:-1,scanlator:null,dateUpload:0,memo:{}})}"}, \
 CH_SET("setUrl","url"),CH_SET("setName","name"),CH_SET("setScanlator","scanlator"), \
 {DEX_HOST_INTERFACE,CHAPTER,"setChapter_number","(F)V","(v,x)=>{hostData(v,'chapter').chapterNumber=x}"}, \
 {DEX_HOST_INTERFACE,CHAPTER,"setDate_upload","(J)V","(v,x)=>{const n=Number(x);if(!Number.isSafeInteger(n))throw Error('Chapter date range');hostData(v,'chapter').dateUpload=n}"}, \
 {DEX_HOST_INTERFACE,CHAPTER,"setMemo","(Lkotlinx/serialization/json/JsonObject;)V","(v,x)=>{hostData(v,'chapter').memo=hostData(x,'json')}"}, \
 {DEX_HOST_CAST,CHAPTER,NULL,NULL,"v=>hostIs(v,'chapter')"}, \
 {DEX_HOST_NEW,UPDATE,NULL,NULL,"()=>hostTag('mangaUpdate',{})"}, \
 {DEX_HOST_DIRECT,UPDATE,"<init>","(" SMANGA "Ljava/util/List;)V","(v,m,a)=>{const r=hostData(v,'mangaUpdate');r.manga=hostData(m,'manga');r.chapters=hostData(a,'list').items.slice();if(!r.chapters.every(x=>hostIs(x,'chapter')))throw Error('Chapter model')}"}, \
 {DEX_HOST_NEW,CHAPTER_PAGE,NULL,NULL,"()=>hostTag('page',{})"}, \
 {DEX_HOST_DIRECT,CHAPTER_PAGE,"<init>","(ILjava/lang/String;Ljava/lang/String;Landroid/net/Uri;)V","(v,i,u,img,uri)=>{const p=hostData(v,'page');if(uri!==0||!Number.isInteger(i)||i<0||typeof u!=='string'||typeof img!=='string')throw Error('Page model');p.index=i;p.url=u;p.imageUrl=img}"}, \
 {DEX_HOST_VIRTUAL,CHAPTER_PAGE,"getIndex","()I","v=>hostData(v,'page').index|0"}, \
 {DEX_HOST_VIRTUAL,CHAPTER_PAGE,"getUrl","()Ljava/lang/String;","v=>hostData(v,'page').url??0"}, \
 {DEX_HOST_VIRTUAL,CHAPTER_PAGE,"getImageUrl","()Ljava/lang/String;","v=>hostData(v,'page').imageUrl??0"}, \
 {DEX_HOST_TYPE,HTTP_SOURCE,NULL,NULL,"1"}, \
 {DEX_HOST_SUPER,HTTP_SOURCE,"headersBuilder","()" HTTP_HEADERS_BUILDER,"v=>hostTag('headersBuilder',{headers:Object.create(null)})"}, \
 {DEX_HOST_VIRTUAL,HTTP_SOURCE,"getHeaders","()" HTTP_HEADERS,"v=>hostTag('headers',{headers:{...hostData(callback('headers',v),'headersBuilder').headers}})"}, \
 {DEX_HOST_TYPE,"Leu/kanade/tachiyomi/source/ConfigurableSource;",NULL,NULL,"1"}
#endif
