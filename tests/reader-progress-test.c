#include "../src/reader_progress.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int main(void){
 char dir[]="/tmp/manga-progress-XXXXXX";assert(mkdtemp(dir));char a[65],b[65],p[512];unsigned page=0;
 assert(!reader_progress_key("apk:example","/title","/chapter",a));
 assert(!reader_progress_key("apk:example","/title","/chapter2",b)&&strcmp(a,b));
 assert(reader_progress_load(dir,a,9,&page));
 assert(!reader_progress_save(dir,a,9,3)&&!reader_progress_load(dir,a,9,&page)&&page==3);
 assert(!reader_progress_save(dir,a,9,4)&&!reader_progress_load(dir,a,9,&page)&&page==4);
 assert(reader_progress_load(dir,a,10,&page));
 snprintf(p,sizeof p,"%s/%s.1",dir,a);FILE *f=fopen(p,"wb");assert(f);fputs("broken",f);fclose(f);
 assert(!reader_progress_load(dir,a,9,&page)&&page==3);
 assert(reader_progress_load(dir,b,9,&page));
 unlink(p);snprintf(p,sizeof p,"%s/%s.0",dir,a);unlink(p);rmdir(dir);
 puts("Stable progress keys, round-trip, changed chapter length and interrupted-write fallback PASS");
}
