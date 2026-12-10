#include "web_sources.h"
#include "net.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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
static bool valid(json_t *m){
 const char *id=str(m,"id"),*name=str(m,"name"),*base=str(m,"baseUrl");
 return id_ok(id)&&name&&*name&&strlen(name)<=128&&base&&net_valid_url(base)&&
   json_integer_value(json_object_get(m,"abi"))==1&&json_is_boolean(json_object_get(m,"enabled"));
}

static json_t *read_manifest(const char *dir){
 char p[512];size_t n;
 if(path(p,dir,"sources",".json"))return NULL;
 char *raw=read_text(p,65536,&n);
 if(!raw)return NULL;
 json_t *manifest=json_loadb(raw,n,JSON_REJECT_DUPLICATES,NULL);
 free(raw);
 if(!json_is_array(manifest)||json_array_size(manifest)>64){
  json_decref(manifest);
  return NULL;
 }
 return manifest;
}

json_t *web_sources_list(const char *sd,const char *rom,char err[256]){
 err[0]=0;
 json_t *sources=read_manifest(rom);
 if(!sources){
  snprintf(err,256,"Bundled source manifest unavailable");
  return NULL;
 }
 size_t i;
 json_t *source;
 json_array_foreach(sources,i,source){
  if(!valid(source)){
   snprintf(err,256,"Invalid bundled source entry");
   json_decref(sources);
   return NULL;
  }
 }

 char p[512];
 struct stat st;
 if(path(p,sd,"sources",".json")||stat(p,&st))return sources;
 json_t *overrides=read_manifest(sd);
 if(!overrides){
  snprintf(err,256,"SD source manifest unreadable. Using defaults.");
  return sources;
 }

 // The bundled manifest owns the list and its age flags. Existing SD
 // manifests can still replace the adapter configuration for a matching ID.
 json_array_foreach(sources,i,source){
  size_t j;
  json_t *override;
  json_array_foreach(overrides,j,override){
   if(!valid(override)||strcmp(str(source,"id"),str(override,"id")))continue;
   json_object_set(source,"enabled",json_object_get(override,"enabled"));
   const char *keys[]={"baseUrl","lang","status","detail"};
   for(size_t k=0;k<sizeof(keys)/sizeof(*keys);k++){
    json_t *value=json_object_get(override,keys[k]);
    if(json_is_string(value))json_object_set(source,keys[k],value);
   }
   if(json_is_true(json_object_get(override,"adult")))json_object_set_new(source,"adult",json_true());
   break;
  }
 }
 json_decref(overrides);
 return sources;
}

const char *web_source_unavailable(json_t *m,bool adult){
 if(!valid(m))return "Invalid web source";
 if(!json_is_true(json_object_get(m,"enabled")))return "Disabled in SD source settings";
 if(!adult&&json_is_true(json_object_get(m,"adult")))return "18+ source locked. Press Y for settings.";
 const char *state=str(m,"status");
 if(state&&!strcmp(state,"blocked")){
  const char *detail=str(m,"detail");
  return detail&&*detail?detail:"Source unavailable";
 }
 return NULL;
}

int web_source_load(json_t *m,const char *sd,const char *rom,bool adult,char **code,size_t *len,char err[256]){
 *code=NULL;*len=0;char p[512];
 const char *unavailable=web_source_unavailable(m,adult);
 if(unavailable){snprintf(err,256,"%s",unavailable);return -1;}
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
