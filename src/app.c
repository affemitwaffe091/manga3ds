#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <malloc.h>
#include <sys/stat.h>
#include <jansson.h>
#include "runtime.h"
#include "registry.h"
#include "web_sources.h"
#include "kei_prepare.h"
#include "image.h"
#include "viewport.h"
#include "reader_gpu.h"
#include "reader_progress.h"
#include "content_preference.h"
#define CONTENT_PREF "sdmc:/3ds/manga3ds/content-opt-in"
#define PROGRESS_DIR "sdmc:/3ds/manga3ds/progress"

u32 __stacksize__=256*1024;
typedef enum {SOURCES,REGISTRY,CATALOG,CHAPTERS,PAGES,READING,KEI_RESULT,KEI_CATALOG,WEB_SOURCES} Screen;
typedef enum {FETCH_REGISTRY,INSTALL,OPEN_SOURCE,LOAD_CATALOG,LOAD_CHAPTERS,LOAD_PAGES,LOAD_IMAGE,FETCH_KEI,PREPARE_KEI,LOAD_KEI_CHAPTERS,LOAD_KEI_PAGES,LOAD_KEI_IMAGE,LOAD_KEI_FACTORY_CATALOG,OPEN_WEB_SOURCE} Action;
typedef struct {
 atomic_bool ready,done,stop,cancel;
 Action action;
 bool newer;
 unsigned index,page;
 char mode[16],query[160],error[256];
 json_t *meta,*result;
 MangaImage image;
 int rc;
} Worker;
static Worker w;
static PrintConsole lower;
static Screen screen=SOURCES;
static json_t *webSources;
static bool webReading;
static unsigned webSelection;
static json_t *installed,*registry,*catalog,*chapters,*pages;
static unsigned selected,readerPage,titleIndex,chapterIndex,sourcePage=1;
static char mode[16]="popular",query[160],filter[160],message[256];
static MangaImage current,prefetched;
static unsigned prefetchedPage,queuedPage;
static bool prefetching,prefetchAttempted,queuedTurn;
static unsigned attemptedPage;
static uint64_t pageSelectionTime;
static char sourceKey[256],titleKey[4097],chapterKey[65],chapterCredit[513];
static MangaView view={100,0,0,0};
static bool busy,dirty=true,wide,wideAllowed,keiRegistry,keiReading,gpuActive,rtl;
static json_t *keiResult;
static unsigned filtered[3000],filteredCount,registrySelection,factorySelection;
/* Deliberate persistent opt-in. Never enabled by a downloaded index. */
static bool includeAdult,contentPrompt;
static const char *str(json_t *j,const char *k){const char *s=json_string_value(json_object_get(j,k));return s?s:"";}
static json_t *items(json_t *j){return json_object_get(j,"items");}
static void replace(json_t **dest,json_t *value){json_decref(*dest);*dest=value;}
static void note(const char *s){snprintf(message,sizeof message,"%s",s?s:"");dirty=true;}
static void safe_text(char *dst,size_t cap,const char *src){
 size_t i=0;for(;*src&&i+1<cap;src++){unsigned char c=*src;if(c>=32&&c!=127)dst[i++]=c<128?(char)c:'?';}dst[i]=0;
}
static void logline(const char *s){
 FILE *f=fopen("sdmc:/3ds/manga3ds/reader.log","a");if(f){fprintf(f,"%s\n",s);fclose(f);}
}
static void worker_main(void *arg){
 Worker *job=arg;Runtime *r=NULL;KeiReader *k=NULL;KeiPreparedFactory *prepared=NULL;
 while(!atomic_load(&job->stop)){
  if(!atomic_load(&job->ready)){svcSleepThread(5000000);continue;}
  job->rc=-1;job->error[0]=0;job->result=NULL;
  char *json=NULL;uint64_t started=net_now();
  if(job->action==FETCH_KEI){
   kei_prepared_factory_close(prepared);prepared=NULL;
   runtime_close(r);r=NULL;kei_reader_close(k);k=NULL;
   job->result=kei_index_fetch_all(&job->cancel,job->error);job->rc=job->result?0:-1;
  }else if(job->action==PREPARE_KEI){
   kei_prepared_factory_close(prepared);prepared=NULL;
   runtime_close(r);r=NULL;kei_reader_close(k);k=NULL;
   job->result=kei_prepare_session_retain(job->meta,KEI_CACHE,job->newer,&k,&prepared,&job->cancel,job->error);job->rc=job->result?0:-1;
  }else if(job->action==LOAD_KEI_FACTORY_CATALOG){
   runtime_close(r);r=NULL;kei_reader_close(k);k=NULL;
   job->result=kei_prepare_factory_open(prepared,job->meta,job->index,job->newer,&k,&job->cancel,job->error);
   job->rc=job->result?0:-1;
  }else if(job->action==FETCH_REGISTRY){
   job->result=registry_fetch(&job->cancel,job->error);job->rc=job->result?0:-1;
  }else if(job->action==INSTALL){
   job->rc=store_install(MANGA_STORE,job->meta,&job->cancel,job->error);
  }else if(job->action==OPEN_SOURCE||job->action==OPEN_WEB_SOURCE){
   kei_prepared_factory_close(prepared);prepared=NULL;
   runtime_close(r);r=NULL;kei_reader_close(k);k=NULL;
   char *owned=NULL,*meta=NULL;size_t len=0;const char *code=NULL;
   if(job->meta){
    int rc=job->action==OPEN_WEB_SOURCE?web_source_load(job->meta,WEB_SOURCE_SD,WEB_SOURCE_ROM,&owned,&len,job->error):store_load(MANGA_STORE,job->meta,&owned,&len,job->error);
    if(!rc){code=owned;meta=json_dumps(job->meta,JSON_COMPACT);}
   }
   else{code=runtime_fixture_bundle(&len);meta=strdup(runtime_fixture_meta());}
   if(code&&meta&&!atomic_load(&job->cancel))r=runtime_open(job->newer,code,len,meta,job->error);
   free(owned);free(meta);
   if(r){runtime_set_cancel_flag(r,&job->cancel);job->rc=runtime_catalog(r,"popular",1,"",&json,job->error);}
  }else if(job->action==LOAD_KEI_CHAPTERS||job->action==LOAD_KEI_PAGES){
   job->result=kei_reader_list(k,job->action==LOAD_KEI_PAGES,job->meta,&job->cancel,job->error);
   job->rc=job->result?0:-1;
  }else if(job->action==LOAD_KEI_IMAGE){
   unsigned char *bytes=NULL;size_t len=0;char err[128];
   if(!kei_reader_image(k,job->meta,&job->cancel,&bytes,&len,job->error)){
    uint64_t decoded=net_now();char timing[128];
    job->rc=manga_image_decode(bytes,len,manga_image_limit(job->newer),&job->image,err);
    snprintf(timing,sizeof timing,"Image %u bytes=%zu fetch=%llu decode=%llu ms (%ux%u)",job->index+1,len,
      (unsigned long long)(decoded-started),(unsigned long long)(net_now()-decoded),job->image.w,job->image.h);logline(timing);
    if(job->rc)snprintf(job->error,sizeof job->error,"%s",err);
   }free(bytes);
  }else if(!r)snprintf(job->error,sizeof job->error,"Open a source first");
  else if(job->action==LOAD_CATALOG)job->rc=runtime_catalog(r,job->mode,job->page,job->query,&json,job->error);
  else if(job->action==LOAD_CHAPTERS||job->action==LOAD_PAGES)job->rc=runtime_list(r,job->action==LOAD_PAGES,job->index,&json,job->error);
  else if(job->action==LOAD_IMAGE){
   unsigned char *bytes=NULL;size_t len=0;char err[128];
   if(!runtime_image(r,job->index,&bytes,&len,job->error)){
    job->rc=manga_image_decode(bytes,len,manga_image_limit(job->newer),&job->image,err);
    if(job->rc)snprintf(job->error,sizeof job->error,"%s",err);
   }free(bytes);
  }
  if(json){
   json_error_t e;job->result=json_loads(json,JSON_REJECT_DUPLICATES,&e);free(json);
   if(!job->result){job->rc=-1;snprintf(job->error,sizeof job->error,"Invalid result");}
  }
  char timing[100];snprintf(timing,sizeof timing,"Action %d elapsed %llu ms rc=%d",job->action,(unsigned long long)(net_now()-started),job->rc);logline(timing);
  json_decref(job->meta);job->meta=NULL;
  atomic_store(&job->ready,false);atomic_store(&job->done,true);
 }
 runtime_close(r);kei_reader_close(k);kei_prepared_factory_close(prepared);
}
static void submit(Action a,unsigned index,json_t *meta){
 if(busy)return;
 w.action=a;w.index=index;w.page=sourcePage;w.meta=json_incref(meta);
 snprintf(w.mode,sizeof w.mode,"%s",mode);snprintf(w.query,sizeof w.query,"%s",query);
 atomic_store(&w.cancel,false);atomic_store(&w.done,false);busy=true;
 note("Loading... B cancels");atomic_store(&w.ready,true);
}
static void clear_prefetch(void){
 manga_image_free(&prefetched);prefetchAttempted=false;queuedTurn=false;
}
static void open_page(unsigned index,bool background){
 submit(keiReading?LOAD_KEI_IMAGE:LOAD_IMAGE,index,keiReading?json_array_get(items(pages),index):NULL);
 if(background){prefetching=true;prefetchAttempted=true;attemptedPage=index;note(screen==PAGES?"Preparing selected page...":"Preparing next page...");}
}
static void show_image(MangaImage *image,unsigned index){
 reader_gpu_reset();manga_image_free(&current);current=*image;memset(image,0,sizeof *image);
 readerPage=index;screen=READING;
 manga_view_start(&current,&view,wide?800:400);prefetchAttempted=false;note("");
 if(*chapterKey&&reader_progress_save(PROGRESS_DIR,chapterKey,json_array_size(items(pages)),index))logline("Reading progress save failed");
}
static void turn_page(unsigned index){
 if(prefetched.rgb&&prefetchedPage==index){if(screen!=READING)view=(MangaView){100,0,0,0,1};show_image(&prefetched,index);return;}
 manga_image_free(&prefetched);
 if(prefetching){
  if(w.index==index&&!atomic_load(&w.cancel)){prefetching=false;note("Loading... B cancels");}
  else {queuedPage=index;queuedTurn=true;atomic_store(&w.cancel,true);note("Loading selected page...");}
  return;
 }
 open_page(index,false);
}
static void maybe_prefetch(void){
 if(!w.newer||busy||(screen!=READING&&screen!=PAGES))return;
 unsigned index=screen==PAGES?selected:readerPage+1;
 if(index>=json_array_size(items(pages)))return;
 if(screen==PAGES&&net_now()-pageSelectionTime<250)return;
 if(prefetched.rgb&&prefetchedPage==index)return;
 if(prefetchAttempted&&attemptedPage==index)return;
 manga_image_free(&prefetched);open_page(index,true);
}
static void reload(void){replace(&installed,store_list(MANGA_STORE));}
static void reload_web_sources(const char *msg){
 char err[256]={0};
 replace(&webSources,web_sources_list(WEB_SOURCE_SD,WEB_SOURCE_ROM,includeAdult,err));
 selected=0;note(*err?err:msg);
}
static bool content_settings_screen(void){
 return screen==WEB_SOURCES||(screen==REGISTRY&&keiRegistry);
}
static void apply_filter(void){
 filteredCount=0;size_t i;json_t *e;
 json_array_foreach(registry,i,e)if(filteredCount<3000&&(!keiRegistry||kei_entry_visible(e,includeAdult))&&(!*filter||strcasestr(str(e,"name"),filter)||strcasestr(str(e,"lang"),filter)))filtered[filteredCount++]=i;
 selected=0;
}
static unsigned count(void){
 switch(screen){case SOURCES:return 4+json_array_size(installed);case WEB_SOURCES:return json_array_size(webSources);case REGISTRY:return filteredCount;
 case KEI_CATALOG:return json_array_size(json_object_get(json_object_get(keiResult,"catalogue"),"mangas"));
 case CATALOG:return json_array_size(items(catalog));case CHAPTERS:return json_array_size(items(chapters));case PAGES:return json_array_size(items(pages));default:return 0;}
}
static json_t *entry(unsigned i){
 switch(screen){case SOURCES:return i>=4?json_array_get(installed,i-4):NULL;case WEB_SOURCES:return json_array_get(webSources,i);
 case REGISTRY:return i<filteredCount?json_array_get(registry,filtered[i]):NULL;
 case KEI_CATALOG:return json_array_get(json_object_get(json_object_get(keiResult,"catalogue"),"mangas"),i);
 case CATALOG:return json_array_get(items(catalog),i);case CHAPTERS:return json_array_get(items(chapters),i);case PAGES:return json_array_get(items(pages),i);default:return NULL;}
}
static void draw_menu(void){
 consoleSelect(&lower);consoleClear();
 printf("Manga3DS | %s\n",w.newer?"N3DS":"O3DS");
 puts("---------------------------------------");
 const char *names[]={"Sources","Extension registry","Manga catalogue","Chapters","Pages","Reader","APK conversion probe","Converted APK catalogue","Web sources"};
 if(content_settings_screen()&&contentPrompt){
  puts("Content settings\n\nEnable 18+ web and APK sources?\nConfirm only if you meet the site's\nage requirements.\n\nA: confirm and enable\nB: keep safe-only list");
  return;
 }
 const char *summary=screen==CHAPTERS?str(chapters,"summary"):"";
 printf("%s",*summary?"Title details":names[screen]);if(screen==CATALOG)printf(" | %s %u",mode,sourcePage);puts("");
 if(screen==KEI_RESULT){
  json_t *variants=json_object_get(keiResult,"sources");
  if(json_is_array(variants)){
   unsigned n=json_array_size(variants),start=selected>9?selected-9:0;
   printf("Factory metadata: %u sources\n",n);
   for(unsigned i=start;i<n&&i<start+11;i++){
    json_t *v=json_array_get(variants,i);char name[25],lang[10];
    safe_text(name,sizeof name,str(v,"name"));safe_text(lang,sizeof lang,str(v,"lang"));
    printf("%c %-24s %s\n",i==selected?'>':' ',name,lang);
   }
   puts("\nOriginal APK metadata verified.");
   if(w.newer&&json_is_true(json_object_get(keiResult,"factoryCatalogueAvailable")))
    puts("A: open selected source");
   else puts("Catalogue/reader not ready.");
   puts("Up/Down: scroll | B: back");
   char safe[100];safe_text(safe,sizeof safe,message);if(*safe)printf("%s\n",safe);
   return;
  }
  json_t *v=json_object_get(keiResult,"values");char name[35],base[80];safe_text(name,sizeof name,str(v,"name"));safe_text(base,sizeof base,str(v,"baseUrl"));
  printf("%s\n%s\nLanguage: %s\nLatest: %s\n\nAPK metadata conversion passed.\n",name,base,str(v,"lang"),json_integer_value(json_object_get(v,"latest"))?"yes":"no");
  if(json_is_true(json_object_get(keiResult,"catalogueSupported"))){
   printf("APK catalogue: %u entries\nA: open converted catalogue\n",(unsigned)json_array_size(json_object_get(json_object_get(keiResult,"catalogue"),"mangas")));
  }else{
   char detail[110];safe_text(detail,sizeof detail,str(keiResult,"catalogueError"));
   printf("Catalogue unsupported:\n%s\n",detail);
  }
  if(json_is_true(json_object_get(keiResult,"readerSupported")))puts("Experimental reader ABI ready.");
  else if(json_is_true(json_object_get(keiResult,"catalogueSupported"))){char detail[100];safe_text(detail,sizeof detail,str(keiResult,"readerError"));printf("Read-only catalogue probe.\n%s\n",detail);}
  if(json_object_get(keiResult,"cacheWarning"))puts("Diagnostic cache not saved.");
  puts("B: back");
 }else if(screen==READING){
  printf("Page %u/%u %s %u%% %s\n",readerPage+1,(unsigned)json_array_size(items(pages)),view.fit_width?((view.rotate&1)?"Side":"Width"):"Page",view.zoom,gpuActive?"GPU":"CPU");
  if(*chapterCredit){char credit[40];safe_text(credit,sizeof credit,chapterCredit);printf("\x1b[22;0HGroup: %.31s",credit);}
  printf("\x1b[24;0H%s  L/R: page X/Y: zoom\nA: rotate SELECT: wide\nZL: fit ZR: direction B: back",rtl?"RTL":"LTR");
 }else{
  if(content_settings_screen())printf("NSFW: %s | Y: content settings\n",includeAdult?"ON":"OFF");
  unsigned n=count(),start=selected>9?selected-9:0;
  if(n)printf("%u / %u\n",selected+1,n);
  else if(*summary){
   char title[41],safe[421];
   safe_text(title,sizeof title,str(json_array_get(items(catalog),titleIndex),"name"));
   safe_text(safe,sizeof safe,summary);
   printf("%s\n\n%s\n",title,safe);
  }
  else puts("No entries");
  for(unsigned i=start;i<n&&i<start+11;i++){
   char name[34];const char *s=screen==SOURCES&&i==0?"Web sources":screen==SOURCES&&i==1?"Dark Legacy Comics (built-in)":screen==SOURCES&&i==2?"Keiyoushi APKs (experimental)":screen==SOURCES&&i==3?"Legacy Tsuyoushi registry":str(entry(i),screen==KEI_CATALOG?"title":"name");
   int warning=screen==REGISTRY&&keiRegistry?(int)json_integer_value(json_object_get(entry(i),"warning")):KEI_SAFE;
   const char *tag=warning==KEI_NSFW?"[18+] ":warning==KEI_MIXED?"[Mix] ":"";
   if(screen==WEB_SOURCES){const char *state=str(entry(i),"status");if(!strcmp(state,"blocked"))tag="[--] ";else if(!strcmp(state,"partial"))tag="[~] ";else if(!strcmp(state,"catalogue"))tag="[List] ";
    if(json_is_true(json_object_get(entry(i),"adult")))tag=!strcmp(state,"partial")?"[18+~] ":"[18+] ";
   }
   safe_text(name,sizeof name-strlen(tag),s);printf("%c %s%s\n",i==selected?'>':' ',tag,name);
  }
  if(screen==SOURCES)puts("A: open | Y: remove installed");
  else if(screen==WEB_SOURCES){
   puts("A: open | X: reload | B: back");
   if(*str(entry(selected),"detail")){char c[96];safe_text(c,sizeof c,str(entry(selected),"detail"));printf("%.90s\n",c);}
  }
  else if(screen==REGISTRY)puts(keiRegistry?"A: convert probe | X: filter | B: back":"A: install | X: filter | B: back");
  else if(screen==CATALOG)puts("A: open | X: search | Y: latest\nL/R: catalogue page");
  else if(screen==KEI_CATALOG)puts(json_is_true(json_object_get(keiResult,"readerSupported"))?"A: chapters | B: back\nOriginal APK output":"Original APK output | B: back\nRead-only catalogue probe");
  else if(*summary&&!n)puts("\nB: catalogue");
  else puts("A: open | B: back");
  if(screen==CHAPTERS&&*str(entry(selected),"credit")){char c[513];safe_text(c,sizeof c,str(entry(selected),"credit"));printf("Group: %.120s\n",c);}
  else if(screen==PAGES&&*chapterCredit){char c[513];safe_text(c,sizeof c,chapterCredit);printf("Group: %.120s\n",c);}
 }
 if(screen==READING){u16 a,b;uint8_t *fb=gfxGetFramebuffer(GFX_BOTTOM,GFX_LEFT,&a,&b);if(gfxGetScreenFormat(GFX_BOTTOM)==GSP_RGB565_OES)manga_view_preview(&current,&view,(uint16_t*)fb,wide?800:400);}
 char safe[100];safe_text(safe,sizeof safe,message);if(*safe){if(screen==READING)printf("\x1b[28;0H%.39s",safe);else printf("\n%s\n",safe);}
}
static void draw_top(void){
 u16 a,b;u8 *fb=gfxGetFramebuffer(GFX_TOP,GFX_LEFT,&a,&b);if(!fb)return;
 unsigned width=a==240?b:a,height=a==240?a:b;
 if(screen==READING&&current.rgb){
  gpuActive=reader_gpu_draw(&current,&view,width,fb)==0;
  if(!gpuActive)manga_view_render(&current,&view,fb,width,height,1);
 }
 else memset(fb,0,(size_t)width*height*3);
}
/* libctru 2.7.1 saves the VRAM system area before asking GSP for
 * capture addresses. On this console that operation changes the capture
 * source to inaccessible VRAM. Keep the known mapped application
 * framebuffer snapshot for this synchronous SWKBD transition only. */
