#include "kei_prepare.h"
#include "kei_apk.h"
#include "kei_bindings.h"
#include "runtime.h"
#include <mbedtls/sha256.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#define ABI_VERSION 2
static const char *str(json_t *e,const char *k){return json_string_value(json_object_get(e,k));}
static int cancelled(atomic_bool *c){return c&&atomic_load(c);}
json_t *kei_prepare_bytes(json_t *meta,const void *bytes,size_t len,atomic_bool *cancel,char err[256]){
 apk_extension apk={0};char *fn[4]={0},*js=NULL,*result=NULL;json_t *values=NULL,*out=NULL;
 const char *keys[]={"getName","getLang","getBaseUrl","getSupportsLatest"};
 const char *sigs[]={"()Ljava/lang/String;","()Ljava/lang/String;","()Ljava/lang/String;","()Z"};
 if(!kei_entry_valid(meta)){snprintf(err,256,"Invalid Keiyoushi metadata");return NULL;}
 if(cancelled(cancel)){snprintf(err,256,"Cancelled");return NULL;}
 if(!apk_extension_open(&apk,bytes,len,err,256))return NULL;
 if(strcmp(apk.package,str(meta,"pkg"))||apk.version_code!=(uint32_t)json_integer_value(json_object_get(meta,"code"))){
  snprintf(err,256,"APK package/version does not match index");goto done;
 }
 size_t cap=200;
 for(unsigned i=0;i<4;i++){
  if(cancelled(cancel)){snprintf(err,256,"Cancelled");goto done;}
  char detail[256];if(dex_aot_compile_bound(apk.dex,apk.dex_size,apk.entry_class,keys[i],sigs[i],kei_chapter_properties,KEI_CHAPTER_PROPERTY_COUNT,&fn[i],detail)){
   snprintf(err,256,"%.32s: %.210s",keys[i],detail);goto done;}
  cap+=strlen(fn[i]);
 }
 if(cap>1024*1024||!(js=malloc(cap))){snprintf(err,256,"AOT bundle memory limit");goto done;}
 int n=snprintf(js,cap,"JSON.stringify({name:(%s)(null),lang:(%s)(null),baseUrl:(%s)(null),latest:(%s)(null)})",fn[0],fn[1],fn[2],fn[3]);
 if(n<0||(size_t)n>=cap){snprintf(err,256,"AOT bundle limit");goto done;}
 /* Extraction and per-method buffers are dead before QuickJS allocates its heap. */
 free(apk.dex);apk.dex=NULL;apk.dex_size=0;
 for(unsigned i=0;i<4;i++){free(fn[i]);fn[i]=NULL;}
 if(runtime_eval_pure(js,n,cancel,&result,err))goto done;
 json_error_t je;values=json_loads(result,JSON_REJECT_DUPLICATES,&je);
 const char *name=str(values,"name"),*lang=str(values,"lang"),*base=str(values,"baseUrl");
 json_t *latest=json_object_get(values,"latest");
 if(!name||strcmp(name,str(meta,"name"))||!lang||strcmp(lang,str(meta,"lang"))||!base||!net_valid_url(base)||
    !json_is_integer(latest)||(json_integer_value(latest)!=0&&json_integer_value(latest)!=1)){
  snprintf(err,256,"Converted getters do not match registry metadata");goto done;
 }
 unsigned char hash[32];if(mbedtls_sha256_ret(bytes,len,hash,0)){snprintf(err,256,"APK digest failed");goto done;}
 char hex[65];for(unsigned i=0;i<32;i++)snprintf(hex+2*i,3,"%02x",hash[i]);
 out=json_pack("{s:i,s:s,s:s,s:s,s:O,s:O,s:s,s:b}","abi",ABI_VERSION,"state","metadata-only",
    "entryClass",apk.entry_class,"sha256",hex,"meta",meta,"values",values,"generated",js,"readerSupported",0);
 if(!out)snprintf(err,256,"AOT record allocation");else err[0]=0;
done:json_decref(values);free(js);free(result);for(unsigned i=0;i<4;i++)free(fn[i]);apk_extension_close(&apk);return out;
}
static int save(const char *dir,json_t *meta,json_t *record,char err[256]){
 char path[512],tmp[520];int n=snprintf(path,sizeof path,"%s/%s-%lld.json",dir,str(meta,"pkg"),(long long)json_integer_value(json_object_get(meta,"code")));
 if(n<0||n>=(int)sizeof path){snprintf(err,256,"AOT cache path limit");return -1;}
 mkdir(dir,0777);snprintf(tmp,sizeof tmp,"%s.tmp",path);
 FILE *f=fopen(tmp,"wb");int rc=-1;
 if(f){int ok=json_dumpf(record,f,JSON_COMPACT)==0&&fflush(f)==0;int closed=fclose(f);if(ok&&!closed&&!rename(tmp,path))rc=0;}
 if(rc){unlink(tmp);snprintf(err,256,"Cannot save AOT probe cache");}return rc;
}
json_t *kei_prepare(json_t *meta,const char *dir,atomic_bool *cancel,char err[256]){
 if(!kei_entry_valid(meta)){snprintf(err,256,"Invalid Keiyoushi metadata");return NULL;}
 NetBudget budget={cancel,net_now()+30000,0,0};Response r={0};char msg[160];
 if(net_request(&budget,str(meta,"apk"),"GET",NULL,0,NULL,0,&r,msg)){snprintf(err,256,"%s",msg);return NULL;}
 json_t *out=NULL;
 if(r.status==200)out=kei_prepare_bytes(meta,r.data,r.len,cancel,err);else snprintf(err,256,"APK HTTP %ld",r.status);
 net_free(&r);
 if(out&&(cancelled(cancel)||save(dir,meta,out,err))){if(cancelled(cancel))snprintf(err,256,"Cancelled");json_decref(out);out=NULL;}
 return out;
}
