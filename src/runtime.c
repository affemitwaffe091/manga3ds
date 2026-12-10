#include "runtime.h"
#include "urlhost.h"
#include "quickjs.h"
#ifdef MANGA_WEB_ONLY
#include "web-embedded.h"
#else
#include "embedded.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#ifdef __3DS__
#include <3ds.h>
#else
#include <time.h>
#endif
struct Runtime{JSRuntime *rt;JSContext *ctx;atomic_bool cancel;atomic_bool *external_cancel;NetBudget net;uint64_t deadline;CURL *connection;bool discard_timers;};
typedef union { size_t size; max_align_t align; } AllocHeader;
static void *jm(void *o,size_t n){(void)o;if(n>SIZE_MAX-sizeof(AllocHeader))return NULL;AllocHeader *h=malloc(sizeof(*h)+n);if(!h)return NULL;h->size=n;return h+1;}
static void *jc(void *o,size_t n,size_t s){if(s&&n>SIZE_MAX/s)return NULL;void *p=jm(o,n*s);if(p)memset(p,0,n*s);return p;}
static void jf(void *o,void *p){(void)o;if(p)free((AllocHeader*)p-1);}
static void *jr(void *o,void *p,size_t n){if(!p)return jm(o,n);if(!n){jf(o,p);return NULL;}if(n>SIZE_MAX-sizeof(AllocHeader))return NULL;AllocHeader *h=realloc((AllocHeader*)p-1,sizeof(*h)+n);if(!h)return NULL;h->size=n;return h+1;}
static size_t ju(const void *p){return p?((const AllocHeader*)p-1)->size:0;}
static const JSMallocFunctions allocs={jc,jm,jf,jr,ju};
static void trace(Runtime *r,const char *label,size_t n){
#ifdef __3DS__
 JSMemoryUsage m;JS_ComputeMemoryUsage(r->rt,&m);struct mallinfo h=mallinfo();
 FILE *f=fopen("sdmc:/3ds/manga3ds/runtime-trace.log","a");if(f){fprintf(f,"%s bytes=%zu js=%lld/%lld heap=%lu used=%d free=%d\n",label,n,(long long)m.malloc_size,(long long)m.malloc_limit,(unsigned long)envGetHeapSize(),h.uordblks,h.fordblks);fclose(f);}
#else
 (void)r;(void)label;(void)n;
#endif
}
static int interrupted(JSContext *ctx,void *opaque){(void)ctx;Runtime *r=opaque;return atomic_load(&r->cancel)||(r->external_cancel&&atomic_load(r->external_cancel))||net_now()>=r->deadline;}
static void errval(JSContext *c,JSValue v,char err[256]){
 const char *s=JS_ToCString(c,v);snprintf(err,256,"%s",s?s:"JavaScript error");if(s)JS_FreeCString(c,s);
#ifdef __3DS__
 FILE *f=fopen("sdmc:/3ds/manga3ds/runtime-trace.log","a");if(f){
  fprintf(f,"JS error: %s\n",err);
  JSValue stack=JS_GetPropertyStr(c,v,"stack");if(!JS_IsUndefined(stack)&&!JS_IsException(stack)){s=JS_ToCString(c,stack);if(s){fprintf(f,"%s\n",s);JS_FreeCString(c,s);}}JS_FreeValue(c,stack);fclose(f);
 }
#endif
}
static int exception(JSContext *c,char err[256]){JSValue v=JS_GetException(c);errval(c,v,err);JS_FreeValue(c,v);return -1;}
static int eval(JSContext *c,const char *s,size_t n,const char *name,char err[256]){JSValue v=JS_Eval(c,s,n,name,JS_EVAL_TYPE_GLOBAL);if(JS_IsException(v))return exception(c,err);JS_FreeValue(c,v);return 0;}
static void delay(unsigned ms){
#ifdef __3DS__
svcSleepThread((int64_t)ms*1000000);
#else
struct timespec t={ms/1000,(ms%1000)*1000000L};nanosleep(&t,NULL);
#endif
}
static JSValue native_trace(JSContext *c,JSValueConst th,int argc,JSValueConst *argv){
 (void)th;if(argc){const char *s=JS_ToCString(c,argv[0]);if(s){trace(JS_GetContextOpaque(c),s,0);JS_FreeCString(c,s);}}return JS_UNDEFINED;
}
static JSValue native_now(JSContext *c,JSValueConst th,int argc,JSValueConst *argv){(void)th;(void)argc;(void)argv;return JS_NewFloat64(c,(double)net_now());}
static int byteview(JSContext *c,JSValueConst v,JSValue *ab,uint8_t **bytes,size_t *len){
 size_t off=0,n=0,el=0,cap=0;*ab=JS_GetTypedArrayBuffer(c,v,&off,&n,&el);if(JS_IsException(*ab))return -1;
 uint8_t *p=JS_GetArrayBuffer(c,&cap,*ab);if(!p||off>cap||n>cap-off||el!=1)return -1;*bytes=p+off;*len=n;return 0;
}
static JSValue native_decode(JSContext *c,JSValueConst th,int argc,JSValueConst *argv){
 (void)th;if(argc!=1)return JS_ThrowTypeError(c,"decode argument");JSValue ab;uint8_t *p;size_t n;
 int rc=byteview(c,argv[0],&ab,&p,&n);JSValue result=rc?JS_ThrowTypeError(c,"decode bytes"):JS_NewStringLen(c,(const char*)p,n);JS_FreeValue(c,ab);return result;
}
static JSValue native_encode(JSContext *c,JSValueConst th,int argc,JSValueConst *argv){
 (void)th;if(argc!=1)return JS_ThrowTypeError(c,"encode argument");size_t n;const char *s=JS_ToCStringLen(c,&n,argv[0]);if(!s)return JS_EXCEPTION;
 JSValue v=JS_NewUint8ArrayCopy(c,(const uint8_t*)s,n);JS_FreeCString(c,s);return v;
}
static JSValue native_fetch(JSContext *c,JSValueConst th,int argc,JSValueConst *argv){
 (void)th;Runtime *r=JS_GetContextOpaque(c);if(argc!=4)return JS_ThrowTypeError(c,"fetch arguments");
 const char *url=JS_ToCString(c,argv[0]),*method=JS_ToCString(c,argv[1]);
 JSPropertyEnum *props=NULL;uint32_t count=0;Header h[32]={0};JSValue bodybuf=JS_UNDEFINED;
 uint8_t *body=NULL;size_t len=0;Response response={0};char err[160]="invalid fetch";JSValue result=JS_UNDEFINED;
 if(!url||!method||JS_GetOwnPropertyNames(c,&props,&count,argv[2],JS_GPN_STRING_MASK|JS_GPN_ENUM_ONLY)<0||count>32)goto fail;
 for(uint32_t i=0;i<count;i++){
  const char *k=JS_AtomToCString(c,props[i].atom);JSValue v=JS_GetProperty(c,argv[2],props[i].atom);const char *s=JS_ToCString(c,v);JS_FreeValue(c,v);
  h[i].key=(char*)k;h[i].value=(char*)s;if(!k||!s)goto fail;
 }
 if(!JS_IsUndefined(argv[3])&&byteview(c,argv[3],&bodybuf,&body,&len))goto fail;
 trace(r,"fetch begin",len);
 int request=net_request(&r->net,url,method,body,len,h,count,&response,err);
 if(request==NET_RESPONSE_TOO_LARGE){
  result=JS_NewError(c);
  if(JS_IsException(result))goto done;
  if(JS_SetPropertyStr(c,result,"name",JS_NewString(c,"ResponseLimitError"))<0||
     JS_SetPropertyStr(c,result,"message",JS_NewString(c,err))<0){
   JS_FreeValue(c,result);result=JS_EXCEPTION;
  }else result=JS_Throw(c,result);
  goto done;
 }
 if(request)goto fail;
 trace(r,"fetch HTTP status",(size_t)response.status);trace(r,"fetch response",response.len);
 result=JS_NewObject(c);if(JS_IsException(result))goto done;
 JSValue headers=JS_NewObjectProto(c,JS_NULL),cookies=JS_NewArray(c);unsigned ci=0;
 if(JS_IsException(headers)||JS_IsException(cookies)){JS_FreeValue(c,headers);JS_FreeValue(c,cookies);JS_FreeValue(c,result);result=JS_EXCEPTION;goto done;}
 for(size_t i=0;i<response.count;i++){
  const char *k=response.headers[i].key,*v=response.headers[i].value;
  JS_SetPropertyStr(c,headers,k,JS_NewString(c,v));if(!strcmp(k,"set-cookie"))JS_SetPropertyUint32(c,cookies,ci++,JS_NewString(c,v));
 }
 JS_SetPropertyStr(c,result,"status",JS_NewInt32(c,response.status));JS_SetPropertyStr(c,result,"url",JS_NewString(c,response.url));
 JS_SetPropertyStr(c,result,"headers",headers);JS_SetPropertyStr(c,result,"setCookies",cookies);
 JSValue bytes=JS_NewUint8ArrayCopy(c,response.data,response.len);trace(r,"fetch JS bytes",response.len);if(JS_IsException(bytes)){JS_FreeValue(c,result);result=JS_EXCEPTION;goto done;}
 JS_SetPropertyStr(c,result,"body",bytes);goto done;
fail:result=JS_ThrowInternalError(c,"%s",err);
done:
 if(props){for(uint32_t i=0;i<count;i++)JS_FreeAtom(c,props[i].atom);js_free(c,props);}
 for(unsigned i=0;i<32;i++){if(h[i].key)JS_FreeCString(c,h[i].key);if(h[i].value)JS_FreeCString(c,h[i].value);}
 if(url)JS_FreeCString(c,url);if(method)JS_FreeCString(c,method);JS_FreeValue(c,bodybuf);net_free(&response);return result;
}
static void begin(Runtime *r){
 JS_RunGC(r->rt);trace(r,"begin",0);atomic_store(&r->cancel,false);
 r->deadline=net_now()+45000;
 r->net=(NetBudget){r->external_cancel?r->external_cancel:&r->cancel,r->deadline,0,0,&r->connection};
 if(r->discard_timers){
  // A cancelled paced request must not run when a later action pumps timers.
  JSContext *c=r->ctx;
  JSValue global=JS_GetGlobalObject(c),discard=JS_GetPropertyStr(c,global,"__discardTimers");
  JSValue result=JS_Call(c,discard,global,0,NULL);
  bool failed=JS_IsException(result);
  if(failed)JS_FreeValue(c,JS_GetException(c));
  JS_FreeValue(c,result);JS_FreeValue(c,discard);JS_FreeValue(c,global);
  r->discard_timers=failed;
 }
}
static JSValue call(Runtime *r,const char *name,int argc,JSValue *args,char err[256]){
 JSContext *c=r->ctx;JSValue global=JS_GetGlobalObject(c),fn=JS_GetPropertyStr(c,global,name);JSValue p=JS_Call(c,fn,global,argc,args);JS_FreeValue(c,fn);JS_FreeValue(c,global);
 for(int i=0;i<argc;i++)JS_FreeValue(c,args[i]);
 if(JS_IsException(p)){exception(c,err);return JS_EXCEPTION;}
 unsigned jobs=0;
 while(JS_PromiseState(c,p)==JS_PROMISE_PENDING&&!interrupted(c,r)&&jobs++<100000){
  JSContext *jc=NULL;int n=JS_ExecutePendingJob(r->rt,&jc);
  if(n<0){exception(jc?jc:c,err);goto fail;}
  if(n==0){JSValue g=JS_GetGlobalObject(c),f=JS_GetPropertyStr(c,g,"__stepTimers"),v=JS_Call(c,f,g,0,NULL);JS_FreeValue(c,f);JS_FreeValue(c,g);int32_t ms=-1;if(JS_IsException(v)){exception(c,err);goto fail;}JS_ToInt32(c,&ms,v);JS_FreeValue(c,v);if(ms<0){snprintf(err,256,"unfinished promise");goto fail;}if(ms>0)delay(ms>20?20:ms);}
 }
 if(JS_PromiseState(c,p)==JS_PROMISE_REJECTED){JSValue e=JS_PromiseResult(c,p);errval(c,e,err);JS_FreeValue(c,e);goto fail;}
 if(JS_PromiseState(c,p)==JS_PROMISE_PENDING){
  r->discard_timers=true;snprintf(err,256,"JavaScript operation cancelled or expired");goto fail;
 }
 if(JS_PromiseState(c,p)==JS_PROMISE_FULFILLED){JSValue v=JS_PromiseResult(c,p);JS_FreeValue(c,p);return v;}
 return p;
fail:JS_FreeValue(c,p);return JS_EXCEPTION;
}
Runtime *runtime_open(bool newer,const char *bundle,size_t n,const char *meta,char err[256]){
 Runtime *r=calloc(1,sizeof(*r));if(!r){snprintf(err,256,"allocation");return NULL;}
 atomic_init(&r->cancel,false);r->rt=JS_NewRuntime2(&allocs,NULL);if(!r->rt)goto oom;
 JS_SetMemoryLimit(r->rt,(newer?24:12)*1024*1024);JS_SetMaxStackSize(r->rt,192*1024);JS_SetInterruptHandler(r->rt,interrupted,r);
 r->ctx=JS_NewContext(r->rt);if(!r->ctx)goto oom;
 JSContext *c=r->ctx;JS_SetContextOpaque(c,r);begin(r);
 JSValue g=JS_GetGlobalObject(c);JS_SetPropertyStr(c,g,"__nativeFetch",JS_NewCFunction(c,native_fetch,"__nativeFetch",4));JS_SetPropertyStr(c,g,"__trace",JS_NewCFunction(c,native_trace,"__trace",1));JS_SetPropertyStr(c,g,"__nativeURL",JS_NewCFunction(c,manga_url,"__nativeURL",4));JS_SetPropertyStr(c,g,"__now",JS_NewCFunction(c,native_now,"__now",0));JS_SetPropertyStr(c,g,"__decode",JS_NewCFunction(c,native_decode,"__decode",1));JS_SetPropertyStr(c,g,"__encode",JS_NewCFunction(c,native_encode,"__encode",1));JS_FreeValue(c,g);
 if(eval(c,polyfills,polyfills_len,"polyfills.js",err)||eval(c,dependencies,dependencies_len,"deps.js",err)||eval(c,nativeurl,nativeurl_len,"native-url.js",err)||eval(c,hostjs,hostjs_len,"host.js",err)||eval(c,bundle,n,"extension.js",err))goto fail;

 JSValue arg=JS_ParseJSON(c,meta,strlen(meta),"meta.json");if(JS_IsException(arg)){exception(c,err);goto fail;}
 JSValue result=call(r,"__openSource",1,&arg,err);if(JS_IsException(result))goto fail;JS_FreeValue(c,result);return r;
oom:snprintf(err,256,"runtime allocation");
fail:runtime_close(r);return NULL;
}
void runtime_set_cancel_flag(Runtime *r,atomic_bool *flag){if(r)r->external_cancel=flag;}
void runtime_cancel(Runtime *r){if(r)atomic_store(&r->cancel,true);}
void runtime_close(Runtime *r){if(!r)return;if(r->ctx)JS_FreeContext(r->ctx);if(r->rt)JS_FreeRuntime(r->rt);if(r->connection)curl_easy_cleanup(r->connection);free(r);}
static int json_result(Runtime *r,const char *name,int argc,JSValue *args,char **out,char err[256]){
 *out=NULL;begin(r);JSValue v=call(r,name,argc,args,err);trace(r,name,0);if(JS_IsException(v))return -1;
 const char *s=JS_ToCString(r->ctx,v);if(s){*out=strdup(s);JS_FreeCString(r->ctx,s);}JS_FreeValue(r->ctx,v);if(!*out){snprintf(err,256,"result allocation");return -1;}return 0;
}
int runtime_catalog(Runtime *r,const char *mode,unsigned page,const char *query,char **out,char err[256]){JSContext *c=r->ctx;JSValue args[]={JS_NewString(c,mode),JS_NewUint32(c,page),JS_NewString(c,query?query:"")};return json_result(r,"__catalog",3,args,out,err);}
int runtime_list(Runtime *r,bool pages,unsigned index,char **out,char err[256]){JSValue v=JS_NewUint32(r->ctx,index);return json_result(r,pages?"__pages":"__chapters",1,&v,out,err);}
static int runtime_image_variant(Runtime *r,const char *function,unsigned index,unsigned char **bytes,size_t *len,char err[256]){
 *bytes=NULL;*len=0;begin(r);r->deadline=net_now()+75000;r->net.deadline=r->deadline;JSContext *c=r->ctx;JSValue arg=JS_NewUint32(c,index),v=call(r,function,1,&arg,err);if(JS_IsException(v))return -1;
 if(JS_IsNull(v)){JS_FreeValue(c,v);return 1;}
 JSValue ab;uint8_t *p;size_t n;if(!byteview(c,v,&ab,&p,&n)&&n&&n<=4*1024*1024){*bytes=malloc(n);if(*bytes){memcpy(*bytes,p,n);*len=n;}}
 JS_FreeValue(c,ab);JS_FreeValue(c,v);if(!*bytes){snprintf(err,256,"invalid or oversized image");return -1;}return 0;
}
int runtime_image(Runtime *r,unsigned index,unsigned char **bytes,size_t *len,char err[256]){
 return runtime_image_variant(r,"__image",index,bytes,len,err);
}
int runtime_image_fallback(Runtime *r,unsigned index,unsigned char **bytes,size_t *len,char err[256]){
 return runtime_image_variant(r,"__imageFallback",index,bytes,len,err);
}

