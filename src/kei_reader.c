#include "kei_reader.h"
#include "kei_profile_dark.h"
#include "runtime.h"
#include <mbedtls/md.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct KeiReader{char *chapter,*page,*image;bool newer;};
static const char *str(json_t *j,const char *key){return json_string_value(json_object_get(j,key));}
static int hash_matches(const void *p,size_t n,const char *expected){
 const mbedtls_md_info_t *md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
 unsigned char hash[32];char hex[65];
 if(!md||mbedtls_md(md,p,n,hash))return 0;
 for(unsigned i=0;i<32;i++)snprintf(hex+2*i,3,"%02x",hash[i]);
 return !strcmp(hex,expected);
}
void kei_reader_close(KeiReader *r){if(r){free(r->chapter);free(r->page);free(r->image);free(r);}}
KeiReader *kei_reader_compile(const apk_extension *apk,const char *archive_hash,bool newer,char err[256]){
 if(!newer){snprintf(err,256,"Converted reading requires a New 3DS for now");return NULL;}
 if(!apk||!archive_hash||strcmp(archive_hash,DARK_APK_SHA)||strcmp(apk->package,DARK_PKG)||
    apk->version_code!=106001||strcmp(apk->entry_class,DARK_ENTRY)||
    !hash_matches(apk->dex,apk->dex_size,DARK_DEX_SHA)){
  snprintf(err,256,"No verified reader ABI profile for this APK version");return NULL;
 }
 KeiReader *r=calloc(1,sizeof(*r));if(!r){snprintf(err,256,"Reader allocation");return NULL;}r->newer=newer;
 DexSuspendPoint point={0};
 DexAotOptions opts={.bindings=dark_bindings,.binding_count=sizeof dark_bindings/sizeof *dark_bindings,
  .suspend=&point,.stateless_receiver=1,.trusted_profile=1,.fuel=5000000,
  .properties=kei_chapter_properties,.property_count=KEI_CHAPTER_PROPERTY_COUNT,
  .callbacks=dark_chapter_callbacks,.callback_count=sizeof dark_chapter_callbacks/sizeof *dark_chapter_callbacks,
  .input_adapter=DARK_CHAPTER_INPUT};
 if(dex_aot_compile_ex(apk->dex,apk->dex_size,apk->entry_class,"getMangaUpdate",
    "(" SMANGA "Ljava/util/List;ZZLkotlin/coroutines/Continuation;)Ljava/lang/Object;",&opts,&r->chapter,err))goto fail;
 opts.callbacks=dark_page_callbacks;opts.callback_count=sizeof dark_page_callbacks/sizeof *dark_page_callbacks;
 opts.input_adapter=DARK_PAGE_INPUT;
 if(dex_aot_compile_ex(apk->dex,apk->dex_size,apk->entry_class,"getPageList",
    "(" CHAPTER "Lkotlin/coroutines/Continuation;)Ljava/lang/Object;",&opts,&r->page,err))goto fail;
 opts.suspend=NULL;opts.input_adapter=DARK_IMAGE_INPUT;
 if(dex_aot_compile_ex(apk->dex,apk->dex_size,apk->entry_class,"imageRequest",
    "(" CHAPTER_PAGE ")" HTTP_REQUEST,&opts,&r->image,err))goto fail;
 err[0]=0;return r;
fail:kei_reader_close(r);return NULL;
}
static json_t *run(KeiReader *r,const char *fn,json_t *input,atomic_bool *cancel,const char *fixture,char err[256]){
 if(!r||!fn||!json_is_object(input)){snprintf(err,256,"Open a converted source first");return NULL;}
 char *raw=json_dumps(input,JSON_COMPACT|JSON_ENSURE_ASCII);
 json_t *quoted=raw?json_string(raw):NULL;free(raw);
 char *arg=quoted?json_dumps(quoted,JSON_ENCODE_ANY|JSON_ENSURE_ASCII):NULL;json_decref(quoted);
 if(!arg){snprintf(err,256,"Reader input allocation");return NULL;}
 size_t cap=strlen(fn)+strlen(arg)+80;char *expr=malloc(cap);
 if(!expr||cap>1024*1024){free(expr);free(arg);snprintf(err,256,"Reader expression limit");return NULL;}
 int n=snprintf(expr,cap,"JSON.stringify((%s)(JSON.parse(%s)))",fn,arg);free(arg);
 if(n<0||(size_t)n>=cap){free(expr);snprintf(err,256,"Reader expression limit");return NULL;}
 char *out=NULL;int rc;
#ifndef __3DS__
 if(fixture)rc=runtime_eval_aot_fixture(expr,n,fixture,&out,err);
 else
#else
 (void)fixture;
#endif
 rc=runtime_eval_aot(expr,n,r->newer,cancel,&out,err);
 free(expr);if(rc){free(out);return NULL;}
 json_error_t je;json_t *res=json_loads(out,JSON_REJECT_DUPLICATES,&je);free(out);
 if(!res)snprintf(err,256,"Invalid converted reader result");
 return res;
}
static int text_ok(json_t *v,size_t cap,int empty){
 const char *s=json_string_value(v);
 if(!s||(!empty&&!*s)||json_string_length(v)>cap||strlen(s)!=json_string_length(v))return 0;
 return 1;
}
static json_t *list_impl(KeiReader *r,bool pages,json_t *input,atomic_bool *cancel,const char *fixture,char err[256]){
 if(!r){snprintf(err,256,"Open a converted source first");return NULL;}
 json_t *result=run(r,pages?r->page:r->chapter,input,cancel,fixture,err);
 if(!result)return NULL;
 json_t *value=json_object_get(result,"value"),*a=json_object_get(value,pages?"items":"chapters"),*out=NULL;
 if(!json_is_true(json_object_get(result,"done"))||!json_is_array(a)||json_array_size(a)>(pages?1000:10000))goto invalid;
 size_t i;json_t *x;
 json_array_foreach(a,i,x){
  if(!json_is_object(x))goto invalid;
  if(pages){
   if(!text_ok(json_object_get(x,"url"),4096,1)||!text_ok(json_object_get(x,"imageUrl"),4096,0)||
      !net_valid_url(str(x,"imageUrl"))||!json_is_integer(json_object_get(x,"index"))||
      json_integer_value(json_object_get(x,"index"))!=(json_int_t)i)goto invalid;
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
 NetBudget budget={cancel,net_now()+75000,0,0};Response res={0};char detail[160];
 if(net_request(&budget,url,"GET",NULL,0,headers,n,&res,detail)){snprintf(err,256,"%s",detail);goto done;}
 if(res.status!=200||!res.len){snprintf(err,256,"Image HTTP %ld",res.status);net_free(&res);goto done;}
 *bytes=res.data;*len=res.len;res.data=NULL;net_free(&res);rc=0;goto done;
invalid:snprintf(err,256,"Unsupported or invalid converted image request");
done:json_decref(q);return rc;
}
