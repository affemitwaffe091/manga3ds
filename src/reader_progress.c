#include "reader_progress.h"
#include <mbedtls/md.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#define MAGIC 0x4d335250u
typedef struct {uint32_t magic,seq,total,page,check;} Record;
static uint32_t checksum(const Record *r){return r->magic^(r->seq*0x9e3779b9u)^(r->total*0x85ebca6bu)^(r->page*0xc2b2ae35u)^0x61ce87f9u;}
int reader_progress_key(const char *source,const char *title,const char *chapter,char key[65]){
 if(!source||!*source||!title||!*title||!chapter||!*chapter||!key)return -1;
 const mbedtls_md_info_t *md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
 mbedtls_md_context_t ctx;mbedtls_md_init(&ctx);unsigned char hash[32];int rc=-1;
 if(!md||mbedtls_md_setup(&ctx,md,0)||mbedtls_md_starts(&ctx))goto done;
 const char *fields[]={source,title,chapter};
 for(unsigned i=0;i<3;i++){size_t n=strlen(fields[i]);if(n>4096||mbedtls_md_update(&ctx,(const unsigned char*)fields[i],n+1))goto done;}
 if(mbedtls_md_finish(&ctx,hash))goto done;
 for(unsigned i=0;i<32;i++)snprintf(key+i*2,3,"%02x",hash[i]);rc=0;
done:mbedtls_md_free(&ctx);return rc;
}
static int path(char out[512],const char *dir,const char *key,unsigned slot){
 if(!dir||!key||strlen(key)!=64||strspn(key,"0123456789abcdef")!=64)return -1;
 int n=snprintf(out,512,"%s/%s.%u",dir,key,slot);return n<0||n>=512?-1:0;
}
static int read_slot(const char *dir,const char *key,unsigned slot,Record *r){
 char p[512];if(path(p,dir,key,slot))return -1;
 FILE *f=fopen(p,"rb");if(!f)return -1;
 int ok=fread(r,1,sizeof *r,f)==sizeof *r&&fgetc(f)==EOF&&!ferror(f);
 fclose(f);
 return ok&&r->magic==MAGIC&&r->seq&&r->total&&r->total<=1000&&r->page<r->total&&r->check==checksum(r)?0:-1;
}
static int latest(const char *dir,const char *key,Record *r,unsigned *slot){
 Record a,b;int va=read_slot(dir,key,0,&a)==0,vb=read_slot(dir,key,1,&b)==0;
 if(!va&&!vb)return -1;
 if(va&&(!vb||(int32_t)(a.seq-b.seq)>0)){*r=a;*slot=0;}else{*r=b;*slot=1;}
 return 0;
}
int reader_progress_load(const char *dir,const char *key,unsigned total,unsigned *page){
 Record r;unsigned slot;
 if(!page||latest(dir,key,&r,&slot)||r.total!=total)return -1;
 *page=r.page;return 0;
}
int reader_progress_save(const char *dir,const char *key,unsigned total,unsigned page){
 if(!total||total>1000||page>=total)return -1;
 Record old={0};unsigned slot=1;
 if(!latest(dir,key,&old,&slot)&&old.total==total&&old.page==page)return 0;
 char p[512];if(path(p,dir,key,1-slot))return -1;
 mkdir(dir,0777);
 Record r={MAGIC,old.seq+1,total,page,0};if(!r.seq)r.seq=1;r.check=checksum(&r);
 FILE *f=fopen(p,"wb");if(!f)return -1;
 int ok=fwrite(&r,1,sizeof r,f)==sizeof r&&fflush(f)==0;int closed=fclose(f);
 return ok&&!closed?0:-1;
}
