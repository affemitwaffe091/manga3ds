#include "../src/runtime.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void){
 AotRuntime *r=NULL;char err[256],*out=NULL;atomic_bool cancel=false;
 const char *fn="(function(n){let state=0;return {n:n, state:++state}})";
 const char *fn2="(function(n){return {n:n+1}})";
 assert(!runtime_aot_call(&r,0,fn,"3",true,NULL,&cancel,&out,err));
 assert(!strcmp(out,"{\"n\":3,\"state\":1}"));free(out);
 for(unsigned i=0;i<20;i++){
  assert(!runtime_aot_call(&r,0,fn,"4",true,NULL,&cancel,&out,err));
  assert(!strcmp(out,"{\"n\":4,\"state\":1}"));free(out);
  assert(!runtime_aot_call(&r,1,fn2,"4",true,NULL,&cancel,&out,err));
  assert(!strcmp(out,"{\"n\":5}"));free(out);
 }
 atomic_store(&cancel,true);
 assert(runtime_aot_call(&r,0,fn,"4",true,NULL,&cancel,&out,err)&&!out);
 atomic_store(&cancel,false);
 assert(runtime_aot_call(&r,2,"(function(){throw Error('test')})","0",true,NULL,&cancel,&out,err)&&!r&&!out);
 assert(!runtime_aot_call(&r,0,fn,"8",true,NULL,&cancel,&out,err));
 assert(!strcmp(out,"{\"n\":8,\"state\":1}"));free(out);runtime_aot_close(r);r=NULL;
 enum {N=30};uint64_t t=net_now();
 for(int i=0;i<N;i++){assert(!runtime_eval_aot("JSON.stringify((function(n){return n+1})(1))",strlen("JSON.stringify((function(n){return n+1})(1))"),true,NULL,&out,err));free(out);}
 uint64_t cold=net_now()-t;t=net_now();
 for(int i=0;i<N;i++){assert(!runtime_aot_call(&r,0,fn2,"1",true,NULL,NULL,&out,err));free(out);}
 uint64_t warm=net_now()-t;runtime_aot_close(r);
 printf("Reuse, fresh method state, multiple slots, cancellation and reset PASS\n%d cold calls: %llu ms; %d reusable calls: %llu ms\n",N,(unsigned long long)cold,N,(unsigned long long)warm);
 return 0;
}
