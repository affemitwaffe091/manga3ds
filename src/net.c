#include "net.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <stdbool.h>
#include <time.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#ifdef __3DS__
#include <3ds.h>
#include <mbedtls/ssl.h>
#include <mbedtls/threading.h>
#include <mbedtls/x509_crt.h>
static mbedtls_x509_crt chain;
static CURLcode sslctx(CURL *c,void *ctx,void *p){(void)c;(void)p;mbedtls_ssl_conf_ca_chain(ctx,&chain,NULL);return CURLE_OK;}
static void tls_mutex_init(mbedtls_threading_mutex_t *mutex){
 LightLock_Init(&mutex->lock);
 mutex->ready=1;
}
static void tls_mutex_free(mbedtls_threading_mutex_t *mutex){mutex->ready=0;}
static int tls_mutex_lock(mbedtls_threading_mutex_t *mutex){
 if(!mutex||!mutex->ready)return MBEDTLS_ERR_THREADING_MUTEX_ERROR;
 LightLock_Lock(&mutex->lock);
 return 0;
}
static int tls_mutex_unlock(mbedtls_threading_mutex_t *mutex){
 if(!mutex||!mutex->ready)return MBEDTLS_ERR_THREADING_MUTEX_ERROR;
 LightLock_Unlock(&mutex->lock);
 return 0;
}
static void tls_exit(void){
 mbedtls_x509_crt_free(&chain);
 mbedtls_threading_free_alt();
 sslcExit();
}
#endif
#define CAP (4u*1024*1024)
#define TOTAL (20u*1024*1024)
uint64_t net_now(void){
#ifdef __3DS__
return osGetTime();
#else
struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000;
#endif
}
int net_init(const char *ca){
#ifdef __3DS__
if(R_FAILED(sslcInit(0)))return -1;
mbedtls_threading_set_alt(tls_mutex_init,tls_mutex_free,tls_mutex_lock,tls_mutex_unlock);
mbedtls_x509_crt_init(&chain);
if(!ca||mbedtls_x509_crt_parse_file(&chain,ca)<0){tls_exit();return -1;}
#else
(void)ca;
#endif
if(curl_global_init(CURL_GLOBAL_DEFAULT)){
#ifdef __3DS__
tls_exit();
#endif
return -1;}return 0;
}
void net_exit(void){curl_global_cleanup();
#ifdef __3DS__
tls_exit();
#endif
}
int net_public_ipv4(uint32_t a){
 unsigned x=a>>24,y=(a>>16)&255,z=(a>>8)&255;
 return !(x==0||x==10||x==127||x>=224||(x==100&&y>=64&&y<=127)||(x==169&&y==254)||(x==172&&y>=16&&y<=31)||(x==192&&(y==168||y==0||y==88))||(x==198&&(y==18||y==19||(y==51&&z==100)))||(x==203&&y==0&&z==113));
}
static curl_socket_t open_public(void *p,curlsocktype why,struct curl_sockaddr *addr){
 (void)p;if(why!=CURLSOCKTYPE_IPCXN||addr->family!=AF_INET||addr->addrlen<sizeof(struct sockaddr_in))return CURL_SOCKET_BAD;
 const struct sockaddr_in *v=(const struct sockaddr_in*)&addr->addr;
 if(!net_public_ipv4(ntohl(v->sin_addr.s_addr)))return CURL_SOCKET_BAD;
 curl_socket_t fd=socket(addr->family,addr->socktype,addr->protocol);
#ifdef __3DS__
 /* Hardware tuning informed by SpeedyFTP's published measurements.
  * Keep windows below 64 KiB; use smaller sizes if SOC refuses.
  * Only receive is enlarged for our HTTPS download workload. */
 if(fd!=CURL_SOCKET_BAD){
  const int candidates[]={32768,16384};
  int accepted=0;
  for(unsigned i=0;i<sizeof candidates/sizeof *candidates;i++)
   if(!setsockopt(fd,SOL_SOCKET,SO_RCVBUF,&candidates[i],sizeof candidates[i])){
    accepted=candidates[i];break;
   }
  int actual=0;socklen_t size=sizeof actual;
  if(getsockopt(fd,SOL_SOCKET,SO_RCVBUF,&actual,&size))actual=-1;
  FILE *f=fopen("sdmc:/3ds/manga3ds/net-perf.log","a");
  if(f){fprintf(f,"receive window requested=%d actual=%d\n",accepted,actual);fclose(f);}
 }
#endif
 return fd;
}
int net_valid_url(const char *s){
 if(!s||strlen(s)>4096)return 0;
 for(const unsigned char *p=(const unsigned char*)s;*p;p++)if(*p<=32||*p==127||*p=='\\')return 0;
 CURLU *u=curl_url();if(!u)return 0;char *scheme=NULL,*host=NULL,*port=NULL;
 int ok=!curl_url_set(u,CURLUPART_URL,s,CURLU_DISALLOW_USER)&&!curl_url_get(u,CURLUPART_SCHEME,&scheme,0)&&!curl_url_get(u,CURLUPART_HOST,&host,0)&&!curl_url_get(u,CURLUPART_PORT,&port,CURLU_DEFAULT_PORT);
 if(ok){struct in_addr ip;ok=!strcmp(scheme,"https")&&!strcmp(port,"443")&&*host&&!strchr(host,':')&&strcasecmp(host,"localhost")&&(inet_pton(AF_INET,host,&ip)!=1||net_public_ipv4(ntohl(ip.s_addr)));}
 curl_free(scheme);curl_free(host);curl_free(port);curl_url_cleanup(u);return ok;
}
int net_header_valid(const char *k,const char *v){
 if(!k||!*k||!v||strlen(k)>128||strlen(v)>4096)return 0;
 for(const unsigned char *p=(const unsigned char*)k;*p;p++)if(!isalnum(*p)&&!strchr("!#$%&'*+-.^_`|~",*p))return 0;
 for(const unsigned char *p=(const unsigned char*)v;*p;p++)if(*p<32||*p==127)return 0;
 const char *deny[]={"host","connection","content-length","transfer-encoding","te","upgrade","expect","trailer","keep-alive","proxy-authorization","proxy-connection"};
 for(size_t i=0;i<sizeof(deny)/sizeof(*deny);i++)if(!strcasecmp(k,deny[i]))return 0;
 return strncasecmp(k,"proxy-",6)!=0;
}
static void headers_free(Response *r){for(size_t i=0;i<r->count;i++){free(r->headers[i].key);free(r->headers[i].value);}r->count=0;}
void net_free(Response *r){headers_free(r);free(r->data);free(r->url);memset(r,0,sizeof(*r));}
static size_t receive(char *p,size_t a,size_t b,void *opaque){
 Response *r=opaque;if(a&&b>SIZE_MAX/a)return 0;size_t n=a*b;if(n>CAP-r->len){r->size_limit=1;return 0;}
 size_t need=r->len+n+1;
 if(need>r->capacity){
  size_t cap=r->capacity?r->capacity:16384;
  while(cap<need)cap=cap>(CAP+1)/2?CAP+1:cap*2;
  unsigned char *q=realloc(r->data,cap);if(!q)return 0;
  r->data=q;r->capacity=cap;
 }
 memcpy(r->data+r->len,p,n);r->len+=n;r->data[r->len]=0;return n;
}
static size_t header(char *p,size_t a,size_t b,void *opaque){
 Response *r=opaque;if(a&&b>SIZE_MAX/a)return 0;size_t n=a*b;
 if(n>=5&&!memcmp(p,"HTTP/",5)){headers_free(r);return n;}
 char *s=memchr(p,':',n);if(!s||s==p)return n;
 if(r->count>=64||n>8192||s-p>128)return n;
 char *v=s+1,*end=p+n;while(v<end&&(*v==' '||*v=='\t'))v++;while(end>v&&(end[-1]=='\r'||end[-1]=='\n'||end[-1]==' '||end[-1]=='\t'))end--;
 if(end-v>4096)return n;char *key=strndup(p,s-p),*value=strndup(v,end-v);if(!key||!value){free(key);free(value);return 0;}
 for(char *i=key;*i;i++)*i=tolower((unsigned char)*i);r->headers[r->count++]=(Header){key,value};return n;
}
#ifdef __3DS__
static int download_priority=0x2f;
void net_set_ui_priority(int ui){
 download_priority=ui>0x18&&ui<=0x3f?ui-1:0x18;
}
static int network_priority_enter(void){
 s32 old;
 if(R_FAILED(svcGetThreadPriority(&old,CUR_THREAD_HANDLE)))return -1;
 if(old<=download_priority)return -1;
 if(R_FAILED(svcSetThreadPriority(CUR_THREAD_HANDLE,download_priority)))return -1;
 return old;
}
static void network_priority_leave(int old){
 if(old>=0)svcSetThreadPriority(CUR_THREAD_HANDLE,old);
}
#else
void net_set_ui_priority(int ui){(void)ui;}
static int network_priority_enter(void){return -1;}
static void network_priority_leave(int old){(void)old;}
#endif
static int stopped(NetBudget *b){return (b->cancel&&atomic_load(b->cancel))||net_now()>=b->deadline;}
static int progress(void *p,curl_off_t a,curl_off_t b,curl_off_t c,curl_off_t d){(void)a;(void)b;(void)c;(void)d;return stopped(p);}
static int same_origin(const char *a,const char *b){
 CURLU *x=curl_url(),*y=curl_url();char *h=NULL,*i=NULL;int ok=x&&y&&!curl_url_set(x,CURLUPART_URL,a,0)&&!curl_url_set(y,CURLUPART_URL,b,0)&&!curl_url_get(x,CURLUPART_HOST,&h,0)&&!curl_url_get(y,CURLUPART_HOST,&i,0)&&!strcasecmp(h,i);curl_free(h);curl_free(i);curl_url_cleanup(x);curl_url_cleanup(y);return ok;
}
int net_request(NetBudget *b,const char *url,const char *method,const unsigned char *body,size_t bodylen,const Header *h,size_t count,Response *out,char err[160]){
 memset(out,0,sizeof(*out));err[0]=0;
 if(!net_valid_url(url)||count>32||bodylen>CAP||(!body&&bodylen)||!method||(strcmp(method,"GET")&&strcmp(method,"HEAD")&&strcmp(method,"POST"))){snprintf(err,160,"invalid request");return -1;}
 for(size_t i=0;i<count;i++)if(!net_header_valid(h[i].key,h[i].value)){snprintf(err,160,"invalid header");return -1;}
 char *current=strdup(url);if(!current)return -1;int rc=-1;bool send_headers=true;
 for(unsigned hop=0;hop<=5;hop++){
  if(stopped(b)||b->requests>=24||b->bytes>=TOTAL){snprintf(err,160,"request budget exceeded");break;}b->requests++;
  CURL *c=b->reuse?*b->reuse:NULL;struct curl_slist *list=NULL;
  if(!c){c=curl_easy_init();if(b->reuse)*b->reuse=c;}
  if(!c){snprintf(err,160,"curl init failed");break;}
  /* Reset request-specific options, while retaining this source's
   * bounded connection/DNS/TLS-session cache. No cookie engine. */
  curl_easy_reset(c);curl_easy_setopt(c,CURLOPT_MAXCONNECTS,4L);
  bool identity=false;
  if(send_headers)for(size_t i=0;i<count;i++){
   if(!strcasecmp(h[i].key,"range"))identity=true;
   if(!strcasecmp(h[i].key,"accept-encoding"))continue;
   char line[4230];snprintf(line,sizeof(line),"%s: %s",h[i].key,h[i].value);struct curl_slist *next=curl_slist_append(list,line);if(!next){snprintf(err,160,"header allocation");goto cleanup;}list=next;
  }
  curl_easy_setopt(c,CURLOPT_URL,current);curl_easy_setopt(c,CURLOPT_HTTPHEADER,list);
  curl_easy_setopt(c,CURLOPT_FOLLOWLOCATION,0L);curl_easy_setopt(c,CURLOPT_PROTOCOLS_STR,"https");
  curl_easy_setopt(c,CURLOPT_PROXY,"");curl_easy_setopt(c,CURLOPT_IPRESOLVE,CURL_IPRESOLVE_V4);
  curl_easy_setopt(c,CURLOPT_OPENSOCKETFUNCTION,open_public);
  curl_easy_setopt(c,CURLOPT_SSL_VERIFYPEER,1L);curl_easy_setopt(c,CURLOPT_SSL_VERIFYHOST,2L);
#ifdef __3DS__
  curl_easy_setopt(c,CURLOPT_CAINFO,NULL);
  curl_easy_setopt(c,CURLOPT_CAPATH,NULL);
  curl_easy_setopt(c,CURLOPT_SSL_CTX_FUNCTION,sslctx);
#endif
  curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT_MS,8000L);uint64_t now=net_now();uint64_t remain=b->deadline>now?b->deadline-now:1;curl_easy_setopt(c,CURLOPT_TIMEOUT_MS,(long)(remain<60000?remain:60000));
  curl_easy_setopt(c,CURLOPT_BUFFERSIZE,65536L);curl_easy_setopt(c,CURLOPT_NOSIGNAL,1L);curl_easy_setopt(c,CURLOPT_ACCEPT_ENCODING,identity?"identity":"");curl_easy_setopt(c,CURLOPT_USERAGENT,"Manga3DS/0.0.2");
  curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,receive);curl_easy_setopt(c,CURLOPT_WRITEDATA,out);
  curl_easy_setopt(c,CURLOPT_HEADERFUNCTION,header);curl_easy_setopt(c,CURLOPT_HEADERDATA,out);
  curl_easy_setopt(c,CURLOPT_NOPROGRESS,0L);curl_easy_setopt(c,CURLOPT_XFERINFOFUNCTION,progress);curl_easy_setopt(c,CURLOPT_XFERINFODATA,b);
  if(!strcmp(method,"HEAD"))curl_easy_setopt(c,CURLOPT_NOBODY,1L);
  else curl_easy_setopt(c,CURLOPT_MAXFILESIZE_LARGE,(curl_off_t)CAP);
  if(!strcmp(method,"POST")){curl_easy_setopt(c,CURLOPT_POST,1L);curl_easy_setopt(c,CURLOPT_POSTFIELDS,body?(const char*)body:"");curl_easy_setopt(c,CURLOPT_POSTFIELDSIZE_LARGE,(curl_off_t)bodylen);}
  int old_priority=network_priority_enter();
  CURLcode code=curl_easy_perform(c);network_priority_leave(old_priority);b->bytes+=out->len;
