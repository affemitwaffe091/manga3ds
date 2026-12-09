#include "kei_index.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <zlib.h>

#define INDEX_CAP (2u*1024u*1024u)
#define ENTRY_CAP 3000u
typedef struct {const unsigned char *p;size_t n;} Slice;
typedef struct {unsigned id,wire;uint64_t number;Slice bytes;} Field;
static int var(Slice *s,uint64_t *v){
 *v=0;for(unsigned i=0;i<10;i++){
  if(!s->n)return 0;unsigned c=*s->p++;s->n--;
  if(i==9&&(c&0xfe))return 0;
  *v|=(uint64_t)(c&127)<<(7*i);if(!(c&128))return 1;
 }return 0;
}
static int next(Slice *s,Field *f){
 if(!s->n)return 0;uint64_t key=0,n=0;*f=(Field){0};
 if(!var(s,&key)||!(key>>3)||(key>>3)>0x1fffffff)return -1;
 f->id=(unsigned)(key>>3);f->wire=key&7;
 switch(f->wire){
 case 0:return var(s,&f->number)?1:-1;
 case 1:n=8;break;case 5:n=4;break;
 case 2:if(!var(s,&n))return -1;break;
 default:return -1;
 }
 if(n>s->n)return -1;f->bytes=(Slice){s->p,(size_t)n};s->p+=n;s->n-=n;return 1;
}
static const char *str(json_t *e,const char *k){return json_string_value(json_object_get(e,k));}
static int token(const char *s,size_t cap){
 if(!s||!*s||strlen(s)>cap||strstr(s,".."))return 0;
 for(;*s;s++)if(!isalnum((unsigned char)*s)&&*s!='.'&&*s!='_'&&*s!='-')return 0;
 return 1;
}
static int apk_url(const char *s){
 if(!s||strlen(s)>512||strncmp(s,KEI_APK_PREFIX,strlen(KEI_APK_PREFIX)))return 0;
 s+=strlen(KEI_APK_PREFIX);const char *slash=strchr(s,'/');
 if(!slash||slash==s||slash-s>80)return 0;
 char tag[81];memcpy(tag,s,slash-s);tag[slash-s]=0;
 const char *file=slash+1;size_t n=strlen(file);
 return token(tag,80)&&token(file,200)&&n>4&&!strcmp(file+n-4,".apk");
}
int kei_entry_valid(json_t *e){
 const char *p=str(e,"pkg"),*name=str(e,"name"),*version=str(e,"version"),*lang=str(e,"lang");
 return json_is_object(e)&&p&&!strncmp(p,"eu.kanade.tachiyomi.extension.",sizeof("eu.kanade.tachiyomi.extension.")-1)&&token(p,159)&&
 name&&*name&&strlen(name)<=256&&token(version,80)&&token(lang,20)&&apk_url(str(e,"apk"))&&
 json_integer_value(json_object_get(e,"code"))>0&&json_integer_value(json_object_get(e,"code"))<=UINT32_MAX&&
 json_is_integer(json_object_get(e,"warning"))&&
 json_integer_value(json_object_get(e,"warning"))>=KEI_SAFE&&
 json_integer_value(json_object_get(e,"warning"))<=KEI_NSFW;
}
bool kei_entry_visible(json_t *e,bool include_adult){
 return kei_entry_valid(e)&&(include_adult||json_integer_value(json_object_get(e,"warning"))==KEI_SAFE);
}
static int setstr(json_t *e,const char *k,Slice b,size_t max){
 if(!b.n||b.n>max||memchr(b.p,0,b.n)||json_object_get(e,k))return 0;
 json_t *v=json_stringn((const char*)b.p,b.n);
 return v&&json_object_set_new(e,k,v)==0;
}
static int resources(json_t *e,Slice s){
 Field f;int rc;while((rc=next(&s,&f))>0)
  if(f.id==1&&(f.wire!=2||!setstr(e,"apk",f.bytes,512)))return 0;
 return rc==0;
}
/* Keep bounded source identity metadata for multilingual factory APKs.
 * Missing identity fields do not affect legacy registry validity. */
