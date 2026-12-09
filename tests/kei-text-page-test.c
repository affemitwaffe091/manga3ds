#include "../src/kei_text_page.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void){
 const char *u="http://tachiyomi-lib-textinterceptor//Hello%20world%21";
 unsigned char *b=NULL;size_t n=0;char err[256];
 assert(kei_text_url_valid(u));
 assert(!kei_text_url_valid("https://tachiyomi-lib-textinterceptor//Hello"));
 assert(!kei_text_url_valid("http://tachiyomi-lib-textinterceptor.example//Hello"));
 assert(!kei_text_url_valid("http://tachiyomi-lib-textinterceptor//%00"));
 assert(!kei_text_url_valid("http://tachiyomi-lib-textinterceptor//%0"));
 assert(!kei_text_url_valid("http://tachiyomi-lib-textinterceptor//%xy"));
 assert(!kei_text_page_png(u,&b,&n,err)&&n>8&&!memcmp(b,"\x89PNG\r\n\x1a\n",8));
 free(b);puts("Local-only text interceptor, malformed URLs and PNG generation PASS");
}
