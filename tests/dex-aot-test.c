#include "../src/dex_aot.h"
#include "../src/kei_apk.h"
#include "../src/kei_bindings.h"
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
 if(argc!=3&&argc!=4)return 2;size_t n;void *b=readall(argv[1],&n);if(!b)return 2;
 /* Mutate three authenticated regions and the signing-block footer.
  * Each archive must fail at the signer gate, before ZIP extraction. */
 unsigned char *raw=b;
 if(n<54)return 2;
 size_t directory=raw[n-6]|(uint32_t)raw[n-5]<<8|(uint32_t)raw[n-4]<<16|(uint32_t)raw[n-3]<<24;
 if(directory<32||directory>=n-22)return 2;
 const size_t changed[]={17,directory,directory-1,n-14};
 for(unsigned i=0;i<sizeof(changed)/sizeof(*changed);i++){
  apk_extension rejected;char reason[256];
  raw[changed[i]]^=1;
  if(apk_extension_open(&rejected,b,n,reason,sizeof(reason))||!strstr(reason,"signer"))return 1;
  raw[changed[i]]^=1;
 }
 apk_extension apk;char err[256];if(!apk_extension_open(&apk,b,n,err,sizeof err)){fprintf(stderr,"%s\n",err);free(b);return 1;}free(b);
 fprintf(stderr,"APK %s %u %s (%zu DEX bytes)\n",apk.package,apk.version_code,apk.entry_class,apk.dex_size);
 int rc=0;rc|=emit(apk.dex,apk.dex_size,apk.entry_class,"getName","()Ljava/lang/String;","null","'Pepper&Carrot'");
 rc|=emit(apk.dex,apk.dex_size,apk.entry_class,"getBaseUrl","()Ljava/lang/String;","null","'https://www.peppercarrot.com'");
 rc|=emit(apk.dex,apk.dex_size,apk.entry_class,"getSupportsLatest","()Z","null","0");
 rc|=emit(apk.dex,apk.dex_size,apk.entry_class,"getId","()J","null","279282683217001983n");
 char *js=NULL;if(!dex_aot_compile(apk.dex,apk.dex_size/2,apk.entry_class,"getName","()Ljava/lang/String;",&js,err)){free(js);rc=1;}
 if(!dex_aot_compile(apk.dex,apk.dex_size,apk.entry_class,"<init>","()V",&js,err)){free(js);rc=1;}
 /* Original static chapter-model conversion, including its range constructor.
  * Numeric field IDs below belong to this SHA-pinned APK fixture only. */
 if(dex_aot_compile_bound(apk.dex,apk.dex_size,"Ln1;","o","(Leu/kanade/tachiyomi/source/model/SChapter;)Li1;",
       kei_chapter_properties,KEI_CHAPTER_PROPERTY_COUNT,&js,err)){fprintf(stderr,"chapter model: %s\n",err);rc=1;}
 else{
  printf("{const convert=%s;const memo={x:1};const model=convert({url:'/comic',name:'Chapter',chapterNumber:1.5,scanlator:null,dateUpload:4294967297n,memo});"
         "const f=model.fields;if(f[82]!=='/comic'||f[83]!=='Chapter'||f[84]!==1069547520||f[85]!==0||f[86][0]!==1||f[86][1]!==1||f[87]!==memo)throw Error('APK chapter conversion');"
         "let rejected=false;try{convert({url:'/missing'})}catch{rejected=true}if(!rejected)throw Error('incomplete chapter');}\n",js);free(js);
 }
 /* The source constructor still requires external Android services. Supply
  * a receiver with its pinned DEX lineage and no usable instance fields:
  * this checks the method in isolation, including the APK's base URL override. */
 if(dex_aot_compile_bound(apk.dex,apk.dex_size,apk.entry_class,"getChapterUrl",
       "(Leu/kanade/tachiyomi/source/model/SChapter;)Ljava/lang/String;",
       kei_chapter_properties,KEI_CHAPTER_PROPERTY_COUNT,&js,err)){fprintf(stderr,"chapter URL: %s\n",err);rc=1;}
 else{
  printf("{const url=%s;const chapter={url:'/en/chapter01',name:'One',chapterNumber:1,scanlator:null,dateUpload:0n,memo:{}};"
         "if(url({types:[119,45],fields:{}},chapter)!=='https://www.peppercarrot.com/en/chapter01')throw Error('original getChapterUrl');}\n",js);free(js);
 }
 apk_extension_close(&apk);
 if(argc==4){
  b=readall(argv[3],&n);if(!b)return 2;
  if(!apk_extension_open(&apk,b,n,err,sizeof(err))){fprintf(stderr,"second APK: %s\n",err);free(b);return 1;}
  fprintf(stderr,"Verified second APK %s version %u\n",apk.package,apk.version_code);
  apk_extension_close(&apk);free(b);
 }
 b=readall(argv[2],&n);if(!b)return 2;
 rc|=emit(b,n,"LCalc;","arithmetic","(II)I","7,3","20");
 rc|=emit(b,n,"LCalc;","arithmetic","(II)I","-7,3","-1");
 rc|=emit(b,n,"LCalc;","wrap","(I)I","2147483647","-2147483648");
 rc|=emit(b,n,"LCalc;","string","()Ljava/lang/String;","","'quote\\\"\\n\\u00e9'");
 rc|=emit(b,n,"LCalc;","textScore","(Ljava/lang/String;I)I","'a\\uD83D\\uDE00',2","56835");
 rc|=emit(b,n,"LCalc;","floatMath","(FF)F","4.5,2","1.25");
 rc|=emit(b,n,"LCalc;","floatAdd","(FF)F","16777216,1","16777216");
 rc|=emit(b,n,"LCalc;","stringHash","(Ljava/lang/String;)I","'abc'","96354");
 rc|=emit(b,n,"LCalc;","stringHash","(Ljava/lang/String;)I","'\\uD83D\\uDE00'","1772899");
 rc|=emit(b,n,"LCalc;","stringEquals","(Ljava/lang/String;Ljava/lang/Object;)Z","'hello','hello'","1");
 rc|=emit(b,n,"LCalc;","stringEquals","(Ljava/lang/String;Ljava/lang/Object;)Z","'hello',null","0");
 rc|=emit(b,n,"LCalc;","mixed","(JIJ)J","9223372036854775807n,68,1n","-576460752303423489n");
 rc|=emit(b,n,"LCalc;","compare","(JJ)I","4294967295n,1n","1");
 rc|=emit(b,n,"LCalc;","compare","(JJ)I","-4294967296n,1n","-1");
 rc|=emit(b,n,"LCalc;","quotient","(JJ)J","-9223372036854775808n,-1n","-9223372036854775808n");
 rc|=emit(b,n,"LCalc;","narrow","(I)I","65535","65533");
 rc|=emit(b,n,"LCalc;","dense","(I)I","-2","18");
 rc|=emit(b,n,"LCalc;","dense","(I)I","0","-5");
 rc|=emit(b,n,"LCalc;","dense","(I)I","2","23");
 rc|=emit(b,n,"LCalc;","sparse","(I)I","-100000","3");
 rc|=emit(b,n,"LCalc;","sparse","(I)I","2000000","9");
 rc|=emit(b,n,"LCalc;","sparse","(I)I","0","5");
 rc|=emit(b,n,"LCalc;","model","(I)I","4","18");
 rc|=emit(b,n,"LCalc;","model","(I)I","-4","-4");
 rc|=emit(b,n,"LCalc;","recursive","(I)I","6","720");
 if(!dex_aot_compile(b,n,"LCalc;","unsupportedInit","()I",&js,err)){free(js);rc=1;}
 /* Ignoring failure would let charAt return NaN or coerce a null receiver. */
 if(dex_aot_compile(b,n,"LCalc;","textScore","(Ljava/lang/String;I)I",&js,err))rc=1;
 else{
  printf("{const score=%s;for(const [s,i] of [[null,0],['',0],['x',-1],['x',1]]){let failed=false;try{score(s,i)}catch{failed=true}if(!failed)throw Error('String bounds');}}\n",js);free(js);
 }
 rc|=emit(b,n,"LCalc;","staticInit","()I","","1213");
 rc|=emit(b,n,"LCalc;","arrayRoundTrip","(I)I","4","46");
 rc|=emit(b,n,"LCalc;","arrayCall","(I)I","3","7");
 rc|=emit(b,n,"LCalc;","stringArray","(I)I","2","5");
 rc|=emit(b,n,"LCalc;","arrayCast","()I","","1");
 if(dex_aot_compile(b,n,"LCalc;","arrayRoundTrip","(I)I",&js,err))rc=1;
 else{
  printf("{const f=%s;for(const n of [0,-1,20000]){let failed=false;try{f(n)}catch{failed=true}if(!failed)throw Error('Array bounds');}}\n",js);free(js);
 }
 DexAotOptions stateless={.stateless_receiver=1};
 if(dex_aot_compile_ex(b,n,"LCalc$ConcreteSource;","pure","()I",&stateless,&js,err))rc=1;
 else{printf("if((%s)()!==123)throw Error('Inherited entry');\n",js);free(js);}
 if(dex_aot_compile_ex(b,n,"LCalc$ConcreteSource;","readState","()I",&stateless,&js,err))rc=1;
 else{printf("{let failed=false;try{(%s)()}catch{failed=true}if(!failed)throw Error('Uninitialized receiver read');}\n",js);free(js);}
 rc|=emit(b,n,"LCalc;","caughtDivision","(I)I","0","71");
 rc|=emit(b,n,"LCalc;","caughtDivision","(I)I","3","8");
 rc|=emit(b,n,"LCalc;","caughtLong","(J)I","0n","72");
 rc|=emit(b,n,"LCalc;","finallyDivision","(I)I","0","7");
 rc|=emit(b,n,"LCalc;","finallyDivision","(I)I","3","9");
 rc|=emit(b,n,"LCalc;","nestedCatch","(I)I","0","23");
 free(b);if(!rc)puts("console.log('DEX AOT generated JS tests PASS');");return rc;
}
