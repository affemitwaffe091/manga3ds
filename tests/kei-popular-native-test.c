#include "../src/kei_prepare.h"
#include "../src/image.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void *readall(const char *p,size_t *n){
 FILE *f=fopen(p,"rb");if(!f)return NULL;fseek(f,0,SEEK_END);long z=ftell(f);rewind(f);
 if(z<1||z>8*1024*1024){fclose(f);return NULL;}
 void *b=malloc(z);if(!b||fread(b,1,z,f)!=(size_t)z){free(b);fclose(f);return NULL;}
 fclose(f);*n=(size_t)z;return b;
}
int main(int argc,char **argv){
 if(argc!=4&&argc!=5)return 2;
 size_t n;void *b=readall(argv[1],&n);char err[256]={0};
 json_t *idx=b?kei_index_parse_all(b,n,err):NULL;free(b);
 if(!idx){fprintf(stderr,"Registry: %s\n",err);return 2;}
 json_t *meta=NULL,*row;size_t i;json_array_foreach(idx,i,row){
  const char *pkg=json_string_value(json_object_get(row,"pkg"));
  if(pkg&&!strcmp(pkg,argv[2]))meta=row;
 }
 if(argc==5){
  if(!meta){json_decref(idx);return 2;}
  char *end=NULL;unsigned long variant=strtoul(argv[4],&end,10);
  if(!end||*end||variant>=32){json_decref(idx);return 2;}
  b=readall(argv[3],&n);
  if(!b){json_decref(idx);return 2;}
  if(net_init(NULL)){free(b);json_decref(idx);return 2;}
  KeiReader *reader=NULL;
  json_t *cat=kei_prepare_factory_catalogue_bytes(meta,b,n,variant,true,&reader,NULL,err);
  size_t count=json_array_size(json_object_get(cat,"mangas"));
  int rc=count?0:1;
  if(count)printf("LIVE %s variant=%lu titles=%zu next=%d\n",argv[2],variant,count,json_is_true(json_object_get(cat,"hasNextPage")));
  else fprintf(stderr,"FAIL LIVE %s: %s\n",argv[2],err);
  if(count&&kei_reader_ready(reader)){
   json_t *ch=kei_reader_list(reader,false,json_array_get(json_object_get(cat,"mangas"),0),NULL,err);
   size_t nc=json_array_size(json_object_get(ch,"items"));
   json_t *pages=nc?kei_reader_list(reader,true,json_array_get(json_object_get(ch,"items"),0),NULL,err):NULL;
   size_t np=json_array_size(json_object_get(pages,"items"));
   unsigned char *bytes=NULL;size_t len=0;MangaImage img={0};char detail[128]={0};
   if(!np||kei_reader_image(reader,json_array_get(json_object_get(pages,"items"),0),NULL,&bytes,&len,err)||
      manga_image_decode(bytes,len,manga_image_limit(true),&img,detail)){
    fprintf(stderr,"FAIL READER %s: %s %s\n",argv[2],err,detail);rc=1;
   }else printf("READER PASS %s chapters=%zu pages=%zu decoded=%ux%u bytes=%zu\n",argv[2],nc,np,img.w,img.h,len);
   free(bytes);manga_image_free(&img);json_decref(pages);json_decref(ch);
  }else if(strstr(argv[2],".mangapluscreators")){fprintf(stderr,"Reader expected\n");rc=1;}
  kei_reader_close(reader);json_decref(cat);
  /* Out-of-range and old-model requests must fail before any live fetch. */
  cat=kei_prepare_factory_catalogue_bytes(meta,b,n,32,true,NULL,NULL,err);
  if(cat){json_decref(cat);rc=1;}
  cat=kei_prepare_factory_catalogue_bytes(meta,b,n,variant,false,NULL,NULL,err);
  if(cat){json_decref(cat);rc=1;}
  free(b);json_decref(idx);net_exit();return rc;
 }
 b=readall(argv[3],&n);
 json_t *record=meta&&b?kei_prepare_bytes(meta,b,n,NULL,err):NULL;free(b);
 int rc=1;
 if(!record)fprintf(stderr,"FAIL %s: %s\n",argv[2],err);
 else{
  size_t count=json_array_size(json_object_get(record,"sources"));
  if(!count)count=1;
  json_t *expected=json_object_get(meta,"sources");
  if(json_array_size(expected)!=count){fprintf(stderr,"Source count mismatch\n");goto done;}
  /* The registry comparison must fail closed even for correctly signed
   * APKs when a source identity is altered. */
  json_t *bad=json_deep_copy(meta);
  if(!bad)goto done;
  json_t *first=json_array_get(json_object_get(bad,"sources"),0);
  if(json_object_set_new(first,"name",json_string("mismatched fixture"))){json_decref(bad);goto done;}
  size_t bytes_len;void *bytes=readall(argv[3],&bytes_len);
  json_t *wrong=bytes?kei_prepare_bytes(bad,bytes,bytes_len,NULL,err):NULL;
  free(bytes);json_decref(bad);
  if(wrong){json_decref(wrong);fprintf(stderr,"Accepted altered source identity\n");goto done;}

  printf("PASS %s variants=%zu state=%s\n",argv[2],count,json_string_value(json_object_get(record,"state")));rc=0;
 }
done:json_decref(record);json_decref(idx);return rc;
}
