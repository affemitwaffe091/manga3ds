#include "../src/web_sources.h"
#include "../src/runtime.h"
#include "../src/image.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static json_t *catalog(Runtime *r,const char *mode,const char *query,char err[256]){
 char *out=NULL;if(runtime_catalog(r,mode,1,query,&out,err))return NULL;
 json_t *j=json_loads(out,0,NULL);free(out);return j;
}
static json_t *list(Runtime *r,int pages,unsigned i,char err[256]){
 char *out=NULL;if(runtime_list(r,pages,i,&out,err))return NULL;
 json_t *j=json_loads(out,0,NULL);free(out);return j;
}
static int find(json_t *j,const char *url){
 json_t *v;size_t i;json_array_foreach(json_object_get(j,"items"),i,v){
  const char *u=json_string_value(json_object_get(v,"url"));if(u&&!strcmp(u,url))return (int)i;
 }return -1;
}
int main(int argc,char **argv){
 if(argc!=2||net_init(NULL))return 2;
 char err[256]={0},*code=NULL,*meta=NULL;size_t n=0;int rc=1;Runtime *r=NULL;json_t *j=NULL;
 json_t *sources=web_sources_list("build/no-web-sources","web-sources",err),*m=NULL,*v;size_t i;
 json_array_foreach(sources,i,v)if(!strcmp(json_string_value(json_object_get(v,"id")),argv[1]))m=v;
 if(!m||web_source_load(m,"build/no-web-sources","web-sources",&code,&n,err))goto done;
 meta=json_dumps(m,JSON_COMPACT);r=runtime_open(true,code,n,meta,err);if(!r)goto done;
 const char *modes[]={"popular","latest","search"};
 const char *query=!strcmp(argv[1],"comix")?"The":!strcmp(argv[1],"atsu")?"Test Platoon":"test";
 for(i=0;i<3;i++){
  j=catalog(r,modes[i],i==2?query:"",err);
  if(!j||!json_array_size(json_object_get(j,"items")))goto done;
  printf("%s %s: %zu\n",argv[1],modes[i],json_array_size(json_object_get(j,"items")));
  if(i<2){json_decref(j);j=NULL;}
 }
 if(!strcmp(argv[1],"comix")){json_decref(j);j=NULL;j=list(r,0,0,err);if(j||!strstr(err,"catalogue preview"))goto done;puts("Comix catalogue limit enforced");rc=0;goto done;}
 int ix=find(j,!strcmp(argv[1],"atsu")?"myvaR":"27091");json_decref(j);j=NULL;
 if(ix<0){snprintf(err,256,"Test title missing");goto done;}
 j=list(r,0,ix,err);if(!j||!json_array_size(json_object_get(j,"items")))goto done;
 printf("%s chapters: %zu\n",argv[1],json_array_size(json_object_get(j,"items")));json_decref(j);j=NULL;
 j=list(r,1,0,err);
 if(!strcmp(argv[1],"mangadot")&&!j&&strstr(err,"Signed reader delivery unsupported")){puts("MangaDot signed delivery rejected");rc=0;goto done;}
 if(!j||!json_array_size(json_object_get(j,"items")))goto done;
 printf("%s page URLs: %zu\n",argv[1],json_array_size(json_object_get(j,"items")));
 if(!strcmp(argv[1],"atsu")){
  unsigned char *bytes=NULL;size_t len=0;MangaImage im={0};char detail[128]={0};
  if(runtime_image(r,0,&bytes,&len,err)){free(bytes);goto done;}
  if(manga_image_decode(bytes,len,manga_image_limit(true),&im,detail)){free(bytes);snprintf(err,256,"%s",detail);goto done;}
  printf("Atsumaru first public image decoded: %ux%u (%zu bytes)\n",im.w,im.h,len);
  manga_image_free(&im);free(bytes);
 }
 rc=0;
done:if(rc)fprintf(stderr,"%s FAIL: %s\n",argv[1],err);
 json_decref(j);json_decref(sources);free(code);free(meta);runtime_close(r);net_exit();return rc;
}
