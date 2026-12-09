#ifndef MANGA_KEI_HOST_H
#define MANGA_KEI_HOST_H
#include "dex_java.h"
#include "dex_java_more.h"
#define SMANGA "Leu/kanade/tachiyomi/source/model/SManga;"
#define COMPANION "Leu/kanade/tachiyomi/source/model/SManga$Companion;"
#define STR "(Ljava/lang/String;)V"
#define STR_SET(member,key) {DEX_HOST_INTERFACE,SMANGA,member,STR,"(v,x)=>{if(x!==0&&typeof x!=='string')throw Error('SManga string');hostData(v,'manga')." key "=x===0?null:x}"}
#define STR_GET(member,key) {DEX_HOST_INTERFACE,SMANGA,member,"()Ljava/lang/String;","v=>hostData(v,'manga')." key "??0"}
#define STRATEGY "Leu/kanade/tachiyomi/source/model/UpdateStrategy;"
#define PAGE "Leu/kanade/tachiyomi/source/model/MangasPage;"
 #define KEI_MODEL_BINDINGS \
 {DEX_HOST_SGET,SMANGA,"Companion",COMPANION,"()=>hostConstant('SManga.Companion','mangaCompanion',{})"}, \
 {DEX_HOST_VIRTUAL,COMPANION,"create","()" SMANGA,"v=>{hostData(v,'mangaCompanion');return hostTag('manga',{url:'',title:'',thumbnailUrl:null,author:null,artist:null,description:null,genre:null,status:0,initialized:false,updateStrategy:'ALWAYS_UPDATE',memo:{}})}"}, \
 STR_SET("setUrl","url"),STR_SET("setTitle","title"),STR_SET("setThumbnail_url","thumbnailUrl"), \
 STR_SET("setArtist","artist"),STR_SET("setAuthor","author"),STR_SET("setDescription","description"),STR_SET("setGenre","genre"), \
 STR_GET("getUrl","url"),STR_GET("getTitle","title"),STR_GET("getThumbnail_url","thumbnailUrl"), \
 {DEX_HOST_INTERFACE,SMANGA,"setStatus","(I)V","(v,x)=>{if(!Number.isInteger(x))throw Error('SManga status');hostData(v,'manga').status=x}"}, \
 {DEX_HOST_INTERFACE,SMANGA,"setInitialized","(Z)V","(v,x)=>{hostData(v,'manga').initialized=!!x}"}, \
 {DEX_HOST_INTERFACE,SMANGA,"setMemo","(Lkotlinx/serialization/json/JsonObject;)V","(v,x)=>{hostData(v,'manga').memo=hostData(x,'json')}"}, \
 {DEX_HOST_SGET,STRATEGY,"ALWAYS_UPDATE",STRATEGY,"()=>{const v=hostConstant('ALWAYS_UPDATE','updateStrategy',{name:'ALWAYS_UPDATE'});enums.set(v,{ordinal:0,name:v.name});return v}"}, \
 {DEX_HOST_SGET,STRATEGY,"ONLY_FETCH_ONCE",STRATEGY,"()=>{const v=hostConstant('ONLY_FETCH_ONCE','updateStrategy',{name:'ONLY_FETCH_ONCE'});enums.set(v,{ordinal:1,name:v.name});return v}"}, \
 {DEX_HOST_INTERFACE,SMANGA,"setUpdate_strategy","(" STRATEGY ")V","(v,x)=>{hostData(v,'manga').updateStrategy=hostData(x,'updateStrategy').name}"}, \
 {DEX_HOST_CAST,SMANGA,NULL,NULL,"v=>hostIs(v,'manga')"}, \
 {DEX_HOST_NEW,PAGE,NULL,NULL,"()=>hostTag('mangasPage',{})"}, \
 {DEX_HOST_DIRECT,PAGE,"<init>","(Ljava/util/List;Z)V","(v,a,next)=>{const p=hostData(v,'mangasPage');p.mangas=hostData(a,'list').items.slice();if(!p.mangas.every(x=>hostIs(x,'manga')))throw Error('MangasPage entries');p.hasNextPage=!!next}"}
static const DexHostBinding kei_host_bindings[]={JAVA_BINDINGS,JAVA_MORE_BINDINGS,KEI_MODEL_BINDINGS
};
#define KEI_HOST_BINDING_COUNT (sizeof(kei_host_bindings)/sizeof(*kei_host_bindings))
#endif
