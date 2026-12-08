#include "../src/runtime.h"
#include <stdio.h>
#include <string.h>
int main(void){
 static const char js[]=
 "function eq(a,b){if(a!==b)throw Error(String(a)+' != '+String(b));}"
 "let u=new URL('../p?q=one#x','https://example.com/a/b/');"
 "eq(u.href,'https://example.com/a/p?q=one#x');"
 "eq(u.hostname,'example.com');eq(u.pathname,'/a/p');eq(u.origin,'https://example.com');"
 "u.searchParams.append('x','hello world');eq(u.search,'?q=one&x=hello+world');"
 "u.searchParams.set('q','2');eq(u.searchParams.get('q'),'2');"
 "u.hash='';eq(u.hash,'');u.pathname='/new';eq(u.pathname,'/new');"
 "eq(new URL('//cdn.example.com/a',u).href,'https://cdn.example.com/a');"
 "eq(URL.canParse('file:///etc/passwd'),false);"
 "eq(URL.canParse('https://user:pass@example.com/'),false);"
 "globalThis.__tsuyoushi={create(){return {}}};";
 char err[256]="";if(net_init(NULL))return 1;
 Runtime *r=runtime_open(false,js,strlen(js),"{}",err);
 if(!r){fprintf(stderr,"FAIL URL: %s\n",err);net_exit();return 1;}
 runtime_close(r);net_exit();puts("PASS: native URL resolution, query mutation, invalid schemes and credentials");return 0;
}