#ifdef __3DS__
  double total=0,connect=0,tls=0,first=0;long fresh=0;
  curl_easy_getinfo(c,CURLINFO_TOTAL_TIME,&total);
  curl_easy_getinfo(c,CURLINFO_CONNECT_TIME,&connect);
  curl_easy_getinfo(c,CURLINFO_APPCONNECT_TIME,&tls);
  curl_easy_getinfo(c,CURLINFO_STARTTRANSFER_TIME,&first);
  curl_easy_getinfo(c,CURLINFO_NUM_CONNECTS,&fresh);
  FILE *perf=fopen("sdmc:/3ds/manga3ds/net-perf.log","a");
  if(perf){fprintf(perf,"bytes=%zu total=%lu tcp=%lu tls=%lu first=%lu new=%ld rc=%d\n",out->len,
   (unsigned long)(total*1000),(unsigned long)(connect*1000),(unsigned long)(tls*1000),
   (unsigned long)(first*1000),fresh,(int)code);fclose(perf);}
#endif
  curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&out->status);
  if(code!=CURLE_OK){
   if(out->status==200&&(out->size_limit||code==CURLE_FILESIZE_EXCEEDED)){
    snprintf(err,160,"HTTPS response exceeds the 4 MiB limit");
    rc=NET_RESPONSE_TOO_LARGE;
    goto cleanup;
   }
   double total=0;curl_easy_getinfo(c,CURLINFO_TOTAL_TIME,&total);
   snprintf(err,160,"HTTPS: %s (%zu bytes, %.1fs)",curl_easy_strerror(code),out->len,total);goto cleanup;
  }
  if(b->bytes>TOTAL){snprintf(err,160,"response budget exceeded");goto cleanup;}
  char *redirect=NULL;curl_easy_getinfo(c,CURLINFO_REDIRECT_URL,&redirect);
  if(out->status>=300&&out->status<400&&redirect){
   if(!net_valid_url(redirect)||hop==5){snprintf(err,160,"unsafe or excessive redirect");goto cleanup;}
   if(!same_origin(current,redirect)){send_headers=false;if(!strcmp(method,"POST")&&(out->status==307||out->status==308)){snprintf(err,160,"cross-origin POST redirect");goto cleanup;}}
   if(out->status==303||((out->status==301||out->status==302)&&!strcmp(method,"POST"))){method="GET";body=NULL;bodylen=0;}
   char *next=strdup(redirect);if(!next)goto cleanup;
   curl_easy_reset(c);curl_slist_free_all(list);if(!b->reuse)curl_easy_cleanup(c);net_free(out);free(current);current=next;continue;
  }
  out->url=strdup(current);if(!out->url){snprintf(err,160,"allocation");goto cleanup;}
  rc=0;
 cleanup:curl_easy_reset(c);curl_slist_free_all(list);if(!b->reuse)curl_easy_cleanup(c);break;
 }
 free(current);if(rc)net_free(out);return rc;
}

