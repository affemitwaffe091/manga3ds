#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <stdbool.h>
#include <sys/stat.h>
#include "runtime.h"
#include "image.h"
#include "viewport.h"
u32 __stacksize__=1024*1024;
static FILE *logfile;
static void record(const char *s){if(logfile){fprintf(logfile,"%s\n",s);fflush(logfile);}printf("%s\n",s);}
int main(void){
 gfxInitDefault();gfxSet3D(false);gfxSetDoubleBuffering(GFX_TOP,false);consoleInit(GFX_BOTTOM,NULL);
 mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/manga3ds",0777);
 logfile=fopen("sdmc:/3ds/manga3ds/hardware-probe.log","w");
 bool newer=false;APT_CheckNew3DS(&newer);
 record(newer?"Manga3DS hardware probe: N3DS":"Manga3DS hardware probe: O3DS");
 FILE *t=fopen("sdmc:/3ds/manga3ds/runtime-trace.log","w");if(t)fclose(t);
 int rc=1;bool rom=false,soc=false,net=false;void *sock=NULL;Runtime *r=NULL;char *json=NULL,err[256]="";unsigned char *image=NULL;size_t n=0;MangaImage decoded={0};
 rom=R_SUCCEEDED(romfsInit());sock=memalign(0x1000,0x100000);soc=sock&&R_SUCCEEDED(socInit(sock,0x100000));net=rom&&soc&&!net_init("romfs:/ca-bundle");
 if(!net){record("FAIL: network init");goto done;}
 record("TLS and socket initialization OK");
 const char *bundle=runtime_fixture_bundle(&n);
 r=runtime_open(newer,bundle,n,runtime_fixture_meta(),err);
 if(!r)goto fail;
 record("QuickJS and original bundle OK");
 if(runtime_catalog(r,"popular",1,"",&json,err))goto fail;
 free(json);json=NULL;record("Catalogue OK");
 if(runtime_list(r,false,1,&json,err))goto fail;
 free(json);json=NULL;record("Chapters OK");
 if(runtime_list(r,true,0,&json,err))goto fail;
 free(json);json=NULL;record("Pages OK");
 if(runtime_image(r,0,&image,&n,err))goto fail;
 snprintf(err,sizeof err,"Image fetched: %zu bytes",n);record(err);
 char decodeErr[128];if(manga_image_decode(image,n,manga_image_limit(newer),&decoded,decodeErr)){snprintf(err,sizeof err,"%s",decodeErr);goto fail;}
 snprintf(err,sizeof err,"Decoded: %ux%u",decoded.w,decoded.h);record(err);
 rc=0;record("PASS: live manga image");
 goto done;
fail:record(err);record("FAIL: live workflow");
done:
 free(json);free(image);runtime_close(r);if(net)net_exit();if(soc)socExit();free(sock);if(rom)romfsExit();
 record("START: exit | X/Y: zoom");
 MangaView view={100,0,0,0};bool dirty=true;
 while(aptMainLoop()){
  hidScanInput();u32 down=hidKeysDown(),held=hidKeysHeld();if(down&KEY_START)break;
  if(down&KEY_X){if(view.zoom<800)view.zoom+=50;dirty=true;}if(down&KEY_Y){if(view.zoom>100)view.zoom-=50;dirty=true;}
  if(held&KEY_UP){view.pan_y-=8;dirty=true;}if(held&KEY_DOWN){view.pan_y+=8;dirty=true;}if(held&KEY_LEFT){view.pan_x-=8;dirty=true;}if(held&KEY_RIGHT){view.pan_x+=8;dirty=true;}
  if(dirty&&decoded.rgb){u16 a,b;u8 *fb=gfxGetFramebuffer(GFX_TOP,GFX_LEFT,&a,&b);unsigned w=a==240?b:a,h=a==240?a:b;manga_view_render(&decoded,&view,fb,w,h,1);dirty=false;}
  gfxFlushBuffers();gspWaitForVBlank();
 }
 manga_image_free(&decoded);record("Clean exit");if(logfile)fclose(logfile);gfxExit();return rc;
}