#ifndef MANGA_WEB_ONLY
const char *runtime_fixture_bundle(size_t *len){*len=extension_len;return extension;}
const char *runtime_fixture_meta(void){return rawmeta;}

/* AOT preparation context deliberately has no native fetch, filesystem, timers,
 * URL helper or extension host. It shares the 3DS-safe allocator. */
int runtime_eval_pure(const char *source,size_t len,atomic_bool *cancel,char **json,char err[256]){
 *json=NULL;if(!source||!len||len>1024*1024){snprintf(err,256,"AOT JS size limit");return -1;}
 Runtime r={0};atomic_init(&r.cancel,false);r.external_cancel=cancel;
 r.rt=JS_NewRuntime2(&allocs,NULL);if(!r.rt){snprintf(err,256,"AOT JS runtime allocation");return -1;}
 JS_SetMemoryLimit(r.rt,2*1024*1024);JS_SetMaxStackSize(r.rt,128*1024);
 r.deadline=net_now()+5000;JS_SetInterruptHandler(r.rt,interrupted,&r);
 r.ctx=JS_NewContext(r.rt);int rc=-1;
 if(!r.ctx){snprintf(err,256,"AOT JS context allocation");goto done;}
 JSValue v=JS_Eval(r.ctx,source,len,"aot.js",JS_EVAL_TYPE_GLOBAL);
 if(JS_IsException(v)){exception(r.ctx,err);goto done;}
 if(!JS_IsString(v)){snprintf(err,256,"AOT result must be JSON string");JS_FreeValue(r.ctx,v);goto done;}
 size_t n;const char *s=JS_ToCStringLen(r.ctx,&n,v);
 if(s&&n<=8192){*json=malloc(n+1);if(*json){memcpy(*json,s,n);(*json)[n]=0;rc=0;}}
 if(s)JS_FreeCString(r.ctx,s);JS_FreeValue(r.ctx,v);
 if(rc)snprintf(err,256,"AOT result size or allocation");
done:if(r.ctx)JS_FreeContext(r.ctx);JS_FreeRuntime(r.rt);return rc;
}

