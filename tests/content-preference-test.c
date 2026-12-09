#include "../src/content_preference.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
int main(void){
 char d[]="/tmp/manga-content-XXXXXX";assert(mkdtemp(d));
 char p[512];snprintf(p,sizeof p,"%s/preference",d);
 assert(!content_preference_load(p));
 assert(!content_preference_save(p,true)&&content_preference_load(p));
 assert(!content_preference_save(p,true)&&content_preference_load(p));
 assert(!content_preference_save(p,false)&&!content_preference_load(p));
 FILE *f=fopen(p,"wb");assert(f);fputs("bad",f);fclose(f);
 assert(!content_preference_load(p));
 assert(!content_preference_save(p,true)&&content_preference_load(p));
 assert(!content_preference_save(p,false)&&!content_preference_save(p,false));
 rmdir(d);puts("Persistent content preference, reset, invalid record and idempotence PASS");
}
