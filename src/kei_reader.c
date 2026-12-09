#include "kei_reader.h"
#include "kei_profile_dark.h"
#include "runtime.h"
#include "kei_text_page.h"
#include "kei_catalog.h"
#include <mbedtls/md.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct KeiReader{char *catalogue,*chapter,*page,*image;bool newer,text_pages,one_based_pages;AotRuntime *runtime;CURL *connection;CURLM *image_pool;};
static const char *str(json_t *j,const char *key){return json_string_value(json_object_get(j,key));}
static int hash_matches(const void *p,size_t n,const char *expected){
 const mbedtls_md_info_t *md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
 unsigned char hash[32];char hex[65];
 if(!md||mbedtls_md(md,p,n,hash))return 0;
 for(unsigned i=0;i<32;i++)snprintf(hex+2*i,3,"%02x",hash[i]);
 return !strcmp(hex,expected);
}
/* Reviewed multilingual factory ABI profiles; catalogue-only or full reader.
 * Factory selectors are discovered from the authenticated DEX at runtime. */
typedef struct {
 const char *package,*apk_sha,*dex_sha,*concrete,*framework,*map_field,*await_owner;
 uint32_t version;bool full_reader;
} FactoryCatalogueProfile;
static const FactoryCatalogueProfile factory_catalogues[]={
 {"eu.kanade.tachiyomi.extension.all.webtoons",
  "574b4dfb46ef7ac64e0ab862ca80b645f27f0aecab8c8729ac22da840e5d9710",
  "bda51eb61c69a15c2ac9bcfe7dffe1171d8cd0ae530973f7dd9ff1d773866600",
  "Ly;","Ly;","e","Lb1;",106005},
 {"eu.kanade.tachiyomi.extension.all.mangapluscreators",
  "0d712a6d309bc285c37847aa378ec84e76e77f101fe537443be0dedc267ae8c1",
  "2b575836728b1571ebe2cc77435980a2a9d3f35b3e42791ecead59881067f8fd",
  "Lo;","Lc0;","b","Lq1;",106002,true}
};
static const FactoryCatalogueProfile *factory_profile(const apk_extension *apk,const char *hex){
 if(!apk||!hex||strcmp(apk->entry_class,DARK_ENTRY))return NULL;
 for(size_t i=0;i<sizeof factory_catalogues/sizeof *factory_catalogues;i++){
  const FactoryCatalogueProfile *p=factory_catalogues+i;
  if(!strcmp(apk->package,p->package)&&apk->version_code==p->version&&
     !strcmp(hex,p->apk_sha)&&hash_matches(apk->dex,apk->dex_size,p->dex_sha))return p;
 }
 return NULL;
}
bool kei_factory_catalogue_available(const apk_extension *apk,const char *hex){
 return factory_profile(apk,hex)!=NULL;
}
void kei_reader_close(KeiReader *r){if(r){runtime_aot_close(r->runtime);if(r->connection)curl_easy_cleanup(r->connection);if(r->image_pool)curl_multi_cleanup(r->image_pool);free(r->catalogue);free(r->chapter);free(r->page);free(r->image);free(r);}}
KeiReader *kei_reader_compile(const apk_extension *apk,const char *archive_hash,bool newer,char err[256]){
 if(!newer){snprintf(err,256,"Converted reading requires a New 3DS for now");return NULL;}
 const KeiReaderProfile *profile=NULL;
 if(apk&&archive_hash)for(size_t i=0;i<sizeof reader_profiles/sizeof *reader_profiles;i++){
  const KeiReaderProfile *p=reader_profiles+i;
  if(!strcmp(archive_hash,p->apk_sha)&&!strcmp(apk->package,p->package)&&
     apk->version_code==p->version&&!strcmp(apk->entry_class,p->entry)&&
     hash_matches(apk->dex,apk->dex_size,p->dex_sha)){profile=p;break;}
 }
 if(!profile){snprintf(err,256,"No verified reader ABI profile for this APK version");return NULL;}
 DexHostBinding bindings[sizeof reader_common_bindings/sizeof *reader_common_bindings+3+16];
 memcpy(bindings,reader_common_bindings,sizeof reader_common_bindings);
 size_t count=sizeof reader_common_bindings/sizeof *reader_common_bindings;
 bindings[count++]=(DexHostBinding){DEX_HOST_PROFILE|DEX_HOST_SEED,profile->framework,profile->map_field,"Ljava/util/concurrent/ConcurrentHashMap;","()=>hostTag('concurrentMap',{map:new Map()})"};
 bindings[count++]=(DexHostBinding){DEX_HOST_PROFILE|DEX_HOST_VIRTUAL,profile->framework,"getClient","()" HTTP_CLIENT,"v=>{if(v!==sourceReceiver)throw Error('Unexpected source');return hostTag('client',{})}"};
 bindings[count++]=(DexHostBinding){DEX_HOST_PROFILE|DEX_HOST_STATIC,profile->await_owner,profile->await_name,profile->unchecked_await?FRAMEWORK_AWAIT_UNCHECKED_SIG:FRAMEWORK_AWAIT_SIG,profile->unchecked_await?FRAMEWORK_AWAIT_UNCHECKED:FRAMEWORK_AWAIT};
 if(profile->extra_count>16){snprintf(err,256,"Profile binding limit");return NULL;}
 for(size_t i=0;i<profile->extra_count;i++)bindings[count++]=profile->extra[i];
 KeiReader *r=calloc(1,sizeof(*r));if(!r){snprintf(err,256,"Reader allocation");return NULL;}r->newer=newer;r->text_pages=profile->text_pages;
 DexSuspendPoint point={0};
 DexAotOptions opts={.bindings=bindings,.binding_count=count,
  .suspend=&point,.stateless_receiver=1,.trusted_profile=1,.fuel=5000000,
  .properties=kei_chapter_properties,.property_count=KEI_CHAPTER_PROPERTY_COUNT,
  .callbacks=profile->callbacks,.callback_count=profile->callback_count,
  .input_adapter=READER_CHAPTER_INPUT};
 opts.input_adapter=NULL;opts.callback_count=1;
 if(dex_aot_compile_ex(apk->dex,apk->dex_size,apk->entry_class,"getPopularManga",
    "(ILkotlin/coroutines/Continuation;)Ljava/lang/Object;",&opts,&r->catalogue,err))goto fail;
 opts.input_adapter=READER_CHAPTER_INPUT;opts.callback_count=profile->callback_count;
 if(dex_aot_compile_ex(apk->dex,apk->dex_size,apk->entry_class,"getMangaUpdate",
    "(" SMANGA "Ljava/util/List;ZZLkotlin/coroutines/Continuation;)Ljava/lang/Object;",&opts,&r->chapter,err))goto fail;
 opts.callback_count=1;
 opts.input_adapter=READER_PAGE_INPUT;
 if(dex_aot_compile_ex(apk->dex,apk->dex_size,apk->entry_class,"getPageList",
    "(" CHAPTER "Lkotlin/coroutines/Continuation;)Ljava/lang/Object;",&opts,&r->page,err))goto fail;
 opts.suspend=NULL;opts.input_adapter=READER_IMAGE_INPUT;
 if(dex_aot_compile_ex(apk->dex,apk->dex_size,apk->entry_class,"imageRequest",
    "(" CHAPTER_PAGE ")" HTTP_REQUEST,&opts,&r->image,err))goto fail;
 err[0]=0;return r;
fail:kei_reader_close(r);return NULL;
}
static json_t *run(KeiReader *r,const char *fn,json_t *input,atomic_bool *cancel,const char *fixture,char err[256]){
 if(!r||!fn||!input){snprintf(err,256,"Open a converted source first");return NULL;}
 char *raw=json_dumps(input,JSON_COMPACT|JSON_ENSURE_ASCII|JSON_ENCODE_ANY);
 if(!raw){snprintf(err,256,"Reader input allocation");return NULL;}
 char *out=NULL;int rc=-1;
#ifndef __3DS__
 if(fixture){
  json_t *quoted=json_string(raw);
  char *arg=quoted?json_dumps(quoted,JSON_ENCODE_ANY|JSON_ENSURE_ASCII):NULL;json_decref(quoted);
  size_t cap=arg?strlen(fn)+strlen(arg)+80:0;char *expr=cap&&cap<=1024*1024?malloc(cap):NULL;
  if(expr){int n=snprintf(expr,cap,"JSON.stringify((%s)(JSON.parse(%s)))",fn,arg);
   if(n>=0&&(size_t)n<cap)rc=runtime_eval_aot_fixture(expr,n,fixture,&out,err);
  }else snprintf(err,256,"Reader fixture expression limit");
  free(expr);free(arg);
 }else
#else
 (void)fixture;
#endif
 {
  unsigned slot=fn==r->catalogue?0:fn==r->chapter?1:fn==r->page?2:3;
  rc=runtime_aot_call(&r->runtime,slot,fn,raw,r->newer,&r->connection,cancel,&out,err);
 }
 free(raw);if(rc){free(out);return NULL;}
 json_error_t je;json_t *res=json_loads(out,JSON_REJECT_DUPLICATES,&je);free(out);
 if(!res)snprintf(err,256,"Invalid converted reader result");
 return res;
}
json_t *kei_reader_catalogue(KeiReader *r,atomic_bool *cancel,char err[256]){
 if(!r)return NULL;
 json_t *arg=json_integer(1);if(!arg){snprintf(err,256,"Catalogue argument allocation");return NULL;}
 json_t *result=run(r,r->catalogue,arg,cancel,NULL,err);json_decref(arg);
 if(!result)return NULL;
 json_t *out=kei_catalog_validate(result,err);json_decref(result);return out;
}
KeiReader *kei_factory_reader_compile(const apk_extension *apk,const char *hex,size_t variant,
    bool newer,atomic_bool *cancel,char err[256]){
 const FactoryCatalogueProfile *p=factory_profile(apk,hex);
 if(!newer||!p){snprintf(err,256,"No verified factory catalogue ABI for this APK/device");return NULL;}
 DexFactoryVariant *v=calloc(DEX_FACTORY_MAX,sizeof *v);size_t n=0;
 if(!v){snprintf(err,256,"Factory allocation");return NULL;}
 KeiReader *out=NULL,*r=calloc(1,sizeof *r);
 if(!r){free(v);snprintf(err,256,"Factory reader allocation");return NULL;}r->newer=newer;
 if(dex_aot_factory_variants(apk->dex,apk->dex_size,apk->entry_class,v,&n,err))goto done;
 if(variant>=n||strcmp(v[variant].source,p->concrete)||!v[variant].field[0]){
  snprintf(err,256,"Unsupported concrete factory variant");goto done;
 }
 DexHostBinding bindings[sizeof reader_common_bindings/sizeof *reader_common_bindings+5];
 memcpy(bindings,reader_common_bindings,sizeof reader_common_bindings);
 size_t count=sizeof reader_common_bindings/sizeof *reader_common_bindings;
 char seed[32];snprintf(seed,sizeof seed,"()=>%d",v[variant].value);
 bindings[count++]=(DexHostBinding){DEX_HOST_PROFILE|DEX_HOST_SEED,v[variant].source,v[variant].field,"B",seed};
 bindings[count++]=(DexHostBinding){DEX_HOST_PROFILE|DEX_HOST_SEED,p->framework,p->map_field,"Ljava/util/concurrent/ConcurrentHashMap;","()=>hostTag('concurrentMap',{map:new Map()})"};
 bindings[count++]=(DexHostBinding){DEX_HOST_PROFILE|DEX_HOST_VIRTUAL,p->framework,"getClient","()" HTTP_CLIENT,"v=>{if(v!==sourceReceiver)throw Error('Unexpected source');return hostTag('client',{})}"};
 bindings[count++]=(DexHostBinding){DEX_HOST_PROFILE|DEX_HOST_STATIC,p->await_owner,"a",FRAMEWORK_AWAIT_SIG,FRAMEWORK_AWAIT};
 DexHostCallback cb[]={
  {v[variant].source,"headersBuilder","()" HTTP_HEADERS_BUILDER,"headers"},
  {"Le0;","invoke","(Ljava/lang/Object;)Ljava/lang/Object;","invoke1"},
  {"Ll0;","invoke","(Ljava/lang/Object;)Ljava/lang/Object;","invoke1"},
  {"Lx;","invoke","(Ljava/lang/Object;Ljava/lang/Object;)Ljava/lang/Object;","invoke2"},
  {"Ly;","invoke","(Ljava/lang/Object;Ljava/lang/Object;)Ljava/lang/Object;","invoke2"},
  {"Ld1;","deserialize","(" SER_DEC ")Ljava/lang/Object;","deserialize"},
  {"Lj1;","deserialize","(" SER_DEC ")Ljava/lang/Object;","deserialize"},
  {"Lr0;","deserialize","(" SER_DEC ")Ljava/lang/Object;","deserialize"},
  {"Ls;","invoke","()Ljava/lang/Object;","invoke0"},
  {"Lu0;","deserialize","(" SER_DEC ")Ljava/lang/Object;","deserialize"},
  {"Lx0;","deserialize","(" SER_DEC ")Ljava/lang/Object;","deserialize"}
 };
 /* Only this reviewed APK uses the injected Json service binding. */
 if(p->full_reader)bindings[count++]=(DexHostBinding){DEX_HOST_PROFILE|DEX_HOST_SGET,"Lq;","a",SER_JSON,"()=>hostConstant('Json.injected','jsonCodec',{})"};
 DexSuspendPoint point={0};
 DexAotOptions opts={.bindings=bindings,.binding_count=count,.suspend=&point,.stateless_receiver=1,
  .trusted_profile=1,.fuel=5000000,.properties=kei_chapter_properties,
  .property_count=KEI_CHAPTER_PROPERTY_COUNT,.callbacks=cb,.callback_count=1};
 if(cancel&&atomic_load(cancel)){snprintf(err,256,"Cancelled");goto done;}
 if(dex_aot_compile_ex(apk->dex,apk->dex_size,v[variant].source,"getPopularManga",
    "(ILkotlin/coroutines/Continuation;)Ljava/lang/Object;",&opts,&r->catalogue,err))goto done;
 if(p->full_reader){
  opts.callback_count=sizeof cb/sizeof *cb;opts.input_adapter=READER_CHAPTER_INPUT;
  if(dex_aot_compile_ex(apk->dex,apk->dex_size,v[variant].source,"getMangaUpdate",
      "(" SMANGA "Ljava/util/List;ZZLkotlin/coroutines/Continuation;)Ljava/lang/Object;",&opts,&r->chapter,err))goto done;
  opts.input_adapter=READER_PAGE_INPUT;
  if(dex_aot_compile_ex(apk->dex,apk->dex_size,v[variant].source,"getPageList",
      "(" CHAPTER "Lkotlin/coroutines/Continuation;)Ljava/lang/Object;",&opts,&r->page,err))goto done;
  opts.suspend=NULL;opts.callback_count=1;opts.input_adapter=READER_IMAGE_INPUT;
  if(dex_aot_compile_ex(apk->dex,apk->dex_size,v[variant].source,"imageRequest",
      "(" CHAPTER_PAGE ")" HTTP_REQUEST,&opts,&r->image,err))goto done;
  r->one_based_pages=true;
 }
 out=r;r=NULL;err[0]=0;
done:kei_reader_close(r);free(v);return out;
}
bool kei_reader_ready(const KeiReader *r){return r&&r->chapter&&r->page&&r->image;}
static int text_ok(json_t *v,size_t cap,int empty){
 const char *s=json_string_value(v);
 if(!s||(!empty&&!*s)||json_string_length(v)>cap||strlen(s)!=json_string_length(v))return 0;
 return 1;
}
static json_t *list_impl(KeiReader *r,bool pages,json_t *input,atomic_bool *cancel,const char *fixture,char err[256]){
 if(!r||!json_is_object(input)){snprintf(err,256,"Open a converted source first");return NULL;}
 json_t *result=run(r,pages?r->page:r->chapter,input,cancel,fixture,err);
 if(!result)return NULL;
 json_t *value=json_object_get(result,"value"),*a=json_object_get(value,pages?"items":"chapters"),*out=NULL;
 if(!json_is_true(json_object_get(result,"done"))||!json_is_array(a)||json_array_size(a)>(pages?1000:10000))goto invalid;
 size_t i;json_t *x;
 json_array_foreach(a,i,x){
  if(!json_is_object(x))goto invalid;
  if(pages){
   if(!text_ok(json_object_get(x,"url"),4096,1)||!text_ok(json_object_get(x,"imageUrl"),4096,0)||
      !(net_valid_url(str(x,"imageUrl"))||(r->text_pages&&kei_text_url_valid(str(x,"imageUrl"))))||!json_is_integer(json_object_get(x,"index"))||
      json_integer_value(json_object_get(x,"index"))!=(json_int_t)i+(r->one_based_pages?1:0))goto invalid;
   char name[48];snprintf(name,sizeof name,"Page %zu",i+1);
   if(json_object_set_new(x,"name",json_string(name)))goto invalid;
  }else if(!text_ok(json_object_get(x,"url"),4096,0)||!text_ok(json_object_get(x,"name"),1024,0)||
           !json_is_number(json_object_get(x,"chapterNumber"))||!json_is_integer(json_object_get(x,"dateUpload")))goto invalid;
 }
 out=json_pack("{s:O}","items",a);json_decref(result);
 if(!out)snprintf(err,256,"Reader list allocation");else err[0]=0;
 return out;
invalid:json_decref(result);snprintf(err,256,"Unsupported or invalid converted reader list");return NULL;
}
json_t *kei_reader_list(KeiReader *r,bool pages,json_t *input,atomic_bool *cancel,char err[256]){
 return list_impl(r,pages,input,cancel,NULL,err);
}
#ifndef __3DS__
json_t *kei_reader_list_fixture(KeiReader *r,bool pages,json_t *input,const char *fixture,char err[256]){
 return list_impl(r,pages,input,NULL,fixture,err);
}
#endif
int kei_reader_image(KeiReader *r,json_t *page,atomic_bool *cancel,unsigned char **bytes,size_t *len,char err[256]){
 *bytes=NULL;*len=0;if(!r){snprintf(err,256,"Open a converted source first");return -1;}
 /* The extension library uses a synthetic local URL for alt-text pages.
  * Never send it to curl; all ordinary image URLs retain HTTPS validation. */
 const char *image_url=str(page,"imageUrl");
 if(r->text_pages&&kei_text_url_valid(image_url)){
  if(cancel&&atomic_load(cancel)){snprintf(err,256,"Cancelled");return -1;}
  return kei_text_page_png(image_url,bytes,len,err);
 }
 json_t *q=run(r,r->image,page,cancel,NULL,err);if(!q)return -1;
 const char *url=str(q,"url"),*method=str(q,"method");json_t *h=json_object_get(q,"headers");
 Header headers[32];size_t n=0;int rc=-1;
 if(!url||!method||strcmp(method,"GET")||!net_valid_url(url)||!json_is_object(h)||json_object_size(h)>32)goto invalid;
 const char *k;json_t *v;
 json_object_foreach(h,k,v){
  const char *s=json_string_value(v);
  if(!s||!net_header_valid(k,s))goto invalid;
  headers[n++]=(Header){(char*)k,(char*)s};
 }
 NetBudget budget={cancel,net_now()+75000,0,0,&r->connection};Response res={0};char detail[160];
 if(net_image_request(&budget,&r->image_pool,url,headers,n,&res,detail)){snprintf(err,256,"%s",detail);goto done;}
 if(res.status!=200||!res.len){snprintf(err,256,"Image HTTP %ld",res.status);net_free(&res);goto done;}
 *bytes=res.data;*len=res.len;res.data=NULL;net_free(&res);rc=0;goto done;
invalid:snprintf(err,256,"Unsupported or invalid converted image request");
done:json_decref(q);return rc;
}