static int eval_aot_network(const char *source,size_t len,bool newer,atomic_bool *cancel,
                            const char *fixture,char **json,char err[256]){
 *json=NULL;if(!source||!len||len>1024*1024){snprintf(err,256,"AOT JS size limit");return -1;}
 Runtime r={0};atomic_init(&r.cancel,false);r.external_cancel=cancel;
 r.rt=JS_NewRuntime2(&allocs,NULL);if(!r.rt){snprintf(err,256,"AOT runtime allocation");return -1;}
 JS_SetMemoryLimit(r.rt,(newer?48:12)*1024*1024);JS_SetMaxStackSize(r.rt,192*1024);
 JS_SetInterruptHandler(r.rt,interrupted,&r);r.ctx=JS_NewContext(r.rt);int rc=-1;
 if(!r.ctx){snprintf(err,256,"AOT context allocation");goto done;}
 JSContext *c=r.ctx;JS_SetContextOpaque(c,&r);begin(&r);
 /* Large archives require more CPU time on ARM11 than the host. The
  * request itself remains independently bounded by the network layer. */
 r.deadline=net_now()+180000;r.net.deadline=r.deadline;
 JSValue g=JS_GetGlobalObject(c);
 JS_SetPropertyStr(c,g,"__nativeURL",JS_NewCFunction(c,manga_url,"__nativeURL",4));
 JS_SetPropertyStr(c,g,"__decode",JS_NewCFunction(c,native_decode,"__decode",1));
 JS_SetPropertyStr(c,g,"__encode",JS_NewCFunction(c,native_encode,"__encode",1));
 if(fixture){
  JSValue f=JS_ParseJSON(c,fixture,strlen(fixture),"fixture.json");
  if(JS_IsException(f)){exception(c,err);JS_FreeValue(c,g);goto done;}
  JS_SetPropertyStr(c,g,"__aotFixture",f);
 }else JS_SetPropertyStr(c,g,"__nativeFetch",JS_NewCFunction(c,native_fetch,"__nativeFetch",4));
 JS_FreeValue(c,g);
 if(eval(c,polyfills,polyfills_len,"polyfills.js",err)||eval(c,dependencies,dependencies_len,"deps.js",err)||
    eval(c,nativeurl,nativeurl_len,"native-url.js",err))goto done;
 const char *bridge="globalThis.__aotFetch=(url,headers)=>{"
   "const r=typeof __aotFixture!=='undefined'?__aotFixture[url]:__nativeFetch(url,'GET',headers,undefined);"
   "if(!r||!Number.isInteger(r.status)||typeof r.url!=='string')throw Error('Missing HTTP response');"
   "return {status:r.status,url:r.url,text:typeof r.text==='string'?r.text:__decode(r.body)};};";
 if(eval(c,bridge,strlen(bridge),"aot-network.js",err))goto done;
 JSValue v=JS_Eval(c,source,len,"aot-reader.js",JS_EVAL_TYPE_GLOBAL);
 if(JS_IsException(v)){trace(&r,"AOT evaluation error",len);exception(c,err);goto done;}
 trace(&r,"AOT evaluation done",len);
 if(!JS_IsString(v)){snprintf(err,256,"AOT result must be JSON string");JS_FreeValue(c,v);goto done;}
 size_t n;const char *text=JS_ToCStringLen(c,&n,v);
 if(text&&n<=2*1024*1024){*json=malloc(n+1);if(*json){memcpy(*json,text,n);(*json)[n]=0;rc=0;}}
 if(text)JS_FreeCString(c,text);JS_FreeValue(c,v);
 if(rc)snprintf(err,256,"AOT result size or allocation");
done:if(r.ctx)JS_FreeContext(r.ctx);JS_FreeRuntime(r.rt);return rc;
}
int runtime_eval_aot(const char *source,size_t len,bool newer,atomic_bool *cancel,char **json,char err[256]){
 return eval_aot_network(source,len,newer,cancel,NULL,json,err);
}
#ifndef __3DS__
int runtime_eval_aot_fixture(const char *source,size_t len,const char *fixture,char **json,char err[256]){
 return eval_aot_network(source,len,true,NULL,fixture,json,err);
}
#endif

