#include "quickjs.h"
#include "embedded.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
static void show(JSContext *c,JSValue v){
 const char *s=JS_ToCString(c,v);if(s){puts(s);JS_FreeCString(c,s);}
 JSValue stack=JS_GetPropertyStr(c,v,"stack");if(!JS_IsUndefined(stack)&&!JS_IsException(stack)){s=JS_ToCString(c,stack);if(s){puts(s);JS_FreeCString(c,s);}}JS_FreeValue(c,stack);
}
static int ev(JSContext *c,const char *src,size_t len,const char *name){
 printf("TEST %s: ",name);fflush(stdout);JSValue v=JS_Eval(c,src,len,name,JS_EVAL_TYPE_GLOBAL);
 if(JS_IsException(v)){JSValue e=JS_GetException(c);show(c,e);JS_FreeValue(c,e);return 1;}
 show(c,v);JS_FreeValue(c,v);return 0;
}
#define E(src) rc|=ev(c,src,strlen(src),src)
int main(void){
 int rc=0;JSRuntime *r=JS_NewRuntime();JS_SetMemoryLimit(r,24*1024*1024);JS_SetMaxStackSize(r,192*1024);JSContext *c=JS_NewContext(r);
 rc|=ev(c,polyfills,polyfills_len,"polyfills");rc|=ev(c,dependencies,dependencies_len,"deps");
 E("'darklegacycomics.com'.normalize('NFC')");
 E("Object.fromEntries(new Headers({'Test':'hello'})).test");
 E("new URL('https://www.darklegacycomics.com/specials/3').href");
 E("new URL('../comics/1.jpg','https://www.darklegacycomics.com/specials/3').href");
 E("mangaLoad('<div class=archive><img src=hello></div>')('.archive img').attr('src')");
 // The ARM test checks the serializer independently of libcurl, which
 // is covered by url-test when invoked through the production runtime.
 E("globalThis.__nativeURL=()=>{throw Error('unexpected native URL call')}");
 rc|=ev(c,nativeurl,nativeurl_len,"native URL shim");
 static const char query[]=
  "const p=new URLSearchParams();"
  "p.append('contentRating[]','safe');p.append('availableTranslatedLanguage[]','en');"
  "p.append('order[followedCount]','desc');p.append('title','A + & Gr\\u00fc\\u00dfe \\u65e5');"
  "const expected='contentRating%5B%5D=safe&availableTranslatedLanguage%5B%5D=en&order%5BfollowedCount%5D=desc&title=A+%2B+%26+Gr%C3%BC%C3%9Fe+%E6%97%A5';"
  "for(let i=0;i<100;i++)if(p.toString()!==expected)throw Error('incorrect query');"
  "'100 MangaDex query serializations passed';";
 rc|=ev(c,query,sizeof query-1,"ARM form encoding");
 JS_FreeContext(c);JS_FreeRuntime(r);return rc;
}
