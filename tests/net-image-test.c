#include "../src/net.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
int main(int argc,char **argv){
 if(argc!=2)return 2;
 if(net_init(NULL))return 2;
 atomic_bool cancel=false;CURL *connection=NULL;CURLM *pool=NULL;
 Response a={0},b={0};char err[160];int rc=1;
 NetBudget first={&cancel,net_now()+75000,0,0,&connection};
 if(net_request(&first,argv[1],"GET",NULL,0,NULL,0,&a,err)){
  fprintf(stderr,"ordinary GET failed: %s\n",err);goto done;
 }
 NetBudget second={&cancel,net_now()+75000,0,0,&connection};
 if(net_image_request(&second,&pool,argv[1],NULL,0,&b,err)){
  fprintf(stderr,"image GET failed: %s\n",err);goto done;
 }
 if(a.status!=200||b.status!=200||!a.len||a.len!=b.len||memcmp(a.data,b.data,a.len)){
  fprintf(stderr,"image representations differ\n");goto done;
 }
 printf("Image transfer equality PASS: %zu bytes, %u requests, range pool %s\n",b.len,second.requests,pool?"used":"not needed");
 net_free(&b);atomic_store(&cancel,true);
 second=(NetBudget){&cancel,net_now()+75000,0,0,&connection};
 if(!net_image_request(&second,&pool,argv[1],NULL,0,&b,err)){
  fprintf(stderr,"cancelled image request succeeded\n");goto done;
 }
 puts("Image cancellation PASS");rc=0;
done:net_free(&a);net_free(&b);if(connection)curl_easy_cleanup(connection);if(pool)curl_multi_cleanup(pool);net_exit();return rc;
}
