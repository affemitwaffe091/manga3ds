#include "registry.h"
#include <mbedtls/sha256.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#include <stdbool.h>
static const char *str(json_t *o,const char *k){return json_string_value(json_object_get(o,k));}
static bool token(const char *s,size_t max,bool colon){
 if(!s||!*s||strlen(s)>max)return false;
 for(const unsigned char *p=(const unsigned char*)s;*p;p++)if(!isalnum(*p)&&*p!='.'&&*p!='_'&&*p!='-'&&(!colon||*p!=':'))return false;
 return !strstr(s,"..");
}
static const char *hashpart(json_t *e){
 const char *version=str(e,"version");if(!version||strlen(version)>80)return NULL;
 const char *p=strrchr(version,'+');if(!p||strlen(++p)!=6)return NULL;
 for(const char *q=p;*q;q++)if(!isxdigit((unsigned char)*q))return NULL;
 return p;
}
int registry_entry_valid(json_t *e){
 const char *id=str(e,"id"),*pkg=str(e,"pkg"),*name=str(e,"name"),*lang=str(e,"lang"),*base=str(e,"baseUrl"),*warning=str(e,"contentWarning"),*kind=str(e,"kind"),*bundle=str(e,"bundle");
 if(!json_is_object(e)||!token(id,100,true)||strncmp(id,"kei:",4)||!token(pkg,75,false)||!token(lang,20,false)||!name||!*name||strlen(name)>256||!base||!net_valid_url(base)||!warning||strcmp(warning,"SAFE")||(kind&&strcmp(kind,"manga"))||!bundle||!hashpart(e))return 0;
 char expected[128];snprintf(expected,sizeof expected,"%s/index.js",pkg);return !strcmp(bundle,expected);
}
json_t *registry_parse(const unsigned char *data,size_t len,char err[256]){
 if(!data||!len||len>1024*1024){snprintf(err,256,"registry size limit");return NULL;}
 json_error_t je;json_t *root=json_loadb((const char*)data,len,JSON_REJECT_DUPLICATES,&je);
 const char *format=str(root,"format");json_t *entries=json_object_get(root,"extensions");
 if(!format||strcmp(format,"mangareader-kei/1")||!json_is_array(entries)||json_array_size(entries)>3000){json_decref(root);snprintf(err,256,"invalid registry format");return NULL;}
 json_t *out=json_array();size_t i;json_t *e;json_array_foreach(entries,i,e)if(registry_entry_valid(e))json_array_append(out,e);
 json_decref(root);return out;
}
static int get(const char *url,atomic_bool *cancel,Response *r,char err[256]){
 NetBudget budget={cancel,net_now()+20000,0,0};char message[160];
 if(net_request(&budget,url,"GET",NULL,0,NULL,0,r,message)){snprintf(err,256,"%s",message);return -1;}
 if(r->status!=200){snprintf(err,256,"HTTP %ld",r->status);net_free(r);return -1;}return 0;
}
json_t *registry_fetch(atomic_bool *cancel,char err[256]){
 Response r;if(get(MANGA_REPO "index.json",cancel,&r,err))return NULL;
 json_t *out=registry_parse(r.data,r.len,err);net_free(&r);return out;
}
static int filename(const char *dir,json_t *e,char out[512]){
 if(!registry_entry_valid(e))return -1;
 const unsigned char *id=(const unsigned char*)str(e,"id");char hex[201];size_t n=strlen((const char*)id);
 for(size_t i=0;i<n;i++)snprintf(hex+i*2,3,"%02x",id[i]);
 int written=snprintf(out,512,"%s/%s.json",dir,hex);return written<0||written>=512?-1:0;
}
static int hash_ok(json_t *meta,const char *bundle,size_t len){
 const char *hash=hashpart(meta);if(!hash||!len||len>1024*1024)return 0;
 unsigned char digest[32];if(mbedtls_sha256_ret((const unsigned char*)bundle,len,digest,0))return 0;
 char h[7];snprintf(h,sizeof h,"%02x%02x%02x",digest[0],digest[1],digest[2]);return !strcasecmp(hash,h);
}
static json_t *read_record(const char *path){
 FILE *f=fopen(path,"rb");if(!f)return NULL;
 if(fseek(f,0,SEEK_END)){fclose(f);return NULL;}long n=ftell(f);if(n<=0||n>2*1024*1024||fseek(f,0,SEEK_SET)){fclose(f);return NULL;}
 json_error_t err;json_t *root=json_loadf(f,JSON_REJECT_DUPLICATES,&err);fclose(f);return root;
}
json_t *store_list(const char *dir){
 json_t *out=json_array();DIR *dp=opendir(dir);if(!dp)return out;struct dirent *entry;
 while((entry=readdir(dp))&&json_array_size(out)<100){
  const char *n=entry->d_name;size_t len=strlen(n);if(len<6||len>205||strcmp(n+len-5,".json"))continue;
  bool valid=true;for(size_t i=0;i<len-5;i++)if(!isxdigit((unsigned char)n[i]))valid=false;if(!valid)continue;
  char path[512],expected[512];if(snprintf(path,sizeof path,"%s/%s",dir,n)>=(int)sizeof path)continue;
  json_t *root=read_record(path),*m=json_object_get(root,"meta");if(registry_entry_valid(m)&&!filename(dir,m,expected)&&!strcmp(expected,path))json_array_append(out,m);json_decref(root);
 }
 closedir(dp);return out;
}
int store_install(const char *dir,json_t *meta,atomic_bool *cancel,char err[256]){
 char path[512],temp[520],url[512];if(filename(dir,meta,path)){snprintf(err,256,"invalid extension metadata");return -1;}
 snprintf(url,sizeof url,MANGA_REPO "%s",str(meta,"bundle"));
 Response r;if(get(url,cancel,&r,err))return -1;
 if(!hash_ok(meta,(const char*)r.data,r.len)){net_free(&r);snprintf(err,256,"bundle hash mismatch");return -1;}
 json_t *root=json_object(),*code=json_stringn((const char*)r.data,r.len);net_free(&r);
 if(!root||!code){json_decref(root);json_decref(code);snprintf(err,256,"invalid bundle UTF-8");return -1;}
 json_object_set(root,"meta",meta);json_object_set_new(root,"bundle",code);
 mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/manga3ds",0777);mkdir(dir,0777);
 snprintf(temp,sizeof temp,"%s.tmp",path);
 FILE *f=fopen(temp,"wb");int rc=-1;
 if(f){int ok=json_dumpf(root,f,JSON_COMPACT)==0&&fflush(f)==0;int closed=fclose(f);if(ok&&!closed&&!rename(temp,path))rc=0;}
 json_decref(root);if(rc){unlink(temp);snprintf(err,256,"cannot save extension");}return rc;
}
int store_load(const char *dir,json_t *meta,char **bundle,size_t *len,char err[256]){
 *bundle=NULL;*len=0;char path[512];if(filename(dir,meta,path)){snprintf(err,256,"invalid extension metadata");return -1;}
 json_t *root=read_record(path),*m=json_object_get(root,"meta"),*code=json_object_get(root,"bundle");
 const char *s=json_string_value(code);size_t n=json_string_length(code);
 if(!registry_entry_valid(m)||!json_equal(m,meta)||!s||!hash_ok(m,s,n)){json_decref(root);snprintf(err,256,"installed extension failed verification");return -1;}
 *bundle=malloc(n+1);if(*bundle){memcpy(*bundle,s,n);(*bundle)[n]=0;*len=n;}
 json_decref(root);if(!*bundle){snprintf(err,256,"allocation");return -1;}return 0;
}
int store_remove(const char *dir,json_t *meta){char path[512];return filename(dir,meta,path)?-1:unlink(path);}
