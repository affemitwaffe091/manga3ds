#include "apk_v2.h"
#include <mbedtls/md.h>
#include <mbedtls/pk.h>
#include <string.h>

typedef struct {const uint8_t *p;size_t n;} Slice;
static uint32_t le(const uint8_t *p){
 return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}
static void put32(uint8_t *p,uint32_t v){
 for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(v>>(i*8));
}
static int take(Slice *s,size_t n,Slice *out){
 if(n>s->n)return 0;
 *out=(Slice){s->p,n};s->p+=n;s->n-=n;return 1;
}
static int prefixed(Slice *s,Slice *out){
 Slice len;return take(s,4,&len)&&take(s,le(len.p),out);
}
static int only(Slice s,Slice *out){return prefixed(&s,out)&&!s.n;}
static int rsa_sha256(Slice records,Slice *value){
 Slice r,alg;
 return only(records,&r)&&take(&r,4,&alg)&&le(alg.p)==0x103&&only(r,value);
}
static int pinned(const mbedtls_md_info_t *md,Slice s,const uint8_t pin[32]){
 uint8_t hash[32];
 return !mbedtls_md(md,s.p,s.n,hash)&&!memcmp(hash,pin,32);
}

static int verify_signer(const mbedtls_md_info_t *md,Slice block,const ApkSignerPin *pin,Slice *digest){
 Slice signers,signer,signed_data,signatures,key,signature;
 if(!only(block,&signers)||!only(signers,&signer)||!prefixed(&signer,&signed_data)||
    !prefixed(&signer,&signatures)||!only(signer,&key)||!rsa_sha256(signatures,&signature))return 0;
 Slice rest=signed_data,digests,certificates,cert,attrs;
 if(!prefixed(&rest,&digests)||!rsa_sha256(digests,digest)||digest->n!=32||
    !prefixed(&rest,&certificates)||!only(certificates,&cert)||!prefixed(&rest,&attrs)||attrs.n)return 0;
 /* apksig emits an extra reserved empty element in this signer profile. */
 if(rest.n&&(rest.n!=4||le(rest.p)))return 0;
 if(!pinned(md,cert,pin->certificate)||!pinned(md,key,pin->public_key))return 0;
 uint8_t hash[32];mbedtls_pk_context pk;mbedtls_pk_init(&pk);
 int valid=!mbedtls_md(md,signed_data.p,signed_data.n,hash)&&
     !mbedtls_pk_parse_public_key(&pk,key.p,key.n)&&mbedtls_pk_get_type(&pk)==MBEDTLS_PK_RSA&&
     !mbedtls_pk_verify(&pk,MBEDTLS_MD_SHA256,hash,sizeof(hash),signature.p,signature.n);
 mbedtls_pk_free(&pk);return valid;
}

/* Android v2 hashes each region in independent 1 MiB chunks. Stream chunk
 * hashes into the outer digest to keep memory independent of archive size. */
static int verify_content(const mbedtls_md_info_t *md,const Slice regions[3],Slice digest){
 const size_t chunk=1u<<20;
 unsigned chunks=0;
 for(unsigned i=0;i<3;i++)chunks+=(unsigned)((regions[i].n+chunk-1)/chunk);
 uint8_t prefix[5]={0x5a},hash[32];put32(prefix+1,chunks);
 mbedtls_md_context_t inner,outer;mbedtls_md_init(&inner);mbedtls_md_init(&outer);
 int valid=0;
 if(mbedtls_md_setup(&inner,md,0)||mbedtls_md_setup(&outer,md,0)||mbedtls_md_starts(&outer)||
    mbedtls_md_update(&outer,prefix,sizeof(prefix)))goto done;
 prefix[0]=0xa5;
 for(unsigned i=0;i<3;i++){
  Slice s=regions[i];
  while(s.n){
   size_t n=s.n<chunk?s.n:chunk;put32(prefix+1,(unsigned)n);
   if(mbedtls_md_starts(&inner)||mbedtls_md_update(&inner,prefix,sizeof(prefix))||
      mbedtls_md_update(&inner,s.p,n)||mbedtls_md_finish(&inner,hash)||
      mbedtls_md_update(&outer,hash,sizeof(hash)))goto done;
   s.p+=n;s.n-=n;
  }
 }
 valid=!mbedtls_md_finish(&outer,hash)&&!memcmp(hash,digest.p,32);
done:mbedtls_md_free(&inner);mbedtls_md_free(&outer);return valid;
}

int apk_v2_verify(const uint8_t *apk,size_t size,const ApkSignerPin *pin,size_t *signed_end){
 if(!apk||!pin||!signed_end||size<54||size>8u*1024u*1024u)return 0;
 const uint8_t *end=apk+size-22;
 if(le(end)!=0x06054b50||le(end+4)||end[20]||end[21])return 0;
 size_t directory=le(end+16),length=le(end+12);
 if(directory<32||directory>size-22||length!=size-22-directory)return 0;
 const uint8_t *footer=apk+directory-24;
 if(memcmp(footer+8,"APK Sig Block 42",16)||le(footer+4))return 0;
 size_t bytes=le(footer);
 if(bytes<24||bytes>directory-8)return 0;
 size_t start=directory-8-bytes;
 if(memcmp(apk+start,footer,8))return 0;
 Slice pairs={apk+start+8,bytes-24},v2={0};
 while(pairs.n){
  Slice len,pair,id;
  if(!take(&pairs,8,&len)||le(len.p+4)||!take(&pairs,le(len.p),&pair)||!take(&pair,4,&id))return 0;
  if(le(id.p)==0x7109871a){if(v2.p)return 0;v2=pair;}
 }
 const mbedtls_md_info_t *md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
 Slice digest;
 if(!md||!v2.p||!verify_signer(md,v2,pin,&digest))return 0;
 uint8_t patched[22];memcpy(patched,end,sizeof(patched));put32(patched+16,(unsigned)start);
 const Slice regions[]={{apk,start},{apk+directory,length},{patched,sizeof(patched)}};
 if(!verify_content(md,regions,digest))return 0;
 *signed_end=start;return 1;
}