#define AOT_SLOTS 4
struct AotRuntime { Runtime r; JSValue functions[AOT_SLOTS]; const char *sources[AOT_SLOTS]; };
static void aot_perf(const char *phase,unsigned slot,uint64_t start){
#ifdef __3DS__
 FILE *f=fopen("sdmc:/3ds/manga3ds/aot-perf.log","a");
 if(f){fprintf(f,"%s slot=%u ms=%llu\n",phase,slot,(unsigned long long)(net_now()-start));fclose(f);}
#else
 (void)phase;(void)slot;(void)start;
#endif
}
void runtime_aot_close(AotRuntime *s){
 if(!s)return;
 if(s->r.ctx){
  for(unsigned i=0;i<AOT_SLOTS;i++)JS_FreeValue(s->r.ctx,s->functions[i]);
  JS_FreeContext(s->r.ctx);
 }
 if(s->r.rt)JS_FreeRuntime(s->r.rt);
 free(s);
}
static void aot_begin(Runtime *r,atomic_bool *cancel,CURL **connection){
 atomic_store(&r->cancel,false);r->external_cancel=cancel;
 r->deadline=net_now()+180000;
 r->net=(NetBudget){cancel?cancel:&r->cancel,r->deadline,0,0,connection};
}
static AotRuntime *aot_open(bool newer,CURL **connection,atomic_bool *cancel,char err[256]){
 uint64_t start=net_now();
 AotRuntime *s=calloc(1,sizeof *s);
 if(!s){snprintf(err,256,"AOT allocation");return NULL;}
 for(unsigned i=0;i<AOT_SLOTS;i++)s->functions[i]=JS_UNDEFINED;
 Runtime *r=&s->r;atomic_init(&r->cancel,false);aot_begin(r,cancel,connection);
 r->rt=JS_NewRuntime2(&allocs,NULL);
 if(!r->rt){snprintf(err,256,"AOT runtime allocation");goto fail;}
 JS_SetMemoryLimit(r->rt,(newer?48:12)*1024*1024);JS_SetMaxStackSize(r->rt,192*1024);
 JS_SetInterruptHandler(r->rt,interrupted,r);
 r->ctx=JS_NewContext(r->rt);if(!r->ctx){snprintf(err,256,"AOT context allocation");goto fail;}
 JSContext *c=r->ctx;JS_SetContextOpaque(c,r);
 JSValue g=JS_GetGlobalObject(c);
 JS_SetPropertyStr(c,g,"__nativeURL",JS_NewCFunction(c,manga_url,"__nativeURL",4));
 JS_SetPropertyStr(c,g,"__decode",JS_NewCFunction(c,native_decode,"__decode",1));
 JS_SetPropertyStr(c,g,"__encode",JS_NewCFunction(c,native_encode,"__encode",1));
 JS_SetPropertyStr(c,g,"__nativeFetch",JS_NewCFunction(c,native_fetch,"__nativeFetch",4));
 JS_FreeValue(c,g);
 const char *bridge="globalThis.__aotFetch=(url,headers)=>{"
   "const r=__nativeFetch(url,'GET',headers,undefined);"
   "if(!r||!Number.isInteger(r.status)||typeof r.url!=='string')throw Error('Missing HTTP response');"
   "return {status:r.status,url:r.url,text:__decode(r.body)};};";
 if(eval(c,polyfills,polyfills_len,"polyfills.js",err)||eval(c,dependencies,dependencies_len,"deps.js",err)||
    eval(c,nativeurl,nativeurl_len,"native-url.js",err)||eval(c,bridge,strlen(bridge),"aot-network.js",err))goto fail;
 aot_perf("runtime-init",0,start);return s;
fail:runtime_aot_close(s);return NULL;
}
int runtime_aot_call(AotRuntime **session,unsigned slot,const char *function,const char *input,
    bool newer,CURL **connection,atomic_bool *cancel,char **json,char err[256]){
 *json=NULL;
 if(!session||slot>=AOT_SLOTS||!function||!input||strlen(function)>1024*1024||strlen(input)>2*1024*1024){
  snprintf(err,256,"AOT function/input limit");return -1;
 }
 if(cancel&&atomic_load(cancel)){snprintf(err,256,"Cancelled");return -1;}
 if(!*session)*session=aot_open(newer,connection,cancel,err);
 AotRuntime *s=*session;if(!s)return -1;
 Runtime *r=&s->r;JSContext *c=r->ctx;aot_begin(r,cancel,connection);
 if(s->sources[slot]!=function){
  uint64_t start=net_now();
  JSValue fn=JS_Eval(c,function,strlen(function),"aot-method.js",JS_EVAL_TYPE_GLOBAL);
  if(JS_IsException(fn)){exception(c,err);goto fail;}
  if(!JS_IsFunction(c,fn)){JS_FreeValue(c,fn);snprintf(err,256,"AOT method is not a function");goto fail;}
  JS_FreeValue(c,s->functions[slot]);s->functions[slot]=fn;s->sources[slot]=function;
  aot_perf("method-parse",slot,start);
 }
 uint64_t start=net_now();
 JSValue arg=JS_ParseJSON(c,input,strlen(input),"aot-input.json");
 if(JS_IsException(arg)){exception(c,err);goto fail;}
 JSValue result=JS_Call(c,s->functions[slot],JS_UNDEFINED,1,&arg);JS_FreeValue(c,arg);
 if(JS_IsException(result)){exception(c,err);goto fail;}
 JSValue v=JS_JSONStringify(c,result,JS_UNDEFINED,JS_UNDEFINED);JS_FreeValue(c,result);
 if(JS_IsException(v)){exception(c,err);goto fail;}
 if(!JS_IsString(v)){JS_FreeValue(c,v);snprintf(err,256,"AOT result must be JSON string");goto fail;}
 size_t n;const char *str=JS_ToCStringLen(c,&n,v);
 if(str&&n<=2*1024*1024){*json=malloc(n+1);if(*json){memcpy(*json,str,n);(*json)[n]=0;}}
 if(str)JS_FreeCString(c,str);JS_FreeValue(c,v);
 if(!*json){snprintf(err,256,"AOT result size or allocation");goto fail;}
 if(interrupted(c,r)){free(*json);*json=NULL;snprintf(err,256,"Cancelled or expired");goto fail;}
 /* Method-local object cycles and DOMs must not accumulate between pages. */
 JS_RunGC(r->rt);aot_perf("method-call",slot,start);
 r->external_cancel=NULL;r->net=(NetBudget){0};err[0]=0;return 0;
fail:
 /* An interrupted or failed operation cannot poison the next call. */
 runtime_aot_close(s);*session=NULL;return -1;
}
#endif
