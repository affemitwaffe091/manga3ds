#include "../src/kei_prepare.h"
#include "../src/image.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void *readall(const char *path,size_t *n){
 FILE *f=fopen(path,"rb");if(!f)return NULL;fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);
 if(size<1||size>8*1024*1024){fclose(f);return NULL;}
 void *b=malloc(size);
 if(!b||fread(b,1,size,f)!=(size_t)size){free(b);fclose(f);return NULL;}
 fclose(f);*n=(size_t)size;return b;
}
static const char *str(json_t *j,const char *k){const char *v=json_string_value(json_object_get(j,k));return v?v:"";}
static json_t *items(json_t *j){return json_object_get(j,"items");}
static json_t *at(json_t *j,unsigned i){return json_array_get(items(j),i);}
static int same(json_t *j,const char *k,const char *v){return !strcmp(str(j,k),v);}
int main(int argc,char **argv){
 if(argc!=3&&argc!=4)return 2;
 int live=argc==4,rc=1;
 size_t n;void *b=readall(argv[1],&n);if(!b)return 2;
 char err[256]={0};json_t *index=kei_index_parse(b,n,err);free(b);if(!index)return 2;
 size_t i;json_t *e,*meta=NULL;
 json_array_foreach(index,i,e)if(same(e,"pkg","eu.kanade.tachiyomi.extension.en.darklegacycomics"))meta=e;
 KeiReader *r=NULL;json_t *record=NULL,*a=NULL,*chapters=NULL,*pages=NULL,*special=NULL;
 if(!meta)goto done;
 b=readall(argv[2],&n);if(!b)goto done;
 /* Reject an untrusted caller's profile claim even when the DEX is authentic. */
 apk_extension apk={0};
 if(!apk_extension_open(&apk,b,n,err,sizeof err)){free(b);goto done;}
 KeiReader *bad=kei_reader_compile(&apk,"not-the-pinned-hash",true,err);
 if(bad){kei_reader_close(bad);apk_extension_close(&apk);free(b);goto done;}
 apk_extension_close(&apk);
 record=kei_prepare_bytes_session(meta,b,n,true,&r,NULL,err);free(b);
 if(!record||!r||!json_is_true(json_object_get(record,"readerSupported"))){
  if(record)snprintf(err,sizeof err,"%s",str(record,"readerError"));goto done;
 }
 a=json_object_get(json_object_get(record,"catalogue"),"mangas");
 if(json_array_size(a)!=2)goto done;
 const char *fixture="{\"https://www.darklegacycomics.com/archive\":{\"status\":200,\"url\":\"https://www.darklegacycomics.com/archive\",\"text\":\"<div class='archive_link'><span class='index'>1</span><span class='date'>May 2, 2020</span><span class='name'>First</span><span class='characters'>A B</span></div><div class='archive_link'><span class='index'>3</span><span class='date'>bad</span><span class='name'>Third</span><span class='characters'>C</span></div><div class='archive_link'><span class='index'>1</span><span class='date'>May 2, 2020</span><span class='name'>Duplicate</span></div>\"},\"https://www.darklegacycomics.com/1\":{\"status\":200,\"url\":\"https://www.darklegacycomics.com/1\",\"text\":\"<div class='comic'><img src='/img/test.png'></div>\"}}";
 chapters=kei_reader_list_fixture(r,false,json_array_get(a,0),fixture,err);
 if(!chapters||json_array_size(items(chapters))!=2||
    !same(at(chapters,0),"name","#3: Third")||json_integer_value(json_object_get(at(chapters,0),"dateUpload"))!=0||
    !same(at(chapters,1),"name","#1: First")||!same(at(chapters,1),"scanlator","A, B")||
    json_integer_value(json_object_get(at(chapters,1),"dateUpload"))!=1588377600000LL)goto done;
 pages=kei_reader_list_fixture(r,true,at(chapters,1),fixture,err);
 if(!pages||json_array_size(items(pages))!=1||
    !same(at(pages,0),"imageUrl","https://www.darklegacycomics.com/img/test.png"))goto done;
 special=kei_reader_list_fixture(r,false,json_array_get(a,1),"{}",err);
 if(!special||json_array_size(items(special))!=3||
    !same(at(special,0),"name","Fan Comic")||!same(at(special,2),"name","Looking For Group"))goto done;
 puts("Signed APK: catalogue, original chapter logic, exception fallback, sorting, dedup and page URL fixtures PASS");
 if(live){
  json_decref(chapters);chapters=NULL;json_decref(pages);pages=NULL;
  if(net_init(NULL))goto done;
  chapters=kei_reader_list(r,false,json_array_get(a,0),NULL,err);
  if(!chapters||!json_array_size(items(chapters))){net_exit();goto done;}
  printf("Live original APK chapters: %zu, first: %s\n",json_array_size(items(chapters)),str(at(chapters,0),"name"));
  pages=kei_reader_list(r,true,at(chapters,0),NULL,err);
  if(!pages||!json_array_size(items(pages))){net_exit();goto done;}
  printf("Live original APK page URL: %s\n",str(at(pages,0),"imageUrl"));
  unsigned char *bytes=NULL;size_t len=0;
  if(kei_reader_image(r,at(pages,0),NULL,&bytes,&len,err)){net_exit();goto done;}
  MangaImage img={0};char detail[128];
  if(manga_image_decode(bytes,len,manga_image_limit(true),&img,detail)){
   snprintf(err,sizeof err,"%s",detail);free(bytes);net_exit();goto done;
  }
  printf("Original APK image request: %zu bytes, decoded %ux%u\n",len,img.w,img.h);
  manga_image_free(&img);free(bytes);net_exit();
 }
 rc=0;
done:
 if(rc)fprintf(stderr,"Reader verification failed: %s\n",err);
 json_decref(special);json_decref(pages);json_decref(chapters);json_decref(record);json_decref(index);kei_reader_close(r);return rc;
}
