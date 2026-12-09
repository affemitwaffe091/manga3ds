#include "../src/kei_index.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv){
 if(argc!=2)return 2;
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;
 fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);
 if(n<1||n>2*1024*1024)return 2;
 unsigned char *b=malloc(n);if(!b||fread(b,1,n,f)!=(size_t)n)return 2;fclose(f);
 char err[256];json_t *a=kei_index_parse(b,n,err);
 if(!a){fprintf(stderr,"%s\n",err);return 1;}
 size_t i;json_t *e;int found=0;
 json_array_foreach(a,i,e){
  if(!kei_entry_valid(e)||!kei_entry_visible(e,false))return 1;
  if(!strcmp(json_string_value(json_object_get(e,"name")),"Pepper&Carrot"))found=1;
 }
 printf("Keiyoushi safe APK entries: %zu; Pepper&Carrot: %s\n",json_array_size(a),found?"found":"missing");
 json_t *all=kei_index_parse_all(b,n,err);
 if(!all)return 1;
 size_t counts[4]={0};
 json_array_foreach(all,i,e){
  unsigned w=json_integer_value(json_object_get(e,"warning"));
  if(w<1||w>3||!kei_entry_visible(e,true)||kei_entry_visible(e,false)!=(w==KEI_SAFE))return 1;
  counts[w]++;
 }
 if(counts[KEI_SAFE]!=json_array_size(a)||!counts[KEI_MIXED]||!counts[KEI_NSFW])return 1;
 printf("All valid entries: %zu (safe %zu, mixed %zu, NSFW %zu)\n",json_array_size(all),counts[1],counts[2],counts[3]);
 json_t *fixture=json_deep_copy(json_array_get(a,0));
 if(!fixture)return 1;
 for(int w=0;w<=4;w++){
  json_object_set_new(fixture,"warning",json_integer(w));
  if(kei_entry_valid(fixture)!=(w>=1&&w<=3)||kei_entry_visible(fixture,false)!=(w==1)||kei_entry_visible(fixture,true)!=(w>=1&&w<=3))return 1;
 }
 json_object_del(fixture,"warning");
 if(kei_entry_visible(fixture,true))return 1;
 json_object_set_new(fixture,"warning",json_integer(KEI_SAFE));
 json_object_set_new(fixture,"apk",json_string("https://example.invalid/test.apk"));
 if(kei_entry_visible(fixture,true))return 1;
 json_decref(fixture);json_decref(all);json_decref(a);
 if(kei_index_parse(b,n/2,err)||kei_index_parse_all(b,n/2,err)){fprintf(stderr,"accepted truncated gzip\n");return 1;}
 free(b);return !found;
}
