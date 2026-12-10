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
 "const previousURL=__nativeURL;let queryWrites=0;"
 "__nativeURL=(...args)=>{if(args[2]==='query')queryWrites++;return previousURL(...args);};"
 "let bulk=new URL('https://api.mangadex.org/manga#anchor');"
 "const params=bulk.searchParams;"
 "params.append('contentRating[]','safe');params.append('availableTranslatedLanguage[]','en');"
 "params.append('order[followedCount]','desc');params.append('title','A + &');"
 "eq(params.get('title'),'A + &');eq(queryWrites,0);"
 "eq(bulk.href,'https://api.mangadex.org/manga?contentRating%5b%5d=safe&availableTranslatedLanguage%5b%5d=en&order%5bfollowedCount%5d=desc&title=A+%2b+%26#anchor');"
 "eq(bulk.search,'?contentRating%5b%5d=safe&availableTranslatedLanguage%5b%5d=en&order%5bfollowedCount%5d=desc&title=A+%2b+%26');"
 "eq(queryWrites,1);params.delete('title');params.sort();eq(bulk.search.includes('title'),false);eq(queryWrites,2);"
 "bulk.search='?a=1';params.set('a','stale');eq(bulk.search,'?a=1');"
 "const standalone=new URLSearchParams([['str','Gr\\u00fc\\u00dfe \\u65e5'],['str','!*~()'],['empty','']]);"
 "eq(standalone.toString(),'str=Gr%C3%BC%C3%9Fe+%E6%97%A5&str=%21*%7E%28%29&empty=');"
 "eq(new URLSearchParams([['bad','a\\uD800b']]).toString(),'bad=a%EF%BF%BDb');"
 "eq(URL.canParse('file:///etc/passwd'),false);"
 "eq(URL.canParse('https://user:pass@example.com/'),false);"
 "globalThis.__tsuyoushi={create(){return {}}};";
 char err[256]="";if(net_init(NULL))return 1;
 Runtime *r=runtime_open(false,js,strlen(js),"{}",err);
 if(!r){fprintf(stderr,"FAIL URL: %s\n",err);net_exit();return 1;}
 runtime_close(r);net_exit();puts("PASS: native URL resolution, batched form encoding, invalid schemes and credentials");return 0;
}