static GSPGPU_CaptureInfo keyboard_capture;
static bool keyboard_capture_active;
Result __real_GSPGPU_ImportDisplayCaptureInfo(GSPGPU_CaptureInfo *info);
Result __wrap_GSPGPU_ImportDisplayCaptureInfo(GSPGPU_CaptureInfo *info){
 if(keyboard_capture_active&&info){
  *info=keyboard_capture;
  logline("Keyboard: using mapped application capture");
  return 0;
 }
 return __real_GSPGPU_ImportDisplayCaptureInfo(info);
}
static bool capture_readable(const void *p,size_t bytes){
 u32 address=(u32)p;MemInfo mi;PageInfo pi;
 return address&&R_SUCCEEDED(svcQueryMemory(&mi,&pi,address))&&
        (mi.perm&MEMPERM_READ)&&address>=mi.base_addr&&
        (u64)address+bytes<=(u64)mi.base_addr+mi.size;
}
static bool keyboard_capture_prepare(void){
 if(gfxIsWide()){gfxSetWide(false);wide=false;}
 reader_gpu_close();
 gfxSetDoubleBuffering(GFX_TOP,false);
 draw_top();draw_menu();gfxFlushBuffers();gfxSwapBuffers();gspWaitForVBlank();
 for(unsigned scr=0;scr<2;scr++){
  gfxScreen_t screen_id=(gfxScreen_t)scr;
  u16 a,b;u8 *fb=gfxGetFramebuffer(screen_id,GFX_LEFT,&a,&b);
  unsigned format=gfxGetScreenFormat(screen_id),bpp=gspGetBytesPerPixel(format);
  if(!bpp||a!=240||b!=(scr==0?400:320)||!capture_readable(fb,(size_t)a*b*bpp))return false;
  keyboard_capture.screencapture[scr]=(GSPGPU_CaptureInfoEntry){
   (u32*)fb,(u32*)fb,format|(1u<<8)|(scr==GFX_TOP?1u<<6:0),240*bpp};
 }
 return true;
}
static bool keyboard(char *buf,size_t cap){
 SwkbdState k;char tmp[160]={0};swkbdInit(&k,SWKBD_TYPE_NORMAL,2,(int)cap-1);swkbdSetInitialText(&k,buf);
 if(!keyboard_capture_prepare()){
  gfxSetDoubleBuffering(GFX_TOP,true);note("Keyboard capture unavailable");logline("Keyboard capture rejected");return false;
 }
 keyboard_capture_active=true;
 SwkbdButton result=swkbdInputText(&k,tmp,sizeof tmp);
 keyboard_capture_active=false;
 gfxSetDoubleBuffering(GFX_TOP,true);dirty=true;
 logline("Nintendo keyboard returned");
 if(result!=SWKBD_BUTTON_CONFIRM)return false;
 snprintf(buf,cap,"%s",tmp);return true;
}
static void complete(void){
 if(!busy||!atomic_load(&w.done))return;
 atomic_store(&w.done,false);busy=false;
 char line[320];snprintf(line,sizeof line,"job %d result %d: %s",w.action,w.rc,w.error);logline(line);
 if(prefetching){
  prefetching=false;bool cancelled=atomic_load(&w.cancel);
  if(!w.rc&&!cancelled&&(screen==READING||screen==PAGES)&&!queuedTurn){manga_image_free(&prefetched);prefetched=w.image;memset(&w.image,0,sizeof w.image);prefetchedPage=w.index;note(screen==PAGES?"Selected page ready":"Next page ready");}
  else {manga_image_free(&w.image);if(screen==READING||screen==PAGES)note("");}
  if(queuedTurn&&(screen==READING||screen==PAGES)){unsigned index=queuedPage;queuedTurn=false;open_page(index,false);}
  queuedTurn=false;return;
 }
 if(w.rc||atomic_load(&w.cancel)){
  json_decref(w.result);w.result=NULL;manga_image_free(&w.image);
  note(atomic_load(&w.cancel)?"Cancelled":w.error[0]?w.error:"Operation failed");
  return;
 }
 switch(w.action){
 case FETCH_KEI:case FETCH_REGISTRY:keiRegistry=w.action==FETCH_KEI;replace(&registry,w.result);w.result=NULL;screen=REGISTRY;apply_filter();note(keiRegistry?"Experimental APK conversion":"Select source, then A to install");break;
 case LOAD_KEI_FACTORY_CATALOG:
  if(json_object_set(keiResult,"catalogue",w.result)){json_decref(w.result);w.result=NULL;note("Catalogue allocation failed");break;}
  if(json_object_set(keiResult,"readerSupported",json_object_get(w.result,"readerSupported"))){
   json_decref(w.result);w.result=NULL;note("Reader state allocation failed");break;
  }
  json_decref(w.result);w.result=NULL;factorySelection=w.index;
  snprintf(sourceKey,sizeof sourceKey,"apk:%s:%u",str(json_object_get(keiResult,"meta"),"pkg"),factorySelection);
  screen=KEI_CATALOG;selected=0;note("");break;
 case PREPARE_KEI:keiReading=false;replace(&keiResult,w.result);w.result=NULL;screen=KEI_RESULT;selected=0;note("");break;
 case INSTALL:reload();screen=SOURCES;selected=0;note("Installed. Select source to open.");break;
 case OPEN_WEB_SOURCE:case OPEN_SOURCE:webReading=w.action==OPEN_WEB_SOURCE;keiReading=false;/* fall through */
 case LOAD_CATALOG:replace(&catalog,w.result);w.result=NULL;screen=CATALOG;selected=0;note("");break;
 case LOAD_KEI_CHAPTERS:keiReading=true;/* fall through */
 case LOAD_CHAPTERS:
  replace(&chapters,w.result);w.result=NULL;screen=CHAPTERS;selected=0;
  note(json_is_true(json_object_get(chapters,"more"))?"Partial chapter list":str(chapters,"notice"));break;
 case LOAD_KEI_PAGES:case LOAD_PAGES:clear_prefetch();pageSelectionTime=net_now();replace(&pages,w.result);w.result=NULL;screen=PAGES;selected=0;note("");
  if(*chapterKey&&!reader_progress_load(PROGRESS_DIR,chapterKey,json_array_size(items(pages)),&selected)){
   char msg[64];snprintf(msg,sizeof msg,"Saved page %u - A to resume",selected+1);note(msg);
  }break;
 case LOAD_KEI_IMAGE:case LOAD_IMAGE:
  if(screen!=READING)view=(MangaView){100,0,0,0,1};
  clear_prefetch();show_image(&w.image,w.index);break;
 }
 dirty=true;
}
static void back(void){
 if(screen==KEI_CATALOG){keiReading=false;screen=KEI_RESULT;selected=json_is_array(json_object_get(keiResult,"sources"))?factorySelection:0;}
 else if(screen==KEI_RESULT){screen=REGISTRY;selected=registrySelection;replace(&keiResult,NULL);}
 else if(screen==CATALOG&&webReading){screen=WEB_SOURCES;selected=webSelection;}
 else if(screen==REGISTRY||screen==CATALOG||screen==WEB_SOURCES){screen=SOURCES;selected=0;}
 else if(screen==CHAPTERS){screen=keiReading?KEI_CATALOG:CATALOG;selected=titleIndex;}
 else if(screen==PAGES){clear_prefetch();screen=CHAPTERS;selected=chapterIndex;}
 else if(screen==READING){screen=PAGES;selected=readerPage;clear_prefetch();reader_gpu_reset();prefetched=current;memset(&current,0,sizeof current);prefetchedPage=readerPage;pageSelectionTime=net_now();if(wide){gfxSetWide(false);wide=false;}}
 note("");
}
static void input(u32 down,u32 held){
 if(busy&&!(prefetching&&(screen==READING||screen==PAGES))){if(down&KEY_B){atomic_store(&w.cancel,true);note("Cancelling...");}return;}
 if(prefetching&&(down&KEY_B)){atomic_store(&w.cancel,true);back();return;}
 if(content_settings_screen()&&contentPrompt){
  if(down&KEY_B){contentPrompt=false;note("Safe-only list retained");}
  else if(down&KEY_A){
   contentPrompt=false;
   if(content_preference_save(CONTENT_PREF,true))note("Cannot save preference; safe-only");
   else{
    includeAdult=true;
    if(screen==WEB_SOURCES)reload_web_sources("18+ sources enabled until disabled");
    else{apply_filter();note("18+ sources enabled until disabled");}
   }
  }
  return;
 }
 if(down&KEY_B){back();return;}
 if(screen==KEI_RESULT){
  unsigned n=json_array_size(json_object_get(keiResult,"sources"));
  if(n){
   if((down&KEY_UP)&&selected){selected--;dirty=true;}
   if((down&KEY_DOWN)&&selected+1<n){selected++;dirty=true;}
   if((down&KEY_A)&&w.newer&&json_is_true(json_object_get(keiResult,"factoryCatalogueAvailable")))
    submit(LOAD_KEI_FACTORY_CATALOG,selected,json_object_get(keiResult,"meta"));
   return;
  }
  if((down&KEY_A)&&json_is_true(json_object_get(keiResult,"catalogueSupported"))){screen=KEI_CATALOG;selected=0;dirty=true;}
  return;
 }
 if(screen==READING){
  unsigned n=json_array_size(items(pages));
  if((down&(rtl?KEY_L:KEY_R))&&readerPage+1<n){turn_page(readerPage+1);return;}
  if((down&(rtl?KEY_R:KEY_L))&&readerPage){turn_page(readerPage-1);return;}
  if((down&KEY_ZL)||((held&KEY_X)&&(down&KEY_Y))){view.fit_width=!view.fit_width;view.zoom=100;manga_view_start(&current,&view,wide?800:400);dirty=true;return;}
  if((down&KEY_ZR)||((held&KEY_A)&&(down&KEY_Y))){rtl=!rtl;dirty=true;return;}
  if(held&KEY_TOUCH){touchPosition t;hidTouchRead(&t);manga_view_touch(&current,&view,wide?800:400,t.px,t.py);dirty=true;}
  circlePosition cp;hidCircleRead(&cp);
  if(abs(cp.dx)>18){view.pan_x+=(cp.dx/12)*(wide?2:1);dirty=true;}
  if(abs(cp.dy)>18){view.pan_y-=cp.dy/12;dirty=true;}
  if(down&KEY_X){manga_view_zoom(&current,&view,wide?800:400,view.zoom+25);dirty=true;}
  if(down&KEY_Y){manga_view_zoom(&current,&view,wide?800:400,view.zoom>100?view.zoom-25:100);dirty=true;}
  if(down&KEY_A){view.rotate=(view.rotate+1)%4;manga_view_start(&current,&view,wide?800:400);dirty=true;}
  if((down&KEY_SELECT)&&wideAllowed){wide=!wide;view.pan_x=wide?view.pan_x*2:view.pan_x/2;gfxSetWide(wide);dirty=true;}
  if(held&KEY_UP){view.pan_y-=8;dirty=true;}if(held&KEY_DOWN){view.pan_y+=8;dirty=true;}
  if(held&KEY_LEFT){view.pan_x-=wide?16:8;dirty=true;}if(held&KEY_RIGHT){view.pan_x+=wide?16:8;dirty=true;}
  return;
 }
 unsigned n=count(),oldSelected=selected;
 if((down&KEY_DOWN)&&selected+1<n){selected++;dirty=true;}
 if((down&KEY_UP)&&selected){selected--;dirty=true;}
 if(screen!=CATALOG){if((down&KEY_R)&&n){selected=selected+10<n?selected+10:n-1;dirty=true;}if(down&KEY_L){selected=selected>10?selected-10:0;dirty=true;}}
 if(content_settings_screen()&&(down&KEY_Y)){
  if(includeAdult){
   if(content_preference_save(CONTENT_PREF,false))note("Cannot disable: SD write failed");
   else{
    includeAdult=false;
    if(screen==WEB_SOURCES)reload_web_sources("18+ sources hidden");
    else{apply_filter();note("Mixed and NSFW sources hidden");}
   }
  }
  else{contentPrompt=true;dirty=true;}
  return;
 }
 if(screen==REGISTRY&&(down&KEY_X)){if(keyboard(filter,sizeof filter)){apply_filter();note("Filtered registry");}dirty=true;return;}
 if(screen==WEB_SOURCES&&(down&KEY_X)){reload_web_sources("Web source list reloaded");return;}
 if(screen==SOURCES&&(down&KEY_Y)&&selected>=4){if(!store_remove(MANGA_STORE,entry(selected))){reload();selected=0;note("Extension removed");}else note("Remove failed");return;}
 if(screen==CATALOG){
  if(down&KEY_X){if(keyboard(query,sizeof query)){strcpy(mode,"search");sourcePage=1;submit(LOAD_CATALOG,0,NULL);}dirty=true;return;}
  if(down&KEY_Y){strcpy(mode,!strcmp(mode,"latest")?"popular":"latest");sourcePage=1;submit(LOAD_CATALOG,0,NULL);return;}
  if((down&KEY_R)&&json_is_true(json_object_get(catalog,"more"))){sourcePage++;submit(LOAD_CATALOG,0,NULL);return;}
  if((down&KEY_L)&&sourcePage>1){sourcePage--;submit(LOAD_CATALOG,0,NULL);return;}
 }
 if(screen==PAGES&&oldSelected!=selected){
  pageSelectionTime=net_now();prefetchAttempted=false;
  if(prefetching&&w.index!=selected)atomic_store(&w.cancel,true);
 }
 if(!(down&KEY_A)||!n)return;
 if(screen==SOURCES){
  if(selected==0){screen=WEB_SOURCES;reload_web_sources("Choose a web source");return;}
  if(selected==2){submit(FETCH_KEI,0,NULL);return;}
  if(selected==3){submit(FETCH_REGISTRY,0,NULL);return;}
  snprintf(sourceKey,sizeof sourceKey,"legacy:%s",selected==1?"builtin-darklegacy":str(entry(selected),"id"));
  sourcePage=1;strcpy(mode,"popular");query[0]=0;submit(OPEN_SOURCE,0,entry(selected));
 }else if(screen==WEB_SOURCES){
  if(!strcmp(str(entry(selected),"status"),"blocked")){note(str(entry(selected),"detail"));return;}
  webSelection=selected;snprintf(sourceKey,sizeof sourceKey,"web:%s",str(entry(selected),"id"));
  sourcePage=1;strcpy(mode,"popular");query[0]=0;submit(OPEN_WEB_SOURCE,selected,entry(selected));
 }else if(screen==REGISTRY){
  if(keiRegistry&&!kei_entry_visible(entry(selected),includeAdult)){note("Source hidden by content settings");return;}
  if(keiRegistry)snprintf(sourceKey,sizeof sourceKey,"apk:%s",str(entry(selected),"pkg"));
  registrySelection=selected;submit(keiRegistry?PREPARE_KEI:INSTALL,0,entry(selected));
 }
 else if(screen==KEI_CATALOG){
  if(json_is_true(json_object_get(keiResult,"readerSupported"))){titleIndex=selected;snprintf(titleKey,sizeof titleKey,"%s",str(entry(selected),"url"));submit(LOAD_KEI_CHAPTERS,selected,entry(selected));}
  else note("No verified reader ABI profile");
 }else if(screen==CATALOG){titleIndex=selected;snprintf(titleKey,sizeof titleKey,"%s",str(entry(selected),"url"));submit(LOAD_CHAPTERS,selected,NULL);}
 else if(screen==CHAPTERS){chapterIndex=selected;chapterKey[0]=0;snprintf(chapterCredit,sizeof chapterCredit,"%s",str(entry(selected),"credit"));
  if(reader_progress_key(sourceKey,titleKey,str(entry(selected),"url"),chapterKey))chapterKey[0]=0;
  submit(keiReading?LOAD_KEI_PAGES:LOAD_PAGES,selected,keiReading?entry(selected):NULL);}
 else if(screen==PAGES)turn_page(selected);
}
int main(void){
 gfxInitDefault();gfxSet3D(false);gfxSetDoubleBuffering(GFX_TOP,true);
 consoleInit(GFX_BOTTOM,&lower);
 APT_CheckNew3DS(&w.newer);if(w.newer)osSetSpeedupEnable(true);u8 model=CFG_MODEL_2DS;
 if(R_SUCCEEDED(cfguInit())){CFGU_GetSystemModel(&model);cfguExit();}
 wideAllowed=model!=CFG_MODEL_2DS;
 mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/manga3ds",0777);mkdir(MANGA_STORE,0777);mkdir(WEB_SOURCE_SD,0777);
 includeAdult=content_preference_load(CONTENT_PREF);
 logline("Manga3DS AOT dev startup");
 bool rom=R_SUCCEEDED(romfsInit());size_t sockSize=w.newer?4*1024*1024:1024*1024;
 void *sock=memalign(0x1000,sockSize);
 bool soc=sock&&R_SUCCEEDED(socInit(sock,sockSize));
 if(!soc&&w.newer){free(sock);sockSize=1024*1024;sock=memalign(0x1000,sockSize);soc=sock&&R_SUCCEEDED(socInit(sock,sockSize));}
 s32 uiPriority=0x30;svcGetThreadPriority(&uiPriority,CUR_THREAD_HANDLE);net_set_ui_priority(uiPriority);
 bool net=rom&&soc&&net_init("romfs:/ca-bundle")==0;
 Thread thread=NULL;
 if(net){
  reload();atomic_init(&w.ready,false);atomic_init(&w.done,false);atomic_init(&w.stop,false);atomic_init(&w.cancel,false);
  thread=threadCreate(worker_main,&w,768*1024,0x31,0,false);
 }
 note(thread?"A: open a source":"Network/runtime setup failed");
 logline(thread?"Network ready":"Setup failed");
 while(aptMainLoop()){
  hidScanInput();u32 down=hidKeysDown(),held=hidKeysHeld();if(down&KEY_START)break;
  if(thread){complete();input(down,held);maybe_prefetch();}
  if(dirty){draw_top();draw_menu();gfxFlushBuffers();gfxScreenSwapBuffers(GFX_TOP,false);dirty=false;}
  gspWaitForVBlank();
 }
 if(thread){atomic_store(&w.cancel,true);atomic_store(&w.stop,true);threadJoin(thread,UINT64_MAX);threadFree(thread);}
 reader_gpu_close();clear_prefetch();manga_image_free(&current);manga_image_free(&w.image);
 json_decref(webSources);json_decref(keiResult);json_decref(w.result);json_decref(w.meta);json_decref(installed);json_decref(registry);json_decref(catalog);json_decref(chapters);json_decref(pages);
 if(net)net_exit();if(soc)socExit();free(sock);if(rom)romfsExit();
 logline("Clean exit");gfxExit();return 0;
}
