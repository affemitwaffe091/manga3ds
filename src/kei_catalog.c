#include "kei_catalog.h"
#include "kei_host.h"
#include "runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int kei_catalog_compile(const apk_extension *apk,char **expression,char err[256]){
 *expression=NULL;
 DexSuspendPoint point={0};
 DexAotOptions opts={.bindings=kei_host_bindings,.binding_count=KEI_HOST_BINDING_COUNT,
                     .suspend=&point,.stateless_receiver=1};
 char *js=NULL;
 if(dex_aot_compile_ex(apk->dex,apk->dex_size,apk->entry_class,"getPopularManga",
          "(ILkotlin/coroutines/Continuation;)Ljava/lang/Object;",&opts,&js,err))return -1;
 size_t cap=strlen(js)+64;
 char *expr=malloc(cap);
 if(!expr){free(js);snprintf(err,256,"Catalogue allocation");return -1;}
 int n=snprintf(expr,cap,"JSON.stringify((%s)(1))",js);free(js);
 if(n<0||(size_t)n>=cap){free(expr);snprintf(err,256,"Catalogue expression limit");return -1;}
 *expression=expr;return 0;
}
static int valid_text(json_t *v,size_t max){
 const char *s=json_string_value(v);
 return s&&*s&&json_string_length(v)<=max&&strlen(s)==json_string_length(v);
}
json_t *kei_catalog_validate(json_t *r,char err[256]){
 json_t *out=NULL;
 json_t *page=json_object_get(r,"value"),*mangas=json_object_get(page,"mangas");
 if(!json_is_true(json_object_get(r,"done"))||!json_is_array(mangas)||
    json_array_size(mangas)>64||!json_is_boolean(json_object_get(page,"hasNextPage")))goto invalid;
 size_t i;json_t *m;
 json_array_foreach(mangas,i,m)if(!valid_text(json_object_get(m,"title"),512)||
    !valid_text(json_object_get(m,"url"),2048))goto invalid;
 out=json_incref(page);err[0]=0;return out;
invalid:
 snprintf(err,256,"Unsupported or invalid converted catalogue");return NULL;
}

json_t *kei_catalog_eval(const char *expression,atomic_bool *cancel,char err[256]){
 if(!expression){snprintf(err,256,"No catalogue expression");return NULL;}
 char *result=NULL;json_t *out=NULL;
 if(runtime_eval_pure(expression,strlen(expression),cancel,&result,err))return NULL;
 json_error_t je;json_t *r=json_loads(result,JSON_REJECT_DUPLICATES,&je);free(result);
 out=kei_catalog_validate(r,err);json_decref(r);return out;
}
