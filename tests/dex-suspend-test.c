#include "../src/dex_aot.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc,char **argv){
 if(argc!=2)return 2;
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;
 if(fseek(f,0,SEEK_END))return 2;
 long size=ftell(f);rewind(f);
 if(size<=0||size>4*1024*1024)return 2;
 void *image=malloc(size);
 if(!image||fread(image,1,size,f)!=(size_t)size)return 2;
 fclose(f);
 DexSuspendPoint point={"Laotfixture/Endpoint;","read"};
 char *js,err[256];
 int rc=dex_aot_compile_resumable(image,size,"Laotfixture/SuspendFixtureKt;","twoReads",
     "(Laotfixture/Endpoint;Lkotlin/coroutines/Continuation;)Ljava/lang/Object;",&point,&js,err);
 if(rc){fprintf(stderr,"%s\n",err);return 1;}
 printf("const run=%s;\n",js);free(js);
 puts("const token={};const a=run(token);if(a.done||a.receiver!==token)throw Error('first suspend');"
      "const b=a.resume('longer');if(b.done||b.receiver!==token)throw Error('second suspend');"
      "const c=b.resume('end');if(!c.done||c.value!=='longer')throw Error('lost local');"
      "let twice=false;try{a.resume('again')}catch{twice=true}if(!twice)throw Error('repeated resume');"
      "let failed=false;const cause=Error('failed');try{run(token).fail(cause)}catch(e){failed=e===cause}"
      "if(!failed)throw Error('lost failure');console.log('Kotlin suspension tests PASS');");
 if(dex_aot_compile_resumable(image,size,"Laotfixture/SuspendFixtureKt;","nested",
     "(Laotfixture/Endpoint;Lkotlin/coroutines/Continuation;)Ljava/lang/Object;",&point,&js,err)){
  fprintf(stderr,"nested: %s\n",err);free(image);return 1;
 }
 printf("const nested=%s;\n",js);free(js);
 puts("const nestedResult=nested(token).resume('').resume('').resume('third');"
      "if(!nestedResult.done||nestedResult.value!=='third')throw Error('parent continuation');");
 if(dex_aot_compile_resumable(image,size,"Laotfixture/SuspendFixtureKt;","immediate",
     "(Laotfixture/Endpoint;ZLkotlin/coroutines/Continuation;)Ljava/lang/Object;",&point,&js,err)){
  fprintf(stderr,"immediate: %s\n",err);free(image);return 1;
 }
 printf("const immediate=%s;\n",js);free(js);free(image);
 puts("const fast=immediate(token,1);if(!fast.done||fast.value!=='cached')throw Error('fast path');"
      "const tail=immediate(token,0).resume('tail');if(!tail.done||tail.value!=='tail')throw Error('tail suspend');");
 return 0;
}