static int source_info(Slice s,char lang[21],json_t *sources,int *complete){
 Field f;int rc;char one[21]="";json_t *v=json_object();
 if(!v)return 0;
 while((rc=next(&s,&f))>0){
  if(f.id==3){
   if(f.wire!=2||!f.bytes.n||f.bytes.n>20||memchr(f.bytes.p,0,f.bytes.n)||*one)goto bad;
   memcpy(one,f.bytes.p,f.bytes.n);one[f.bytes.n]=0;if(!token(one,20))goto bad;
  }else if(f.id==2){
   if(f.wire!=2||!setstr(v,"name",f.bytes,256))*complete=0;
  }else if(f.id==4){
   if(f.wire!=2||!setstr(v,"baseUrl",f.bytes,2048))*complete=0;
  }
 }
 if(rc<0||!*one)goto bad;
 if(!*lang)strcpy(lang,one);else if(strcmp(lang,one))strcpy(lang,"all");
 if(!json_object_get(v,"name")||!json_object_get(v,"baseUrl")||json_array_size(sources)>=32)*complete=0;
 if(*complete){
  if(json_object_set_new(v,"lang",json_string(one))||json_array_append(sources,v))goto bad;
 }
 json_decref(v);return 1;
bad:json_decref(v);return 0;
}
static json_t *entry(Slice s){
 json_t *e=json_object(),*sources=json_array();if(!e||!sources){json_decref(e);json_decref(sources);return NULL;}
 int complete=1;
 Field f;int rc;char lang[21]="";unsigned seen=0;
 while((rc=next(&s,&f))>0){
  if(f.id>=1&&f.id<=7){unsigned bit=1u<<f.id;if(seen&bit)goto bad;seen|=bit;}
  switch(f.id){
  case 1:if(f.wire!=2||!setstr(e,"name",f.bytes,256))goto bad;break;
  case 2:if(f.wire!=2||!setstr(e,"pkg",f.bytes,159))goto bad;break;
  case 3:if(f.wire!=2||!resources(e,f.bytes))goto bad;break;
  case 5:if(f.wire||f.number>UINT32_MAX||json_object_set_new(e,"code",json_integer(f.number)))goto bad;break;
  case 6:if(f.wire!=2||!setstr(e,"version",f.bytes,80))goto bad;break;
  case 7:if(f.wire||f.number>3||json_object_set_new(e,"warning",json_integer(f.number)))goto bad;break;
  case 8:if(f.wire!=2||!source_info(f.bytes,lang,sources,&complete))goto bad;break;
  }
 }
 if(rc<0||!*lang||json_object_set_new(e,"lang",json_string(lang))||!kei_entry_valid(e))goto bad;
 if(complete&&json_array_size(sources)>0&&json_object_set(e,"sources",sources))goto bad;
 json_decref(sources);return e;
bad:json_decref(sources);json_decref(e);return NULL;
}
static json_t *parse_index(const unsigned char *data,size_t len,bool include_adult,char err[256]){
 unsigned char *plain=NULL;json_t *out=NULL;const char *why="Invalid Keiyoushi protobuf index";
 if(!data||!len||len>INDEX_CAP)goto fail;
 if(len>=2&&data[0]==0x1f&&data[1]==0x8b){
  plain=malloc(INDEX_CAP);if(!plain){why="Index memory limit";goto fail;}
  z_stream z={0};z.next_in=(unsigned char*)data;z.avail_in=len;z.next_out=plain;z.avail_out=INDEX_CAP;
  if(inflateInit2(&z,15+16)!=Z_OK)goto fail;
  int rc=inflate(&z,Z_FINISH);size_t n=z.total_out;unsigned left=z.avail_in;inflateEnd(&z);
  if(rc!=Z_STREAM_END||left||!n){why="Invalid or oversized gzip index";goto fail;}
  data=plain;len=n;
 }
 Slice s={data,len},list={0};Field f;int rc;
 while((rc=next(&s,&f))>0)if(f.id==101){if(f.wire!=2||list.p)goto fail;list=f.bytes;}
 if(rc<0||!list.n)goto fail;
 out=json_array();if(!out)goto fail;unsigned count=0;
 while((rc=next(&list,&f))>0)if(f.id==1){
  if(f.wire!=2||++count>ENTRY_CAP)goto fail;
  json_t *e=entry(f.bytes);
  if(e){if(!kei_entry_visible(e,include_adult))json_decref(e);
        else if(json_array_append_new(out,e))goto fail;}
 }
 if(rc<0||!json_array_size(out))goto fail;
 free(plain);err[0]=0;return out;
fail:free(plain);json_decref(out);snprintf(err,256,"%s",why);return NULL;
}
json_t *kei_index_parse(const unsigned char *data,size_t len,char err[256]){
 return parse_index(data,len,false,err);
}
json_t *kei_index_parse_all(const unsigned char *data,size_t len,char err[256]){
 return parse_index(data,len,true,err);
}
static json_t *fetch_index(atomic_bool *cancel,bool include_adult,char err[256]){
 NetBudget budget={cancel,net_now()+20000,0,0};Response r={0};char msg[160];
 if(net_request(&budget,KEI_INDEX_URL,"GET",NULL,0,NULL,0,&r,msg)){snprintf(err,256,"%s",msg);return NULL;}
 json_t *out=NULL;if(r.status==200)out=parse_index(r.data,r.len,include_adult,err);else snprintf(err,256,"Keiyoushi HTTP %ld",r.status);
 net_free(&r);return out;
}

json_t *kei_index_fetch(atomic_bool *cancel,char err[256]){return fetch_index(cancel,false,err);}
json_t *kei_index_fetch_all(atomic_bool *cancel,char err[256]){return fetch_index(cancel,true,err);}
