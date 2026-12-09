#include "kei_prepare.h"
#include "kei_apk.h"
#include "kei_bindings.h"
#include "kei_catalog.h"
#include "runtime.h"
#include <mbedtls/md.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#define ABI_VERSION 4
struct KeiPreparedFactory {apk_extension apk;char hex[65];json_t *meta;size_t count;};
void kei_prepared_factory_close(KeiPreparedFactory *p){
 if(p){apk_extension_close(&p->apk);json_decref(p->meta);free(p);}
}
static const char *str(json_t *e,const char *k){return json_string_value(json_object_get(e,k));}
static int cancelled(atomic_bool *c){return c&&atomic_load(c);}
/* Metadata-only support for simple authenticated multilingual factories.
 * Compare the converted getter results with the registry's source identities
 * as a multiset: the index is not required to have the factory's order. */
static json_t *prepare_factory(const apk_extension *apk,const char *hex,json_t *meta,
    size_t count,atomic_bool *cancel,char err[256]){
 json_t *expected=json_object_get(meta,"sources"),*sources=json_array(),*out=NULL;
 uint32_t matched=0;
 if(!sources||!json_is_array(expected)||json_array_size(expected)!=count||count>DEX_FACTORY_MAX){
  snprintf(err,256,"Factory source metadata mismatch");goto done;
 }
 const char *keys[]={"getName","getLang","getBaseUrl","getSupportsLatest"};
 for(size_t k=0;k<count;k++){
  if(cancelled(cancel)){snprintf(err,256,"Cancelled");goto done;}
  char *fn[4]={0},*js=NULL,*result=NULL;json_t *v=NULL;size_t cap=200;int ok=0;
  for(unsigned j=0;j<4;j++){
   if(dex_aot_factory_getter(apk->dex,apk->dex_size,apk->entry_class,k,keys[j],&fn[j],err))goto variant_done;
   cap+=strlen(fn[j]);
  }
  if(cap>1024*1024||!(js=malloc(cap))){snprintf(err,256,"Factory getter memory limit");goto variant_done;}
  int n=snprintf(js,cap,"JSON.stringify({name:(%s)(),lang:(%s)(),baseUrl:(%s)(),latest:(%s)()})",fn[0],fn[1],fn[2],fn[3]);
  if(n<0||(size_t)n>=cap){snprintf(err,256,"Factory getter expression limit");goto variant_done;}
  if(runtime_eval_pure(js,n,cancel,&result,err))goto variant_done;
  json_error_t je;v=json_loads(result,JSON_REJECT_DUPLICATES,&je);
  const char *name=str(v,"name"),*lang=str(v,"lang"),*base=str(v,"baseUrl");
  json_t *latest=json_object_get(v,"latest");
  if(!name||!lang||!base||!net_valid_url(base)||!json_is_integer(latest)||
     (json_integer_value(latest)!=0&&json_integer_value(latest)!=1)){
   snprintf(err,256,"Invalid converted factory getter");goto variant_done;
  }
  size_t at;json_t *e;int match=0;
  json_array_foreach(expected,at,e){
   const char *en=str(e,"name"),*el=str(e,"lang"),*eb=str(e,"baseUrl");
   if(!(matched&(UINT32_C(1)<<at))&&en&&el&&eb&&!strcmp(name,en)&&!strcmp(lang,el)&&!strcmp(base,eb)){
    matched|=UINT32_C(1)<<at;match=1;break;
   }
  }
  if(!match){snprintf(err,256,"Factory getter does not match registry source");goto variant_done;}
  if(json_array_append(sources,v)){snprintf(err,256,"Factory result allocation");goto variant_done;}
  ok=1;
variant_done:
  json_decref(v);free(js);free(result);for(unsigned j=0;j<4;j++)free(fn[j]);
  if(!ok)goto done;
 }
 out=json_pack("{s:i,s:s,s:s,s:s,s:O,s:O,s:O,s:b,s:b,s:s}",
  "abi",ABI_VERSION,"state","factory-metadata","entryClass",apk->entry_class,"sha256",hex,"meta",meta,
  "values",json_array_get(sources,0),"sources",sources,"readerSupported",0,"catalogueSupported",0,
  "catalogueError","Factory metadata only; reader initialization pending");
 if(out&&json_object_set_new(out,"factoryCatalogueAvailable",json_boolean(kei_factory_catalogue_available(apk,hex)))){
  json_decref(out);out=NULL;
 }
 if(!out)snprintf(err,256,"Factory record allocation");else err[0]=0;
done:json_decref(sources);return out;
}
static json_t *prepare_bytes_retain(json_t *meta,const void *bytes,size_t len,bool newer,KeiReader **reader,
    KeiPreparedFactory **prepared,atomic_bool *cancel,char err[256]){
 if(prepared)*prepared=NULL;
 if(reader)*reader=NULL;KeiReader *session=NULL;char reader_error[256]={0};
 apk_extension apk={0};char *fn[4]={0},*js=NULL,*result=NULL,*cat_expr=NULL;json_t *values=NULL,*out=NULL,*catalogue=NULL;
 char cat_error[256]={0};
 const char *keys[]={"getName","getLang","getBaseUrl","getSupportsLatest"};
 const char *sigs[]={"()Ljava/lang/String;","()Ljava/lang/String;","()Ljava/lang/String;","()Z"};
 if(!kei_entry_valid(meta)){snprintf(err,256,"Invalid Keiyoushi metadata");return NULL;}
 if(cancelled(cancel)){snprintf(err,256,"Cancelled");return NULL;}
 if(!apk_extension_open(&apk,bytes,len,err,256))return NULL;
 if(strcmp(apk.package,str(meta,"pkg"))||apk.version_code!=(uint32_t)json_integer_value(json_object_get(meta,"code"))){
  snprintf(err,256,"APK package/version does not match index");goto done;
 }
 unsigned char hash[32];const mbedtls_md_info_t *md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
 if(!md||mbedtls_md(md,bytes,len,hash)){snprintf(err,256,"APK digest failed");goto done;}
 char hex[65];for(unsigned i=0;i<32;i++)snprintf(hex+2*i,3,"%02x",hash[i]);
 if(json_is_array(json_object_get(meta,"sources"))){
  DexFactoryVariant *variants=calloc(DEX_FACTORY_MAX,sizeof *variants);size_t count=0;char detail[256];
  if(!variants){snprintf(err,256,"Factory allocation");goto done;}
  int is_factory=!dex_aot_factory_variants(apk.dex,apk.dex_size,apk.entry_class,variants,&count,detail);
  free(variants);
  if(is_factory){
   out=prepare_factory(&apk,hex,meta,count,cancel,err);
   if(out&&prepared&&newer&&kei_factory_catalogue_available(&apk,hex)){
    KeiPreparedFactory *p=calloc(1,sizeof *p);
    if(p){p->meta=json_deep_copy(meta);if(p->meta){
     p->apk=apk;apk=(apk_extension){0};memcpy(p->hex,hex,sizeof hex);p->count=count;*prepared=p;
    }else free(p);}
   }
   goto done;
  }
 }
 size_t cap=200;
 for(unsigned i=0;i<4;i++){
  if(cancelled(cancel)){snprintf(err,256,"Cancelled");goto done;}
  DexAotOptions opts={.properties=kei_chapter_properties,.property_count=KEI_CHAPTER_PROPERTY_COUNT,.stateless_receiver=1};
  char detail[256];if(dex_aot_compile_ex(apk.dex,apk.dex_size,apk.entry_class,keys[i],sigs[i],&opts,&fn[i],detail)){
   snprintf(err,256,"%.32s: %.210s",keys[i],detail);goto done;}
  cap+=strlen(fn[i]);
 }
 if(cap>1024*1024||!(js=malloc(cap))){snprintf(err,256,"AOT bundle memory limit");goto done;}
 int n=snprintf(js,cap,"JSON.stringify({name:(%s)(),lang:(%s)(),baseUrl:(%s)(),latest:(%s)()})",fn[0],fn[1],fn[2],fn[3]);
 if(n<0||(size_t)n>=cap){snprintf(err,256,"AOT bundle limit");goto done;}
 /* Compile the optional first-page probe while the authenticated DEX is
  * present. Release the per-method and DEX buffers before allocating JS. */
 for(unsigned i=0;i<4;i++){free(fn[i]);fn[i]=NULL;}
 if(cancelled(cancel)){snprintf(err,256,"Cancelled");goto done;}
 kei_catalog_compile(&apk,&cat_expr,cat_error);
 if(reader&&!cancelled(cancel))session=kei_reader_compile(&apk,hex,newer,reader_error);
 free(apk.dex);apk.dex=NULL;apk.dex_size=0;
 if(runtime_eval_pure(js,n,cancel,&result,err))goto done;
 json_error_t je;values=json_loads(result,JSON_REJECT_DUPLICATES,&je);
 const char *name=str(values,"name"),*lang=str(values,"lang"),*base=str(values,"baseUrl");
 json_t *latest=json_object_get(values,"latest");
 json_t *identities=json_object_get(meta,"sources");
 json_t *identity=json_array_size(identities)==1?json_array_get(identities,0):NULL;
 const char *expected_name=str(identity?identity:meta,"name"),*expected_lang=str(identity?identity:meta,"lang");
 const char *expected_base=identity?str(identity,"baseUrl"):NULL;
 if(!name||!expected_name||strcmp(name,expected_name)||!lang||!expected_lang||strcmp(lang,expected_lang)||
    !base||!net_valid_url(base)||(identity&&(!expected_base||strcmp(base,expected_base)))||
    !json_is_integer(latest)||(json_integer_value(latest)!=0&&json_integer_value(latest)!=1)){
  snprintf(err,256,"Converted getters do not match registry source metadata");goto done;
 }
 free(result);result=NULL;
 if(session)catalogue=kei_reader_catalogue(session,cancel,cat_error);
 if(!catalogue&&session){snprintf(reader_error,sizeof reader_error,"Catalogue: %.230s",cat_error);kei_reader_close(session);session=NULL;}
 if(!catalogue&&cat_expr)catalogue=kei_catalog_eval(cat_expr,cancel,cat_error);
 free(cat_expr);cat_expr=NULL;
 if(cancelled(cancel)){snprintf(err,256,"Cancelled");goto done;}
 if(!catalogue){kei_reader_close(session);session=NULL;}
 out=json_pack("{s:i,s:s,s:s,s:s,s:O,s:O,s:s,s:b}","abi",ABI_VERSION,"state",session?"reader-profile":catalogue?"catalogue-probe":"metadata-only",
    "entryClass",apk.entry_class,"sha256",hex,"meta",meta,"values",values,"generated",js,"readerSupported",session!=NULL);
 if(out&&(json_object_set_new(out,"catalogueSupported",json_boolean(catalogue!=NULL))||
          (catalogue?json_object_set(out,"catalogue",catalogue):
            json_object_set_new(out,"catalogueError",json_string(cat_error[0]?cat_error:"Unsupported catalogue"))))){
  json_decref(out);out=NULL;
 }
 if(out&&reader&&!session&&json_object_set_new(out,"readerError",json_string(reader_error[0]?reader_error:"Reader profile unavailable"))){json_decref(out);out=NULL;}
 if(!out)snprintf(err,256,"AOT record allocation");else err[0]=0;
 if(out&&reader){*reader=session;session=NULL;}
done:kei_reader_close(session);json_decref(catalogue);json_decref(values);free(cat_expr);free(js);free(result);for(unsigned i=0;i<4;i++)free(fn[i]);apk_extension_close(&apk);return out;
}
json_t *kei_prepare_bytes_session(json_t *meta,const void *bytes,size_t len,bool newer,KeiReader **reader,atomic_bool *cancel,char err[256]){
 return prepare_bytes_retain(meta,bytes,len,newer,reader,NULL,cancel,err);
}
static json_t *factory_open(const apk_extension *apk,const char *hex,size_t variant,bool newer,
    KeiReader **reader,atomic_bool *cancel,char err[256]){
 KeiReader *session=kei_factory_reader_compile(apk,hex,variant,newer,cancel,err);
 if(!session)return NULL;
 json_t *out=kei_reader_catalogue(session,cancel,err);
 if(out&&json_object_set_new(out,"readerSupported",json_boolean(kei_reader_ready(session)))){
  json_decref(out);out=NULL;snprintf(err,256,"Catalogue allocation");
 }
 if(out&&reader){*reader=session;session=NULL;}
 kei_reader_close(session);return out;
}
json_t *kei_prepare_factory_open(KeiPreparedFactory *p,json_t *meta,size_t variant,bool newer,
    KeiReader **reader,atomic_bool *cancel,char err[256]){
 if(reader)*reader=NULL;
 if(!p||!json_equal(p->meta,meta))
  return kei_prepare_factory_catalogue(meta,variant,newer,reader,cancel,err);
 if(!newer||variant>=p->count||cancelled(cancel)){snprintf(err,256,"Invalid/cancelled factory selection");return NULL;}
 return factory_open(&p->apk,p->hex,variant,newer,reader,cancel,err);
}
/* Reauthenticate on explicit language selection. Do not execute cached JS
 * or accept a class/selector supplied by the UI or the remote registry. */
