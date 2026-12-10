#include "web_sources.h"
#include "net.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
static const char *str(json_t *o,const char *k){return json_string_value(json_object_get(o,k));}
static int id_ok(const char *id){
 if(!id||!*id||strlen(id)>40)return 0;
 for(;*id;id++)if(!((*id>='a'&&*id<='z')||(*id>='0'&&*id<='9')||*id=='-'||*id=='_'))return 0;
 return 1;
}
static int path(char out[512],const char *dir,const char *id,const char *ext){
 int n=snprintf(out,512,"%s/%s%s",dir,id,ext);return n<0||n>=512?-1:0;
}
static char *read_text(const char *p,size_t cap,size_t *n){
 *n=0;FILE *f=fopen(p,"rb");if(!f)return NULL;
 if(fseek(f,0,SEEK_END)){fclose(f);return NULL;}
 long z=ftell(f);if(z<=0||(size_t)z>cap||fseek(f,0,SEEK_SET)){fclose(f);return NULL;}
 char *s=malloc((size_t)z+1);
 if(!s||fread(s,1,z,f)!=(size_t)z||memchr(s,0,z)){free(s);fclose(f);return NULL;}
 fclose(f);s[z]=0;*n=z;return s;
}
static int valid(json_t *m){
 const char *id=str(m,"id"),*name=str(m,"name"),*base=str(m,"baseUrl");
 return id_ok(id)&&name&&*name&&strlen(name)<=128&&base&&net_valid_url(base)&&
   json_integer_value(json_object_get(m,"abi"))==1&&json_is_true(json_object_get(m,"enabled"));
}
json_t *web_sources_list(const char *sd,const char *rom,bool adult,char err[256]){
 char p[512];size_t n;char *raw=NULL;json_t *out=json_array();
 if(!out)return NULL;
 struct stat st;
 if(!path(p,sd,"sources",".json")){
  if(!stat(p,&st)){raw=read_text(p,65536,&n);if(!raw){snprintf(err,256,"Unreadable SD source manifest");return out;}}
 }
 if(!raw&&!path(p,rom,"sources",".json"))raw=read_text(p,65536,&n);
 if(!raw){snprintf(err,256,"No web source manifest");return out;}
 json_error_t je;json_t *root=json_loadb(raw,n,JSON_REJECT_DUPLICATES,&je);free(raw);
 if(!json_is_array(root)||json_array_size(root)>64){snprintf(err,256,"Invalid web source manifest");json_decref(root);return out;}
 size_t i,j;json_t *m,*old;
 json_array_foreach(root,i,m){
  if(!valid(m)||(!adult&&json_is_true(json_object_get(m,"adult"))))continue;
  int dup=0;json_array_foreach(out,j,old)if(!strcmp(str(m,"id"),str(old,"id")))dup=1;
  if(!dup)json_array_append(out,m);
 }
 json_decref(root);err[0]=0;return out;
}
int web_source_load(json_t *m,const char *sd,const char *rom,char **code,size_t *len,char err[256]){
 *code=NULL;*len=0;char p[512];if(!valid(m)){snprintf(err,256,"Invalid web source");return -1;}
 const char *state=str(m,"status");
 if(state&&!strcmp(state,"blocked")){snprintf(err,256,"Source unavailable: %s",str(m,"id"));return -1;}
 const char *id=str(m,"id");
 struct stat st;
 if(!path(p,sd,id,".js")&&!stat(p,&st)){
  *code=read_text(p,256*1024,len);
  if(!*code){snprintf(err,256,"Unreadable SD adapter: %s.js",id);return -1;}
 }
 if(!*code&&!path(p,rom,id,".js"))*code=read_text(p,256*1024,len);
 if(!*code){snprintf(err,256,"Missing local adapter: %s.js",id);return -1;}
 return 0;
}
