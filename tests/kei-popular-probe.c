#include "../src/kei_apk.h"
#include "../src/dex_aot.h"
#include "../src/kei_index.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void *readall(const char *p,size_t *n){
 FILE *f=fopen(p,"rb");if(!f)return NULL;fseek(f,0,SEEK_END);long z=ftell(f);rewind(f);
 if(z<1||z>8*1024*1024){fclose(f);return NULL;}
 void *b=malloc(z);if(!b||fread(b,1,z,f)!=(size_t)z){free(b);fclose(f);return NULL;}
 fclose(f);*n=(size_t)z;return b;
}
int main(int argc,char **argv){
 if(argc!=4)return 2;
 size_t n;void *b=readall(argv[1],&n);char err[256];
 json_t *index=b?kei_index_parse_all(b,n,err):NULL;free(b);
 if(!index){fprintf(stderr,"Registry unavailable\n");return 2;}
 json_t *meta=NULL,*row;size_t i;json_array_foreach(index,i,row){
  const char *pkg=json_string_value(json_object_get(row,"pkg"));
  if(pkg&&!strcmp(pkg,argv[2]))meta=row;
 }
 b=readall(argv[3],&n);apk_extension apk={0};int rc=1;
 if(!meta||!b){fprintf(stderr,"Registry/APK missing\n");goto done;}
 if(!apk_extension_open(&apk,b,n,err,sizeof err)){fprintf(stderr,"%s\n",err);goto done;}
 if(strcmp(apk.package,argv[2])||apk.version_code!=(uint32_t)json_integer_value(json_object_get(meta,"code"))){
  fprintf(stderr,"Manifest/index mismatch\n");goto done;
 }
 fprintf(stderr,"Authenticated %s version %u\n",apk.package,apk.version_code);
 DexFactoryVariant *variants=calloc(DEX_FACTORY_MAX,sizeof *variants);size_t count=0;
 if(!variants)goto done;
 int factory=!dex_aot_factory_variants(apk.dex,apk.dex_size,apk.entry_class,variants,&count,err);
 if(!factory){count=1;fprintf(stderr,"Factory discovery: %s\n",err);}
 const char *getters[]={"getName","getLang","getBaseUrl","getSupportsLatest"};
 for(size_t k=0;k<count;k++){
  printf("{const values={};\n");
  for(unsigned j=0;j<4;j++){
   char *js=NULL;DexAotOptions opts={.stateless_receiver=1};
   int bad=factory?dex_aot_factory_getter(apk.dex,apk.dex_size,apk.entry_class,k,getters[j],&js,err):
     dex_aot_compile_ex(apk.dex,apk.dex_size,apk.entry_class,getters[j],j==3?"()Z":"()Ljava/lang/String;",&opts,&js,err);
   if(bad){fprintf(stderr,"variant %zu %s: %s\n",k,getters[j],err);continue;}
   printf("try{values.%s=(%s)()}catch(e){values.%sError=String(e)};\n",getters[j],js,getters[j]);free(js);
  }
  printf("console.log(JSON.stringify({variant:%zu, factory:%s,values}));}\n",k,factory?"true":"false");
 }
 free(variants);rc=0;
done:apk_extension_close(&apk);free(b);json_decref(index);return rc;
}