json_t *kei_prepare_factory_catalogue_bytes(json_t *meta,const void *bytes,size_t len,size_t variant,
    bool newer,KeiReader **reader,atomic_bool *cancel,char err[256]){
 if(reader)*reader=NULL;
 apk_extension apk={0};json_t *record=NULL,*out=NULL;
 if(!kei_entry_valid(meta)||!newer||cancelled(cancel)){
  snprintf(err,256,"Invalid/cancelled factory catalogue request");return NULL;
 }
 if(!apk_extension_open(&apk,bytes,len,err,256))return NULL;
 if(strcmp(apk.package,str(meta,"pkg"))||apk.version_code!=(uint32_t)json_integer_value(json_object_get(meta,"code"))){
  snprintf(err,256,"APK package/version does not match index");goto done;
 }
 unsigned char hash[32];char hex[65];const mbedtls_md_info_t *md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
 if(!md||mbedtls_md(md,bytes,len,hash)){snprintf(err,256,"APK digest failed");goto done;}
 for(unsigned i=0;i<32;i++)snprintf(hex+2*i,3,"%02x",hash[i]);
 if(!kei_factory_catalogue_available(&apk,hex)){snprintf(err,256,"No verified factory catalogue ABI");goto done;}
 size_t count=json_array_size(json_object_get(meta,"sources"));
 if(!count||variant>=count){snprintf(err,256,"Invalid factory source selection");goto done;}
 record=prepare_factory(&apk,hex,meta,count,cancel,err);
 if(!record)goto done;
 out=factory_open(&apk,hex,variant,newer,reader,cancel,err);
done:json_decref(record);apk_extension_close(&apk);return out;
}
json_t *kei_prepare_factory_catalogue(json_t *meta,size_t variant,bool newer,KeiReader **reader,atomic_bool *cancel,char err[256]){
 if(reader)*reader=NULL;
 if(!kei_entry_valid(meta)||!newer){snprintf(err,256,"Invalid factory catalogue request");return NULL;}
 NetBudget budget={cancel,net_now()+30000,0,0};Response r={0};char detail[160];
 if(net_request(&budget,str(meta,"apk"),"GET",NULL,0,NULL,0,&r,detail)){
  snprintf(err,256,"%s",detail);return NULL;
 }
 json_t *out=NULL;
 if(r.status==200)out=kei_prepare_factory_catalogue_bytes(meta,r.data,r.len,variant,newer,reader,cancel,err);
 else snprintf(err,256,"APK HTTP %ld",r.status);
 net_free(&r);return out;
}
json_t *kei_prepare_bytes(json_t *meta,const void *bytes,size_t len,atomic_bool *cancel,char err[256]){
 return kei_prepare_bytes_session(meta,bytes,len,false,NULL,cancel,err);
}
static int save(const char *dir,json_t *meta,json_t *record,char err[256]){
 char path[512],tmp[520];int n=snprintf(path,sizeof path,"%s/%s-%lld-abi%d.json",dir,str(meta,"pkg"),(long long)json_integer_value(json_object_get(meta,"code")),ABI_VERSION);
 if(n<0||n>=(int)sizeof path){snprintf(err,256,"AOT cache path limit");return -1;}
 mkdir(dir,0777);snprintf(tmp,sizeof tmp,"%s.tmp",path);
 FILE *f=fopen(tmp,"wb");int rc=-1;
 if(f){int ok=json_dumpf(record,f,JSON_COMPACT)==0&&fflush(f)==0;int closed=fclose(f);if(ok&&!closed&&!rename(tmp,path))rc=0;}
 if(rc){unlink(tmp);snprintf(err,256,"Cannot save AOT probe cache");}return rc;
}
json_t *kei_prepare_session_retain(json_t *meta,const char *dir,bool newer,KeiReader **reader,
    KeiPreparedFactory **prepared,atomic_bool *cancel,char err[256]){
 if(prepared)*prepared=NULL;
 if(reader)*reader=NULL;
 if(!kei_entry_valid(meta)){snprintf(err,256,"Invalid Keiyoushi metadata");return NULL;}
 NetBudget budget={cancel,net_now()+30000,0,0};Response r={0};char msg[160];
 if(net_request(&budget,str(meta,"apk"),"GET",NULL,0,NULL,0,&r,msg)){snprintf(err,256,"%s",msg);return NULL;}
 json_t *out=NULL;
 if(r.status==200)out=prepare_bytes_retain(meta,r.data,r.len,newer,reader,prepared,cancel,err);else snprintf(err,256,"APK HTTP %ld",r.status);
 net_free(&r);
 if(out&&cancelled(cancel)){snprintf(err,256,"Cancelled");json_decref(out);out=NULL;if(reader){kei_reader_close(*reader);*reader=NULL;}if(prepared){kei_prepared_factory_close(*prepared);*prepared=NULL;}}
 /* Diagnostic cache is not executable and is never a prerequisite for reading.
  * libctru FAT rename can fail if a previous record already exists. */
 if(out&&save(dir,meta,out,err)){json_object_set_new(out,"cacheWarning",json_string(err));err[0]=0;}
 return out;
}

json_t *kei_prepare_session(json_t *meta,const char *dir,bool newer,KeiReader **reader,atomic_bool *cancel,char err[256]){
 return kei_prepare_session_retain(meta,dir,newer,reader,NULL,cancel,err);
}
json_t *kei_prepare(json_t *meta,const char *dir,atomic_bool *cancel,char err[256]){
 return kei_prepare_session(meta,dir,false,NULL,cancel,err);
}
