#include "../src/runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void){
 char err[256]="";char *json=NULL;size_t n=0;unsigned char *image=NULL;int rc=1;
 if(net_init(NULL))return 1;
 const char *bundle=runtime_fixture_bundle(&n);
 Runtime *r=runtime_open(false,bundle,n,runtime_fixture_meta(),err);
 if(!r)goto done;
 if(runtime_catalog(r,"popular",1,"",&json,err))goto done;
 printf("catalog: %s\n",json);if(!strstr(json,"Specials"))goto done;free(json);json=NULL;
 if(runtime_list(r,false,1,&json,err))goto done;
 printf("chapters: %s\n",json);free(json);json=NULL;
 if(runtime_list(r,true,0,&json,err))goto done;
 printf("pages: %.500s\n",json);free(json);json=NULL;
 if(runtime_image(r,0,&image,&n,err))goto done;
 printf("image bytes: %zu\n",n);
 if(n<100||(!(image[0]==0xff&&image[1]==0xd8)&&!(image[0]==0x89&&image[1]==0x50)&&!(image[0]=='R'&&image[1]=='I'))){snprintf(err,sizeof err,"unexpected image");goto done;}
 rc=0;puts("PASS: live creator-published source, original extension");
done:if(rc)fprintf(stderr,"FAIL: %s\n",err);free(json);free(image);runtime_close(r);net_exit();return rc;
}
