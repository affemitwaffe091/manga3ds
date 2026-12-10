#include "../src/web_sources.h"
#include "../src/runtime.h"
#include "../src/image.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv){
 char err[256]={0},*code=NULL,*meta=NULL,*out=NULL;size_t len=0;Runtime *r=NULL;unsigned char *image=NULL;MangaImage decoded={0};int rc=1;
 const bool fixture=argc==2&&!strcmp(argv[1],"--fixture");
 if((argc>1&&!fixture)||net_init(NULL))return 2;
 const char *sd=fixture?"build/web-source-fixture":"build/no-web-sources";
 json_t *sources=web_sources_list(sd,"web-sources",err),*m=json_array_get(sources,0);
 if(!m||web_source_load(m,sd,"web-sources",false,&code,&len,err))goto done;
 meta=json_dumps(m,JSON_COMPACT);r=runtime_open(true,code,len,meta,err);if(!r)goto done;
 if(runtime_catalog(r,"popular",1,"",&out,err))goto done;
 json_t *j=json_loads(out,0,NULL);printf("Catalogue: %zu\n",json_array_size(json_object_get(j,"items")));json_decref(j);free(out);out=NULL;
 if(runtime_catalog(r,"search",1,"Official Test Manga",&out,err))goto done;
 j=json_loads(out,0,NULL);json_t *items=json_object_get(j,"items"),*v;size_t i;int found=-1;
 json_array_foreach(items,i,v){const char *id=json_string_value(json_object_get(v,"url"));if(id&&!strcmp(id,"f9c33607-9180-4ba6-b85c-e4b5faee7192"))found=i;}
 printf("Search: %zu, official test manga index %d\n",json_array_size(items),found);json_decref(j);free(out);out=NULL;
 if(found<0){snprintf(err,256,"Official test title not found");goto done;}
 if(runtime_list(r,false,found,&out,err))goto done;
 j=json_loads(out,0,NULL);items=json_object_get(j,"items");found=-1;
 json_array_foreach(items,i,v){const char *id=json_string_value(json_object_get(v,"url"));if(id&&!strcmp(id,"010784dc-cd80-4aa5-95ee-88c7e4b30d1d"))found=i;}
 printf("Chapters: %zu, official test chapter index %d\n",json_array_size(items),found);json_decref(j);free(out);out=NULL;
 if(found<0){snprintf(err,256,"Official test chapter not found");goto done;}
 if(runtime_list(r,true,found,&out,err))goto done;
 j=json_loads(out,0,NULL);printf("Pages: %zu\n",json_array_size(json_object_get(j,"items")));json_decref(j);free(out);out=NULL;
 if(runtime_image(r,0,&image,&len,err))goto done;
 char detail[128];if(manga_image_decode(image,len,manga_image_limit(true),&decoded,detail)){snprintf(err,256,"%s",detail);goto done;}
 printf("Decoded %ux%u (%zu bytes)\n",decoded.w,decoded.h,len);
 if(fixture){
  free(image);image=NULL;
  if(runtime_image_fallback(r,0,&image,&len,err)!=1||image)goto done;
  if(!runtime_image(r,0,&image,&len,err)||!strstr(err,"image HTTP 403"))goto done;
  if(runtime_image(r,1,&image,&len,err))goto done;
  free(image);image=NULL;
  if(runtime_image_fallback(r,1,&image,&len,err)||!len)goto done;
  free(image);image=NULL;
  if(runtime_image_fallback(r,1,&image,&len,err)!=1||image)goto done;
  puts("Explicit data-saver retry and duplicate prevention PASS");
  puts("MangaDex server path, size fallback and HTTP 403 handling PASS");
 }
 rc=0;
done:if(rc)fprintf(stderr,"FAIL: %s\n",err);manga_image_free(&decoded);free(image);free(code);free(meta);free(out);runtime_close(r);json_decref(sources);net_exit();return rc;
}
