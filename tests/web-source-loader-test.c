#include "../src/web_sources.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void){
 char err[256]={0},*code=NULL;size_t n=0;
 json_t *a=web_sources_list("build/web-loader-fixture","web-sources",false,err);
 assert(a&&json_array_size(a)==2);
 json_t *x=json_array_get(a,0),*y=json_array_get(a,1);
 assert(!strcmp(json_string_value(json_object_get(x,"id")),"mangadex"));
 assert(!strcmp(json_string_value(json_object_get(y,"id")),"other"));
 assert(!web_source_load(x,"build/web-loader-fixture","web-sources",&code,&n,err));
 assert(!strcmp(code,"// replacement\n"));free(code);
 assert(!web_source_load(y,"build/web-loader-fixture","web-sources",&code,&n,err));
 assert(!strcmp(code,"// other adapter\n"));free(code);
 json_decref(a);
 a=web_sources_list("build/no-web-sources","web-sources",false,err);
 assert(a&&json_array_size(a)==6);
 assert(!web_source_load(json_array_get(a,0),"build/no-web-sources","web-sources",&code,&n,err));
 assert(n>1000);free(code);
 assert(web_source_load(json_array_get(a,4),"build/no-web-sources","web-sources",&code,&n,err));
 json_decref(a);
 a=web_sources_list("build/no-web-sources","web-sources",true,err);
 assert(a&&json_array_size(a)==8);
 json_t *adult=json_array_get(a,7);
 assert(json_is_true(json_object_get(adult,"adult")));
 assert(!strcmp(json_string_value(json_object_get(adult,"id")),"nhentai"));
 assert(!web_source_load(adult,"build/no-web-sources","web-sources",&code,&n,err));
 free(code);
 json_decref(a);
 puts("Web source adult opt-in filter PASS");
 puts("Web source list replacement, two source selections, local overrides, ROM fallback, unsafe IDs and disabled entries PASS");
 return 0;
}
