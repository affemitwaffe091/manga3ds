#include "urlhost.h"
#include <curl/curl.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
static int put(JSContext *c,JSValue o,const char *k,const char *v){
 return JS_SetPropertyStr(c,o,k,JS_NewString(c,v?v:""));
}
static bool sane(const char *s){
 if(!s||strlen(s)>8192)return false;
 for(const unsigned char *p=(const unsigned char*)s;*p;p++)if(*p<32||*p==127||*p=='\\')return false;
 return true;
}
static char *part(CURLU *u,CURLUPart p,unsigned flags){
 char *s=NULL;if(curl_url_get(u,p,&s,flags))return NULL;return s;
}
static bool host_ok(const char *s){
 if(!s||!*s||strlen(s)>254)return false;
 for(const unsigned char *p=(const unsigned char*)s;*p;p++)
  if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='-'||*p=='.'))return false;
 return true;
}
JSValue manga_url(JSContext *c,JSValueConst th,int argc,JSValueConst *a){
 (void)th;
 if(argc!=4)return JS_ThrowTypeError(c,"URL arguments");
 const char *input=JS_ToCString(c,a[0]),*base=JS_IsNull(a[1])?NULL:JS_ToCString(c,a[1]),*key=JS_IsNull(a[2])?NULL:JS_ToCString(c,a[2]),*value=JS_IsNull(a[3])?NULL:JS_ToCString(c,a[3]);
 CURLU *u=curl_url();JSValue out=JS_UNDEFINED;
 char *scheme=NULL,*host=NULL,*port=NULL,*path=NULL,*query=NULL,*fragment=NULL,*href=NULL;
 if(!u||!sane(input)||(base&&!sane(base))||(value&&!sane(value)))goto fail;
 if(base&&curl_url_set(u,CURLUPART_URL,base,CURLU_DISALLOW_USER))goto fail;
 if(curl_url_set(u,CURLUPART_URL,input,CURLU_DISALLOW_USER))goto fail;
 if(key){
  if(!value)goto fail;
  CURLUPart p;
  if(!strcmp(key,"scheme"))p=CURLUPART_SCHEME;
  else if(!strcmp(key,"hostname"))p=CURLUPART_HOST;
  else if(!strcmp(key,"port"))p=CURLUPART_PORT;
  else if(!strcmp(key,"path"))p=CURLUPART_PATH;
  else if(!strcmp(key,"query"))p=CURLUPART_QUERY;
  else if(!strcmp(key,"fragment"))p=CURLUPART_FRAGMENT;
  else if(!strcmp(key,"host")){
   CURLU *t=curl_url();char tmp[512];if(!t||strlen(value)>450){curl_url_cleanup(t);goto fail;}
   snprintf(tmp,sizeof tmp,"https://%s",value);
   if(curl_url_set(t,CURLUPART_URL,tmp,CURLU_DISALLOW_USER)){curl_url_cleanup(t);goto fail;}
   char *h=part(t,CURLUPART_HOST,0),*pr=part(t,CURLUPART_PORT,0),*pa=part(t,CURLUPART_PATH,0),*qu=part(t,CURLUPART_QUERY,0),*fr=part(t,CURLUPART_FRAGMENT,0);
   bool ok=h&&pa&&!strcmp(pa,"/")&&!qu&&!fr&&!curl_url_set(u,CURLUPART_HOST,h,0)&&!curl_url_set(u,CURLUPART_PORT,pr,0);
   curl_free(h);curl_free(pr);curl_free(pa);curl_free(qu);curl_free(fr);curl_url_cleanup(t);if(!ok)goto fail;
   goto serialize;
  }else goto fail;
  if(curl_url_set(u,p,*value?value:NULL,0))goto fail;
 }
serialize:
 scheme=part(u,CURLUPART_SCHEME,0);host=part(u,CURLUPART_HOST,0);port=part(u,CURLUPART_PORT,CURLU_NO_DEFAULT_PORT);path=part(u,CURLUPART_PATH,0);query=part(u,CURLUPART_QUERY,0);fragment=part(u,CURLUPART_FRAGMENT,0);
 href=part(u,CURLUPART_URL,CURLU_NO_DEFAULT_PORT);
 if(!scheme||(!strcmp(scheme,"https")?false:strcmp(scheme,"http")!=0)||!host_ok(host)||!href)goto fail;
 char protocol[16],authority[300],origin[320],search[8194],hash[8194];
 if((query&&strlen(query)>8192)||(fragment&&strlen(fragment)>8192))goto fail;
 snprintf(protocol,sizeof protocol,"%s:",scheme);snprintf(authority,sizeof authority,"%s%s%s",host,port?":":"",port?port:"");snprintf(origin,sizeof origin,"%s//%s",protocol,authority);
 snprintf(search,sizeof search,"%s%s",query?"?":"",query?query:"");snprintf(hash,sizeof hash,"%s%s",fragment?"#":"",fragment?fragment:"");
 out=JS_NewObject(c);if(JS_IsException(out))goto done;
 if(put(c,out,"href",href)<0||put(c,out,"protocol",protocol)<0||put(c,out,"hostname",host)<0||put(c,out,"host",authority)<0||put(c,out,"origin",origin)<0||put(c,out,"port",port)<0||put(c,out,"pathname",path?path:"/")<0||put(c,out,"search",search)<0||put(c,out,"hash",hash)<0){JS_FreeValue(c,out);out=JS_EXCEPTION;}
 goto done;
fail:out=JS_ThrowTypeError(c,"Unsupported or invalid HTTP URL");
done:
 curl_free(scheme);curl_free(host);curl_free(port);curl_free(path);curl_free(query);curl_free(fragment);curl_free(href);curl_url_cleanup(u);
 if(input)JS_FreeCString(c,input);if(base)JS_FreeCString(c,base);if(key)JS_FreeCString(c,key);if(value)JS_FreeCString(c,value);return out;
}
