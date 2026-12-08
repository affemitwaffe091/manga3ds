#include "../src/dex_aot.h"
#include "../src/kei_apk.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void *readall(const char *p,size_t *n){
 FILE *f=fopen(p,"rb");if(!f)return NULL;fseek(f,0,SEEK_END);long z=ftell(f);rewind(f);
 if(z<=0||z>8*1024*1024){fclose(f);return NULL;}
 void *b=malloc(z);if(!b||fread(b,1,z,f)!=(size_t)z){free(b);fclose(f);return NULL;}fclose(f);*n=z;return b;
}
static int emit(const void *d,size_t n,const char *cls,const char *name,const char *sig,const char *args,const char *expected){
 char *js=NULL,err[256];if(dex_aot_compile(d,n,cls,name,sig,&js,err)){fprintf(stderr,"%s: %s\n",name,err);return 1;}
 printf("if((%s)(%s)!==(%s))throw Error('%s mismatch');\n",js,args,expected,name);free(js);return 0;
}
int main(int argc,char **argv){
 if(argc!=3)return 2;size_t n;void *b=readall(argv[1],&n);if(!b)return 2;
 apk_extension apk;char err[256];if(!apk_extension_open(&apk,b,n,err,sizeof err)){fprintf(stderr,"%s\n",err);free(b);return 1;}free(b);
 fprintf(stderr,"APK %s %u %s (%zu DEX bytes)\n",apk.package,apk.version_code,apk.entry_class,apk.dex_size);
 int rc=0;rc|=emit(apk.dex,apk.dex_size,apk.entry_class,"getName","()Ljava/lang/String;","null","'Pepper&Carrot'");
 rc|=emit(apk.dex,apk.dex_size,apk.entry_class,"getBaseUrl","()Ljava/lang/String;","null","'https://www.peppercarrot.com'");
 rc|=emit(apk.dex,apk.dex_size,apk.entry_class,"getSupportsLatest","()Z","null","0");
 char *js=NULL;if(!dex_aot_compile(apk.dex,apk.dex_size/2,apk.entry_class,"getName","()Ljava/lang/String;",&js,err)){free(js);rc=1;}
 if(!dex_aot_compile(apk.dex,apk.dex_size,apk.entry_class,"<init>","()V",&js,err)){free(js);rc=1;}
 apk_extension_close(&apk);
 b=readall(argv[2],&n);if(!b)return 2;
 rc|=emit(b,n,"LCalc;","arithmetic","(II)I","7,3","20");
 rc|=emit(b,n,"LCalc;","arithmetic","(II)I","-7,3","-1");
 rc|=emit(b,n,"LCalc;","wrap","(I)I","2147483647","-2147483648");
 rc|=emit(b,n,"LCalc;","string","()Ljava/lang/String;","","'quote\\\"\\n\\u00e9'");
 free(b);if(!rc)puts("console.log('DEX AOT generated JS tests PASS');");return rc;
}
