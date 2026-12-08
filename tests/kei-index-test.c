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
  if(!kei_entry_valid(e))return 1;
  if(!strcmp(json_string_value(json_object_get(e,"name")),"Pepper&Carrot"))found=1;
 }
 printf("Keiyoushi safe APK entries: %zu; Pepper&Carrot: %s\n",json_array_size(a),found?"found":"missing");
 json_decref(a);
 if(kei_index_parse(b,n/2,err)){fprintf(stderr,"accepted truncated gzip\n");return 1;}
 free(b);return !found;
}
