#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <malloc.h>
#include "quickjs.h"
#include "embedded.h"
#ifdef __3DS__
#include <3ds.h>
u32 __stacksize__ = 512 * 1024;
#endif
static void *jc(void *o,size_t n,size_t s){(void)o;return calloc(n,s);}
static void *jm(void *o,size_t n){(void)o;return malloc(n);}
static void jf(void *o,void *p){(void)o;free(p);}
static void *jr(void *o,void *p,size_t n){(void)o;return realloc(p,n);}
static size_t ju(const void *p){return p?malloc_usable_size((void*)p):0;}
static const JSMallocFunctions allocs={jc,jm,jf,jr,ju};
static unsigned budget=0;
static int interrupt(JSContext *r,void *o){(void)r;(void)o;return ++budget>100000;}
static void show(JSContext *c,JSValue v){
 const char *s=JS_ToCString(c,v);
 if(s){printf("%s\n",s);JS_FreeCString(c,s);}
 JSValue stack=JS_GetPropertyStr(c,v,"stack");
 if(!JS_IsUndefined(stack)&&!JS_IsException(stack)){s=JS_ToCString(c,stack);if(s){printf("%s\n",s);JS_FreeCString(c,s);}}
 JS_FreeValue(c,stack);
}
static int exception(JSContext *c){JSValue e=JS_GetException(c);show(c,e);JS_FreeValue(c,e);return 1;}
static int eval(JSContext *c,const char *s,size_t n,const char *name){
 JSValue v=JS_Eval(c,s,n,name,JS_EVAL_TYPE_GLOBAL);
 if(JS_IsException(v))return exception(c);
 JS_FreeValue(c,v);return 0;
}
static int run(bool newer){
 JSRuntime *r=JS_NewRuntime2(&allocs,NULL);
 if(!r)return 1;
 JS_SetMemoryLimit(r,(newer?24:12)*1024*1024);
 JS_SetMaxStackSize(r,128*1024);
 JS_SetInterruptHandler(r,interrupt,NULL);
 JSContext *c=JS_NewContext(r);
 if(!c){JS_FreeRuntime(r);return 1;}
 int rc=1;
 if(eval(c,polyfills,polyfills_len,"polyfills.js")||eval(c,dependencies,dependencies_len,"deps.js")||eval(c,extension,extension_len,"extension.js")||eval(c,metadata,metadata_len,"meta.js"))goto done;
 JSValue p=JS_Eval(c,flow,flow_len,"flow.js",JS_EVAL_TYPE_GLOBAL);
 if(JS_IsException(p)){exception(c);goto done;}
 unsigned jobs=0;
 while(JS_PromiseState(c,p)==JS_PROMISE_PENDING && jobs++<10000){
  JSContext *jobctx=NULL;
  int n=JS_ExecutePendingJob(r,&jobctx);
  if(n<0){exception(jobctx?jobctx:c);break;}
  if(n==0)break;
 }
 if(JS_PromiseState(c,p)==JS_PROMISE_FULFILLED){JSValue result=JS_PromiseResult(c,p);show(c,result);JS_FreeValue(c,result);rc=0;}
 else if(JS_PromiseState(c,p)==JS_PROMISE_REJECTED){JSValue e=JS_PromiseResult(c,p);show(c,e);JS_FreeValue(c,e);}
 else puts("FAIL: unfinished promise");
 JS_FreeValue(c,p);
done:;
 JSMemoryUsage usage;JS_ComputeMemoryUsage(r,&usage);
 printf("JS live allocation: %lld bytes\n",(long long)usage.malloc_size);
 JS_FreeContext(c);JS_FreeRuntime(r);return rc;
}
int main(void){
 bool newer=false;
#ifdef __3DS__
 gfxInitDefault();consoleInit(GFX_TOP,NULL);APT_CheckNew3DS(&newer);
#endif
 printf("Manga3DS v0.0.1 runtime probe\n%s memory profile\n",newer?"New 3DS":"Old 3DS");
 int rc=run(newer);printf("Result: %s\n",rc?"FAIL":"PASS");
#ifdef __3DS__
 puts("START to exit");
 while(aptMainLoop()){hidScanInput();if(hidKeysDown()&KEY_START)break;gfxFlushBuffers();gfxSwapBuffers();gspWaitForVBlank();}
 gfxExit();
#endif
 return rc;
}
