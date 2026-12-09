#include "../src/kei_prepare.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void *readall(const char *path,size_t *n){
 FILE *f=fopen(path,"rb");if(!f)return NULL;
 fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);
 if(size<1||size>8*1024*1024){fclose(f);return NULL;}
 void *b=malloc(size);
 if(!b||fread(b,1,size,f)!=(size_t)size){free(b);fclose(f);return NULL;}
 fclose(f);*n=(size_t)size;return b;
}
static const char *str(json_t *j,const char *k){const char *v=json_string_value(json_object_get(j,k));return v?v:"";}
int main(int argc,char **argv){
 if(argc!=3&&argc!=4)return 2;
 size_t n;void *b=readall(argv[1],&n);if(!b)return 2;
 char err[256];json_t *index=kei_index_parse(b,n,err);free(b);if(!index){fprintf(stderr,"%s\n",err);return 1;}
 size_t i;json_t *e,*meta=NULL,*pepper=NULL;
 json_array_foreach(index,i,e){
  if(!strcmp(str(e,"pkg"),"eu.kanade.tachiyomi.extension.en.darklegacycomics")){
   meta=e;fprintf(stderr,"Dark Legacy index %zu: %s (%lld)\n",i,str(e,"apk"),(long long)json_integer_value(json_object_get(e,"code")));
  }
  if(!strcmp(str(e,"pkg"),"eu.kanade.tachiyomi.extension.all.peppercarrot"))pepper=e;
 }
 if(!meta){json_decref(index);return 1;}
 b=readall(argv[2],&n);if(!b){json_decref(index);return 2;}
 json_t *record=kei_prepare_bytes(meta,b,n,NULL,err);free(b);
 if(!record){fprintf(stderr,"Preparation: %s\n",err);json_decref(index);return 1;}
 json_t *page=json_object_get(record,"catalogue"),*a=json_object_get(page,"mangas");
 json_t *m0=json_array_get(a,0),*m1=json_array_get(a,1);
 int ok=json_is_true(json_object_get(record,"catalogueSupported"))&&
        json_is_false(json_object_get(record,"readerSupported"))&&json_array_size(a)==2&&
        json_is_false(json_object_get(page,"hasNextPage"))&&
        !strcmp(str(m0,"title"),"Dark Legacy Comics")&&!strcmp(str(m0,"url"),"/archive")&&
        !strcmp(str(m1,"title"),"Dark Legacy Comics Specials")&&!strcmp(str(m1,"url"),"/specials/1.php")&&
        !strcmp(str(m0,"author"),"Arad Kedar (Keydar)")&&json_integer_value(json_object_get(m0,"status"))==1&&
        json_integer_value(json_object_get(m1,"status"))==2;
 if(!ok)fprintf(stderr,"Catalogue failed: %s\n",str(record,"catalogueError"));
 json_decref(record);
 if(argc==4){
  b=readall(argv[3],&n);if(!b||!pepper){free(b);json_decref(index);return 2;}
  record=kei_prepare_bytes(pepper,b,n,NULL,err);free(b);
  if(!record){fprintf(stderr,"Metadata fallback failed: %s\n",err);ok=0;}
  else {
   if(!json_is_false(json_object_get(record,"readerSupported"))||
      strcmp(str(json_object_get(record,"values"),"name"),"Pepper&Carrot"))ok=0;
   fprintf(stderr,"Pepper&Carrot catalogue supported: %s\n",json_is_true(json_object_get(record,"catalogueSupported"))?"yes":"no");
   json_decref(record);
  }
 }
 json_decref(index);
 if(ok)puts("Authenticated APK catalogue via production QuickJS: PASS");return !ok;
}
