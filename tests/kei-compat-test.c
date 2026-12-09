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
int main(int argc,char **argv){
 if(argc!=4)return 2;
 size_t n;void *b=readall(argv[1],&n);if(!b)return 2;
 char err[256]={0};json_t *index=kei_index_parse(b,n,err);free(b);if(!index)return 2;
 size_t i;json_t *e,*meta=NULL;
 json_array_foreach(index,i,e)if(!strcmp(str(e,"pkg"),argv[2]))meta=e;
 KeiReader *r=NULL;json_t *record=NULL,*chapters=NULL,*pages=NULL;int rc=1,net=0;
 if(!meta){snprintf(err,sizeof err,"No safe registry entry");goto done;}
 b=readall(argv[3],&n);if(!b){snprintf(err,sizeof err,"APK unavailable");goto done;}
 if(net_init(NULL)){free(b);goto done;}net=1;
 record=kei_prepare_bytes_session(meta,b,n,true,&r,NULL,err);free(b);
 if(!record)goto done;
 if(!r||!json_is_true(json_object_get(record,"readerSupported"))){
  snprintf(err,sizeof err,"%.110s / %.120s",str(record,"catalogueError"),str(record,"readerError"));goto done;
 }
 json_t *titles=json_object_get(json_object_get(record,"catalogue"),"mangas");
 size_t nt=json_array_size(titles);if(!nt)goto done;
 chapters=kei_reader_list(r,false,json_array_get(titles,0),NULL,err);
 size_t nc=json_array_size(json_object_get(chapters,"items"));if(!nc)goto done;
 pages=kei_reader_list(r,true,json_array_get(json_object_get(chapters,"items"),0),NULL,err);
 size_t np=json_array_size(json_object_get(pages,"items"));if(!np)goto done;
 unsigned w=0,h=0;size_t total_bytes=0,checked=0;
 for(size_t i=0;i<np&&i<12;i++){
  unsigned char *bytes=NULL;size_t len=0;MangaImage img={0};char detail[128];
  if(kei_reader_image(r,json_array_get(json_object_get(pages,"items"),i),NULL,&bytes,&len,err))goto done;
  if(manga_image_decode(bytes,len,manga_image_limit(true),&img,detail)){
   free(bytes);snprintf(err,sizeof err,"%s",detail);goto done;
  }
  if(!i){w=img.w;h=img.h;}total_bytes+=len;checked++;free(bytes);manga_image_free(&img);
 }
 printf("PASS %s titles=%zu chapters=%zu pages=%zu checked=%zu decoded=%ux%u bytes=%zu\n",argv[2],nt,nc,np,checked,w,h,total_bytes);rc=0;
done:
 if(rc)fprintf(stderr,"FAIL %s: %s\n",argv[2],err);
 json_decref(pages);json_decref(chapters);json_decref(record);json_decref(index);kei_reader_close(r);if(net)net_exit();return rc;
}