/* Split only an authenticated, stable representation: a successful
 * range probe must supply an exact Content-Range and a strong ETag.
 * Every segment must match both. No redirects on segment requests. */
#define IMAGE_PARTS 3
#define IMAGE_PROBE (64u*1024u)
typedef struct {
 CURL *easy;struct curl_slist *headers;Response res;
 size_t begin,end;CURLcode result;bool added,finished;
} ImagePart;
static const char *response_header(const Response *r,const char *key){
 const char *value=NULL;
 for(size_t i=0;i<r->count;i++)if(!strcasecmp(r->headers[i].key,key)){
  if(value)return NULL;value=r->headers[i].value;
 }
 return value;
}
static bool content_range(const Response *r,size_t start,size_t end,size_t total){
 const char *v=response_header(r,"content-range");unsigned long a,b,c;int n=0;
 return v&&sscanf(v,"bytes %lu-%lu/%lu%n",&a,&b,&c,&n)==3&&!v[n]&&
  a==start&&b==end&&c==total&&r->len==end-start+1;
}
static bool identity_response(const Response *r){
 const char *v=response_header(r,"content-encoding");
 return !v||!strcasecmp(v,"identity");
}
static size_t part_receive(char *p,size_t a,size_t b,void *opaque){
 ImagePart *part=opaque;if(a&&b>SIZE_MAX/a)return 0;
 size_t n=a*b,limit=part->end-part->begin+1;
 if(part->res.len>limit||n>limit-part->res.len)return 0;
 return receive(p,a,b,&part->res);
}
static int add_header(struct curl_slist **list,const char *key,const char *value){
 char line[4230];int n=snprintf(line,sizeof line,"%s: %s",key,value);
 if(n<0||(size_t)n>=sizeof line)return -1;
 struct curl_slist *next=curl_slist_append(*list,line);
 if(!next)return -1;*list=next;return 0;
}
static int configure_part(ImagePart *p,NetBudget *b,const char *url,const Header *h,size_t count,const char *etag){
 CURL *c=p->easy=curl_easy_init();if(!c)return -1;
 for(size_t i=0;i<count;i++)if(strcasecmp(h[i].key,"accept-encoding")&&add_header(&p->headers,h[i].key,h[i].value))return -1;
 char range[80];snprintf(range,sizeof range,"bytes=%zu-%zu",p->begin,p->end);
 if(add_header(&p->headers,"Range",range)||add_header(&p->headers,"If-Range",etag))return -1;
 curl_easy_setopt(c,CURLOPT_URL,url);curl_easy_setopt(c,CURLOPT_HTTPHEADER,p->headers);
 curl_easy_setopt(c,CURLOPT_FOLLOWLOCATION,0L);curl_easy_setopt(c,CURLOPT_PROTOCOLS_STR,"https");
 curl_easy_setopt(c,CURLOPT_PROXY,"");curl_easy_setopt(c,CURLOPT_IPRESOLVE,CURL_IPRESOLVE_V4);
 curl_easy_setopt(c,CURLOPT_OPENSOCKETFUNCTION,open_public);
 curl_easy_setopt(c,CURLOPT_SSL_VERIFYPEER,1L);curl_easy_setopt(c,CURLOPT_SSL_VERIFYHOST,2L);
#ifdef __3DS__
 curl_easy_setopt(c,CURLOPT_CAINFO,NULL);
 curl_easy_setopt(c,CURLOPT_CAPATH,NULL);
 curl_easy_setopt(c,CURLOPT_SSL_CTX_FUNCTION,sslctx);
#endif
 uint64_t now=net_now(),remain=b->deadline>now?b->deadline-now:1;
 curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT_MS,8000L);
 curl_easy_setopt(c,CURLOPT_TIMEOUT_MS,(long)(remain<60000?remain:60000));
 curl_easy_setopt(c,CURLOPT_BUFFERSIZE,65536L);curl_easy_setopt(c,CURLOPT_NOSIGNAL,1L);
 curl_easy_setopt(c,CURLOPT_ACCEPT_ENCODING,"identity");curl_easy_setopt(c,CURLOPT_USERAGENT,"Manga3DS/0.0.2");
 /* Separate TCP connections (do not multiplex all segments over one
  * HTTP/2 socket with the same small receive window). */
 curl_easy_setopt(c,CURLOPT_HTTP_VERSION,CURL_HTTP_VERSION_1_1);
 curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,part_receive);curl_easy_setopt(c,CURLOPT_WRITEDATA,p);
 curl_easy_setopt(c,CURLOPT_HEADERFUNCTION,header);curl_easy_setopt(c,CURLOPT_HEADERDATA,&p->res);
 curl_easy_setopt(c,CURLOPT_NOPROGRESS,0L);curl_easy_setopt(c,CURLOPT_XFERINFOFUNCTION,progress);
 curl_easy_setopt(c,CURLOPT_XFERINFODATA,b);
 return 0;
}
static int split_image(NetBudget *b,CURLM **pool,const char *url,const Header *h,size_t count,Response *probe,size_t total,const char *etag){
 size_t start=probe->len,remaining=total-start;
 unsigned n=remaining>=128*1024?IMAGE_PARTS:1;
 if(!pool||stopped(b)||b->requests+n>24||remaining>TOTAL-b->bytes)return -1;
 if(!*pool){
  *pool=curl_multi_init();if(!*pool)return -1;
  curl_multi_setopt(*pool,CURLMOPT_MAX_TOTAL_CONNECTIONS,(long)IMAGE_PARTS);
  curl_multi_setopt(*pool,CURLMOPT_MAXCONNECTS,(long)IMAGE_PARTS);
 }
 CURLM *multi=*pool;ImagePart parts[IMAGE_PARTS]={0};int rc=-1,running=0;
 uint64_t began=net_now();int old_priority=-1;
 for(unsigned i=0;i<n;i++){
  ImagePart *p=parts+i;p->begin=start+(remaining*i)/n;p->end=start+(remaining*(i+1))/n-1;
  if(configure_part(p,b,url,h,count,etag)||curl_multi_add_handle(multi,p->easy)!=CURLM_OK)goto done;
  p->added=true;b->requests++;
 }
 old_priority=network_priority_enter();
 do {
  if(stopped(b)||curl_multi_perform(multi,&running)!=CURLM_OK)goto done;
  int messages=0;CURLMsg *msg;
  while((msg=curl_multi_info_read(multi,&messages)))if(msg->msg==CURLMSG_DONE){
   for(unsigned i=0;i<n;i++)if(parts[i].easy==msg->easy_handle){
    parts[i].finished=true;parts[i].result=msg->data.result;
    if(msg->data.result!=CURLE_OK)goto done;
   }
  }
  if(running&&curl_multi_poll(multi,NULL,0,50,NULL)!=CURLM_OK)goto done;
 }while(running);
 for(unsigned i=0;i<n;i++){
  ImagePart *p=parts+i;long status=0;curl_easy_getinfo(p->easy,CURLINFO_RESPONSE_CODE,&status);
  const char *tag=response_header(&p->res,"etag");
  if(!p->finished||p->result!=CURLE_OK||status!=206||!tag||strcmp(etag,tag)||
     !identity_response(&p->res)||!content_range(&p->res,p->begin,p->end,total))goto done;
 }
 {
  unsigned char *data=realloc(probe->data,total+1);if(!data)goto done;
  probe->data=data;probe->capacity=total+1;
  for(unsigned i=0;i<n;i++)memcpy(data+parts[i].begin,parts[i].res.data,parts[i].res.len);
  probe->len=total;data[total]=0;probe->status=200;rc=0;
 }
done:
 network_priority_leave(old_priority);
 for(unsigned i=0;i<n;i++){
  ImagePart *p=parts+i;b->bytes+=p->res.len;
  if(p->added)curl_multi_remove_handle(multi,p->easy);
  if(p->easy)curl_easy_cleanup(p->easy);
  curl_slist_free_all(p->headers);net_free(&p->res);
 }
#ifdef __3DS__
 FILE *f=fopen("sdmc:/3ds/manga3ds/net-perf.log","a");
 if(f){fprintf(f,"range parts=%u bytes=%zu ms=%llu rc=%d\n",n,remaining,(unsigned long long)(net_now()-began),rc);fclose(f);}
#else
 (void)began;
#endif
 return rc;
}
int net_image_request(NetBudget *b,CURLM **pool,const char *url,const Header *h,size_t count,Response *out,char err[160]){
 if(!pool||count>=32||!net_valid_url(url))return net_request(b,url,"GET",NULL,0,h,count,out,err);
 for(size_t i=0;i<count;i++)if(!net_header_valid(h[i].key,h[i].value)||
    !strcasecmp(h[i].key,"range")||!strcasecmp(h[i].key,"if-range"))
  return net_request(b,url,"GET",NULL,0,h,count,out,err);
 Header probe_headers[32];if(count)memcpy(probe_headers,h,count*sizeof *h);
 probe_headers[count]=(Header){"Range","bytes=0-65535"};
 Response probe={0};
 if(!net_request(b,url,"GET",NULL,0,probe_headers,count+1,&probe,err)){
  if(probe.status==200){*out=probe;return 0;}
  unsigned long a,z,total;int n=0;const char *v=response_header(&probe,"content-range");
  if(probe.status==206&&v&&sscanf(v,"bytes %lu-%lu/%lu%n",&a,&z,&total,&n)==3&&!v[n]&&
     a==0&&total>0&&total<=CAP&&z<total&&z<IMAGE_PROBE&&
     identity_response(&probe)&&content_range(&probe,0,z,total)){
   if(probe.len==total){probe.status=200;*out=probe;return 0;}
   const char *etag=response_header(&probe,"etag");size_t elen=etag?strlen(etag):0;
   if(elen>=2&&etag[0]=='"'&&etag[elen-1]=='"'&&net_header_valid("If-Range",etag)&&
      probe.url&&!strcmp(probe.url,url)&&!split_image(b,pool,url,h,count,&probe,total,etag)){
    *out=probe;return 0;
   }
  }
 }
 net_free(&probe);
 /* Unsupported ranges, changed representations, or partial errors must
  * never yield a corrupt image. Retry the ordinary request if budget permits. */
 return net_request(b,url,"GET",NULL,0,h,count,out,err);
}
