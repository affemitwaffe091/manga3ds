#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <malloc.h>
#include <sys/stat.h>
#include <jansson.h>
#include "runtime.h"
#include "web_sources.h"
#include "image.h"
#include "viewport.h"
#include "reader_gpu.h"
#include "reader_progress.h"
#include "content_preference.h"
#include "ui.h"
#define CONTENT_PREF "sdmc:/3ds/manga3ds/content-opt-in"
#define TOONILY_PREF "sdmc:/3ds/manga3ds/toonily-mature-opt-in"
#define PROGRESS_DIR "sdmc:/3ds/manga3ds/progress"

u32 __stacksize__=256*1024;
typedef enum {WEB_SOURCES,CATALOG,CHAPTERS,READING=4} Screen;
typedef enum {OPEN_WEB_SOURCE,LOAD_CATALOG,LOAD_CHAPTERS,LOAD_PAGES,LOAD_IMAGE,LOAD_COVER} Action;
typedef struct {
 atomic_bool ready,done,stop,cancel;
 Action action;
 bool newer,adult,mature;
 unsigned index,page;
 char mode[16],query[160],error[256];
 json_t *meta,*result;
 MangaImage image;
 int rc;
} Worker;
static Worker w;

static Screen screen=WEB_SOURCES;
static json_t *webSources;
static unsigned webSelection;
static json_t *catalog,*chapters,*pages;
static unsigned selected,readerPage,titleIndex,chapterIndex,sourcePage=1;
static char mode[16]="popular",query[160],message[256];
static MangaImage current;
/* Keep one previous and up to two following pages on New 3DS.
 * The decoded cache is capped independently of the JPEG workspace. */
#define CACHE_SLOTS 3
#define CACHE_BUDGET (27u*1024u*1024u)
typedef struct { MangaImage image; unsigned page; } CachedPage;
static CachedPage cached[CACHE_SLOTS];
static unsigned stripOffset,stripCarry;
static bool progressPending;
static uint64_t lastMotion;
static bool stripMode,stripLandEnd;
static unsigned queuedPage;
static bool prefetching,prefetchAttempted,queuedTurn;
static unsigned attemptedPage;

static char sourceKey[256],titleKey[4097],chapterKey[65],chapterCredit[513];
static MangaView view={100,0,0,0};
static bool busy,dirty=true,wide,wideAllowed,gpuActive,rtl;
static bool panDirty,bottomPending;
static uint64_t bottomDrawTime,scrollStart;
static unsigned scrollFrames,scrollSlowFrames;
static uint64_t scrollLast;
static void scroll_report(void);
/* Adult sources remain listed behind the persistent opt-in. */
static bool includeAdult,contentPrompt,toonilyMature;
typedef struct {unsigned index;MangaImage image;} CoverSlot;
static CoverSlot covers[12];
static bool coverTried[200];
static unsigned coverNext;
static u32 deferredDown,deferredHeld;
static void covers_clear(void){for(unsigned i=0;i<12;i++)manga_image_free(&covers[i].image);memset(coverTried,0,sizeof coverTried);coverNext=0;}
static const MangaImage *cover_find(unsigned index){for(unsigned i=0;i<12;i++)if(covers[i].image.rgb&&covers[i].index==index)return &covers[i].image;return NULL;}
static void cover_shrink(MangaImage *im){
 if(!im->rgb)return;
 unsigned w=192,h=(unsigned)((uint64_t)im->h*w/im->w);if(h>288){h=288;w=(unsigned)((uint64_t)im->w*h/im->h);}if(!w||!h){manga_image_free(im);return;}
 uint8_t *rgb=malloc((size_t)w*h*3);if(!rgb){manga_image_free(im);return;}
 for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
  unsigned x0=(uint64_t)x*im->w/w,x1=(uint64_t)(x+1)*im->w/w;
  unsigned y0=(uint64_t)y*im->h/h,y1=(uint64_t)(y+1)*im->h/h;
  if(x1<=x0)x1=x0+1;if(y1<=y0)y1=y0+1;
  uint32_t sum[3]={0};unsigned n=(x1-x0)*(y1-y0);
  for(unsigned sy=y0;sy<y1;sy++)for(unsigned sx=x0;sx<x1;sx++){const uint8_t *p=im->rgb+3*((size_t)sy*im->w+sx);for(unsigned c=0;c<3;c++)sum[c]+=p[c];}
  for(unsigned c=0;c<3;c++)rgb[3*((size_t)y*w+x)+c]=(sum[c]+n/2)/n;
 }
 manga_image_free(im);*im=(MangaImage){rgb,w,h};
}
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
/* Report measured presentation cadence, not just GPU execution time.
 * A run with fewer than 15 samples is too short to be useful. */
static void scroll_report(void){
 if(scrollFrames>=15&&scrollLast>scrollStart){
  char msg[160];unsigned ms=(unsigned)(scrollLast-scrollStart);
  unsigned fps10=(unsigned)((uint64_t)(scrollFrames-1)*10000/ms);
  snprintf(msg,sizeof msg,"Scroll %s: %u.%u fps, %u frames, %u intervals > 20 ms",gpuActive?"GPU":"CPU",fps10/10,fps10%10,scrollFrames,scrollSlowFrames);
  logline(msg);
 }
 scrollFrames=scrollSlowFrames=0;scrollStart=scrollLast=0;
}
static void scroll_sample(uint64_t now){
 if(scrollFrames&&now-scrollLast>100)scroll_report();
 if(!scrollFrames)scrollStart=now;
 else if(now-scrollLast>20)scrollSlowFrames++;
 scrollLast=now;scrollFrames++;
 if(scrollFrames>=120)scroll_report();
}
static void worker_main(void *arg){
 Worker *job=arg;Runtime *r=NULL;CURL *cover_connection=NULL;
 while(!atomic_load(&job->stop)){
  if(!atomic_load(&job->ready)){svcSleepThread(5000000);continue;}
  job->rc=-1;job->error[0]=0;job->result=NULL;
  char *json=NULL;uint64_t started=net_now();
  if(job->action==LOAD_COVER){
   const char *url=json_string_value(job->meta);
   NetBudget budget={&job->cancel,net_now()+6000,0,0,&cover_connection};Response response={0};char error[160]={0};
   if(url&&!net_request(&budget,url,"GET",NULL,0,NULL,0,&response,error)&&response.status==200&&!atomic_load(&job->cancel)){
    char detail[128];MangaImageLimit lim={2000,3000,4000000};
    job->rc=manga_image_decode(response.data,response.len,lim,&job->image,detail);
    if(!job->rc)cover_shrink(&job->image);
   }net_free(&response);
  }else if(job->action==OPEN_WEB_SOURCE){
   char source[80];
   snprintf(source,sizeof source,"Opening web source %.40s",str(job->meta,"id"));
   logline(source);
   runtime_close(r);r=NULL;
   if(cover_connection){curl_easy_cleanup(cover_connection);cover_connection=NULL;}
   char *code=NULL;
   size_t len=0;
   if(!web_source_load(job->meta,WEB_SOURCE_SD,WEB_SOURCE_ROM,job->adult,&code,&len,job->error)){
    json_t *settings=json_deep_copy(job->meta);
    if(settings&&!strcmp(str(settings,"id"),"toonily"))json_object_set_new(settings,"showMature",json_boolean(job->adult&&job->mature));
    char *meta=settings?json_dumps(settings,JSON_COMPACT):NULL;json_decref(settings);
    if(!meta)snprintf(job->error,sizeof job->error,"Source metadata allocation failed");
    else if(!atomic_load(&job->cancel))r=runtime_open(job->newer,code,len,meta,job->error);
    free(meta);
   }
   free(code);
   if(r){
    runtime_set_cancel_flag(r,&job->cancel);
    job->rc=runtime_catalog(r,"popular",1,"",&json,job->error);
   }
  }else if(!r)snprintf(job->error,sizeof job->error,"Open a source first");
  else if(job->action==LOAD_CATALOG)job->rc=runtime_catalog(r,job->mode,job->page,job->query,&json,job->error);
  else if(job->action==LOAD_CHAPTERS||job->action==LOAD_PAGES)job->rc=runtime_list(r,job->action==LOAD_PAGES,job->index,&json,job->error);
  else if(job->action==LOAD_IMAGE){
   unsigned char *bytes=NULL;size_t len=0;char err[128];
   if(!runtime_image(r,job->index,&bytes,&len,job->error)){
    MangaImageLimit limit=manga_image_limit(job->newer);
    job->rc=manga_image_decode(bytes,len,limit,&job->image,err);
    free(bytes);bytes=NULL;
    if(job->rc){
     snprintf(job->error,sizeof job->error,"%s",err);
     logline(job->error);
     if(!atomic_load(&job->cancel)&&
        (strstr(err,"Memory limit exceeded")||strstr(err,"large progressive JPEG")||
         strstr(err,"JPEG output allocation")||strstr(err,"JPEG row allocation")||
         strstr(err,"JPEG Insufficient memory")||strstr(err,"JPEG Out of memory"))){
      char alternateError[256]={0};
      if(!runtime_image_fallback(r,job->index,&bytes,&len,alternateError)&&!atomic_load(&job->cancel)){
       logline("Retrying image with source data saver");
       job->rc=manga_image_decode(bytes,len,limit,&job->image,err);
       if(job->rc)snprintf(job->error,sizeof job->error,"Data saver: %.120s",err);
       else{job->error[0]=0;logline("Data saver decode succeeded");}
      }else if(alternateError[0])logline(alternateError);
     }
    }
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
 runtime_close(r);if(cover_connection)curl_easy_cleanup(cover_connection);
}
static void submit(Action a,unsigned index,json_t *meta){
 if(busy)return;
 w.action=a;w.index=index;w.page=sourcePage;w.meta=json_incref(meta);w.adult=includeAdult;w.mature=toonilyMature;
 snprintf(w.mode,sizeof w.mode,"%s",mode);snprintf(w.query,sizeof w.query,"%s",query);
 atomic_store(&w.cancel,false);atomic_store(&w.done,false);busy=true;
 if(a!=LOAD_COVER)note("Loading... B cancels");atomic_store(&w.ready,true);
}
/* Only commit catalogue navigation after the worker returns a valid result.
 * Failed or cancelled requests leave the displayed page and query intact. */
static void request_catalog(const char *requestedMode,unsigned requestedPage,const char *requestedQuery){
 if(busy)return;
 w.action=LOAD_CATALOG;w.index=0;w.page=requestedPage;w.meta=NULL;
 w.adult=includeAdult;w.mature=toonilyMature;
 snprintf(w.mode,sizeof w.mode,"%s",requestedMode);snprintf(w.query,sizeof w.query,"%s",requestedQuery);
 atomic_store(&w.cancel,false);atomic_store(&w.done,false);busy=true;
 note("Loading... B cancels");atomic_store(&w.ready,true);
}
static void free_page(MangaImage *im){reader_gpu_forget(im);manga_image_free(im);}
static size_t image_bytes(const MangaImage *im){return im->rgb?(size_t)im->w*im->h*3:0;}
static MangaImage *cache_find(unsigned index){
 for(unsigned i=0;i<CACHE_SLOTS;i++)if(cached[i].image.rgb&&cached[i].page==index)return &cached[i].image;
 return NULL;
}
static size_t cache_bytes(void){
 size_t n=image_bytes(&current);
 for(unsigned i=0;i<CACHE_SLOTS;i++)n+=image_bytes(&cached[i].image);
 return n;
}
static unsigned cache_ahead(void){return stripMode&&w.newer?2:1;}
static void cache_prune(void){
 for(unsigned i=0;i<CACHE_SLOTS;i++)if(cached[i].image.rgb){
  unsigned p=cached[i].page;
  if((stripMode&&w.newer&&readerPage&&p==readerPage-1)||
     (p>readerPage&&p-readerPage<=cache_ahead()))continue;
  free_page(&cached[i].image);
 }
}
static bool cache_put(MangaImage *im,unsigned index){
 if(!im->rgb)return false;
 MangaImage *same=cache_find(index);
 if(same){free_page(same);*same=*im;memset(im,0,sizeof *im);return true;}
 if(cache_bytes()+image_bytes(im)>CACHE_BUDGET&&readerPage){
  MangaImage *prev=cache_find(readerPage-1);if(prev)free_page(prev);
 }
 if(cache_bytes()+image_bytes(im)>CACHE_BUDGET)return false;
 for(unsigned i=0;i<CACHE_SLOTS;i++)if(!cached[i].image.rgb){
  cached[i].page=index;cached[i].image=*im;memset(im,0,sizeof *im);return true;
 }
 return false;
}
static void save_progress(void){
 if(!progressPending)return;
 progressPending=false;
 if(*chapterKey&&reader_progress_save(PROGRESS_DIR,chapterKey,json_array_size(items(pages)),readerPage))logline("Reading progress save failed");
}
static void clear_prefetch(void){
 for(unsigned i=0;i<CACHE_SLOTS;i++)free_page(&cached[i].image);
 prefetchAttempted=false;queuedTurn=false;
}
static void clear_reader(void){
 save_progress();reader_gpu_reset();clear_prefetch();free_page(&current);
 stripOffset=stripCarry=0;stripLandEnd=false;
}
static unsigned top_width(void){return wide?800:400;}
static const MangaImage *strip_next(void){return cache_find(readerPage+1);}
static const MangaImage *strip_next2(void){return cache_find(readerPage+2);}
static void strip_preview(void){
 view=(MangaView){100,0,(int)stripOffset,0,1};
 MangaLayout l;manga_view_layout(&current,&view,top_width(),240,1,&l);
}
static void open_page(unsigned index,bool background){
 bool wasDirty=dirty;
 submit(LOAD_IMAGE,index,NULL);
 if(background){prefetching=true;prefetchAttempted=true;attemptedPage=index;
  if(stripMode){snprintf(message,sizeof message,"Buffering page %u...",index+1);dirty=wasDirty;bottomPending=true;}
  else note("Preparing next page...");
 }
}
static void show_image(MangaImage *image,unsigned index){
 MangaImage incoming=*image;memset(image,0,sizeof *image);
 unsigned oldPage=readerPage;bool wasReading=screen==READING&&current.rgb;
 MangaImage outgoing=current;memset(&current,0,sizeof current);
 if(!stripMode)reader_gpu_reset();
 current=incoming;readerPage=index;screen=READING;
 cache_prune();
 if(stripMode&&wasReading&&((w.newer&&index==oldPage+1)||index+1==oldPage))
  cache_put(&outgoing,oldPage);
 free_page(&outgoing);
 if(stripMode){
  unsigned span=manga_strip_span(&current,top_width());
  stripOffset=stripLandEnd?(span>8?span-8:0):(stripCarry<span?stripCarry:0);
  if(!strip_next()&&stripOffset>span-240)stripOffset=span-240;
  strip_preview();
 }else manga_view_start(&current,&view,top_width());
 stripLandEnd=false;stripCarry=0;prefetchAttempted=false;
 progressPending=true;lastMotion=net_now();
 if(stripMode&&wasReading){message[0]=0;panDirty=true;bottomPending=true;}
 else note("");
 if(!stripMode)save_progress();
}
static void turn_page(unsigned index){
 MangaImage *hit=cache_find(index);
 if(hit){
  /* A fetch for a now-distant page is discarded on completion. */
  if(prefetching&&(w.index<=index||w.index-index>cache_ahead()))atomic_store(&w.cancel,true);
  show_image(hit,index);return;
 }
 if(prefetching){
  if(w.index==index&&!atomic_load(&w.cancel)){prefetching=false;note("Loading... B cancels");}
  else {queuedPage=index;queuedTurn=true;atomic_store(&w.cancel,true);note("Loading selected page...");}
  return;
 }
 open_page(index,false);
}
static void maybe_prefetch(void){
 if((!w.newer&&!stripMode)||busy||screen!=READING)return;
 unsigned n=json_array_size(items(pages)),index=readerPage+1;
 while(index<n&&index-readerPage<=cache_ahead()&&cache_find(index))index++;
 if(index>=n||index-readerPage>cache_ahead())return;
 if(prefetchAttempted&&attemptedPage==index)return;
 /* Leave room for one maximum decoded page plus decoder scratch.
  * Evict the backward cache first, never the immediate next page. */
 size_t reserve=(size_t)manga_image_limit(w.newer).max_pixels*3;
 if(cache_bytes()+reserve>CACHE_BUDGET&&readerPage){
  MangaImage *prev=cache_find(readerPage-1);if(prev)free_page(prev);
 }
 if(index>readerPage+1&&cache_bytes()+reserve>CACHE_BUDGET)return;
 open_page(index,true);
}
static void toggle_reader_mode(void){
 stripMode=!stripMode;stripCarry=0;stripLandEnd=false;
 if(screen==READING){
  reader_gpu_reset();
  if(stripMode){
   unsigned span=manga_strip_span(&current,top_width());
   stripOffset=view.rotate==0&&view.zoom==100&&view.fit_width?(unsigned)view.pan_y:0;
   if(stripOffset>span-240)stripOffset=span-240;
   strip_preview();prefetchAttempted=false;
  }else{
   cache_prune();
   view=(MangaView){100,0,(int)stripOffset,0,1};
   MangaLayout l;manga_view_layout(&current,&view,top_width(),240,1,&l);
  }
 }
 note(stripMode?"Strip mode":"Page mode");
 logline(stripMode?"Reader mode: strip":"Reader mode: page");
}
static void strip_step(int delta,bool retry){
 if(!delta||!current.rgb)return;
 unsigned span=manga_strip_span(&current,top_width());
 if(!span)return;
 int pos=(int)stripOffset+delta;
 bool hasNext=readerPage+1<json_array_size(items(pages));
 const MangaImage *next=strip_next();
 if(pos<0&&readerPage){
  stripLandEnd=true;stripCarry=0;turn_page(readerPage-1);return;
 }
 if(pos<0)pos=0;
 if(pos>=(int)span&&next){
  stripCarry=(unsigned)(pos-(int)span);stripLandEnd=false;turn_page(readerPage+1);return;
 }
 unsigned max=next?span-1:span-240;
 if(pos>(int)max){
  pos=max;
  if(hasNext&&!next&&!busy&&retry&&prefetchAttempted){prefetchAttempted=false;open_page(readerPage+1,true);}
 }
 if(stripOffset!=(unsigned)pos){stripOffset=pos;strip_preview();panDirty=true;}
}
static void reload_web_sources(const char *msg){
 char err[256]={0};
 replace(&webSources,web_sources_list(WEB_SOURCE_SD,WEB_SOURCE_ROM,err));
 selected=0;note(*err?err:msg);
}
static unsigned count(void){
 switch(screen){
 case WEB_SOURCES:return json_array_size(webSources);
 case CATALOG:return json_array_size(items(catalog));
 case CHAPTERS:return json_array_size(items(chapters));
 default:return 0;
 }
}
static json_t *entry(unsigned i){
 switch(screen){
 case WEB_SOURCES:return json_array_get(webSources,i);
 case CATALOG:return json_array_get(items(catalog),i);
 case CHAPTERS:return json_array_get(items(chapters),i);
 default:return NULL;
 }
}
static MangaUI ui_state(void){
 json_t *rows=screen==WEB_SOURCES?webSources:screen==CATALOG?items(catalog):screen==CHAPTERS?items(chapters):NULL;
 return (MangaUI){.screen=screen,.selected=selected,.source_page=sourcePage,.reader_page=readerPage,.title_index=titleIndex,.chapter_index=chapterIndex,
  .adult=includeAdult,.mature=includeAdult&&toonilyMature,.confirm=contentPrompt,.busy=busy&&w.action!=LOAD_COVER,.wide=wide,.rtl=rtl,.gpu=gpuActive,.strip=stripMode,.more=json_is_true(json_object_get(catalog,"more")),
  .mode=mode,.query=query,.message=message,.credit=chapterCredit,.source=json_array_get(webSources,webSelection),.rows=rows,.catalog=catalog,.chapters=chapters,.pages=pages,.image=&current,.view=&view,.cover=cover_find};
}
static void maybe_cover(void){
 if(busy||screen!=CATALOG||json_is_true(json_object_get(json_array_get(webSources,webSelection),"adult")))return;
 MangaUI u=ui_state();unsigned cols=ui_columns(&u),start=selected/cols*cols;
 for(unsigned k=0;k<cols;k++){
  unsigned i=start+k;if(i>=count()||i>=200||coverTried[i])continue;
  const char *url=str(entry(i),"cover");coverTried[i]=true;
  if(*url&&net_valid_url(url)){json_t *j=json_string(url);if(j){submit(LOAD_COVER,i,j);json_decref(j);}return;}
 }
}
static void draw_menu(void){
 if(aptShouldClose())return;
 MangaUI u=ui_state();u16 a,b;u8 *fb=gfxGetFramebuffer(GFX_BOTTOM,GFX_LEFT,&a,&b);
 ui_draw_bottom(&u,fb);
}
static void draw_top(void){
 if(aptShouldClose())return;
 u16 a,b;u8 *fb=gfxGetFramebuffer(GFX_TOP,GFX_LEFT,&a,&b);if(!fb)return;
 unsigned width=a==240?b:a,height=a==240?a:b;
 if(screen==READING&&current.rgb){
  if(stripMode){
   gpuActive=reader_gpu_draw_strip(&current,strip_next(),strip_next2(),stripOffset,width,fb)==0;
   if(!gpuActive&&!aptShouldClose())manga_strip_render(&current,strip_next(),stripOffset,fb,width);
  }else{
   gpuActive=reader_gpu_draw(&current,&view,width,fb)==0;
   if(!gpuActive&&!aptShouldClose())manga_view_render(&current,&view,fb,width,height,1);
  }
 }else{MangaUI u=ui_state();ui_draw_top(&u,fb,width);}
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
 gfxSetDoubleBuffering(GFX_TOP,false);gfxSetDoubleBuffering(GFX_BOTTOM,false);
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
 if(aptShouldClose())return false;
 SwkbdState k;char tmp[160]={0};swkbdInit(&k,SWKBD_TYPE_NORMAL,2,(int)cap-1);swkbdSetInitialText(&k,buf);
 if(!keyboard_capture_prepare()){
  gfxSetWide(wideAllowed);wide=wideAllowed;gfxSetDoubleBuffering(GFX_TOP,true);gfxSetDoubleBuffering(GFX_BOTTOM,true);note("Keyboard capture unavailable");logline("Keyboard capture rejected");return false;
 }
 keyboard_capture_active=true;
 SwkbdButton result=swkbdInputText(&k,tmp,sizeof tmp);
 keyboard_capture_active=false;
 if(aptShouldClose())return false;
 gfxSetWide(wideAllowed);wide=wideAllowed;gfxSetDoubleBuffering(GFX_TOP,true);gfxSetDoubleBuffering(GFX_BOTTOM,true);dirty=true;
 logline("Nintendo keyboard returned");
 if(result!=SWKBD_BUTTON_CONFIRM)return false;
 snprintf(buf,cap,"%s",tmp);return true;
}
static void complete(void){
 if(!busy||!atomic_load(&w.done))return;
 atomic_store(&w.done,false);busy=false;
 char line[320];snprintf(line,sizeof line,"job %d result %d: %s",w.action,w.rc,w.error);logline(line);
 if(w.action==LOAD_COVER){
  if(!w.rc&&!atomic_load(&w.cancel)&&screen==CATALOG&&w.image.rgb){
   CoverSlot *c=&covers[coverNext++%12];if(c->image.rgb&&c->index<200)coverTried[c->index]=false;manga_image_free(&c->image);c->index=w.index;c->image=w.image;memset(&w.image,0,sizeof w.image);
  }else {manga_image_free(&w.image);if(atomic_load(&w.cancel)&&w.index<200)coverTried[w.index]=false;}
  dirty=true;return;
 }
 if(prefetching){
  prefetching=false;bool cancelled=atomic_load(&w.cancel);
  if(!w.rc&&!cancelled&&screen==READING&&!queuedTurn&&w.index>readerPage&&w.index-readerPage<=cache_ahead()){
   bool stored=cache_put(&w.image,w.index);manga_image_free(&w.image);
   if(stored){
    char info[112];snprintf(info,sizeof info,"Strip buffer page %u: %lu KiB cached",w.index+1,(unsigned long)(cache_bytes()/1024));logline(info);
    note(cache_find(readerPage+1)&&cache_find(readerPage+2)?"Two pages ready":"Next page ready");
   }else note("Page buffer full");
  }
  else {manga_image_free(&w.image);if(screen==READING)note(w.rc&&!cancelled?w.error:"");}
  if(queuedTurn&&screen==READING){unsigned index=queuedPage;queuedTurn=false;open_page(index,false);}
  queuedTurn=false;return;
 }
 /* If a catalogue result was already committed by QuickJS, retain it
  * on a late B press so the visible list and runtime indices agree.
  * SELECT still discards results after returning to the picker. */
 if(w.rc||(atomic_load(&w.cancel)&&!(w.action==LOAD_CATALOG&&screen==CATALOG))){
  json_decref(w.result);w.result=NULL;manga_image_free(&w.image);
  stripCarry=0;stripLandEnd=false;
  note(atomic_load(&w.cancel)?"Cancelled":w.error[0]?w.error:"Operation failed");
  return;
 }
 switch(w.action){
 case LOAD_CATALOG:
  sourcePage=w.page;snprintf(mode,sizeof mode,"%s",w.mode);snprintf(query,sizeof query,"%s",w.query);
  /* fall through */
 case OPEN_WEB_SOURCE:covers_clear();replace(&catalog,w.result);w.result=NULL;screen=CATALOG;selected=0;note("");break;
 case LOAD_CHAPTERS:
  replace(&chapters,w.result);w.result=NULL;screen=CHAPTERS;selected=0;
  note(*str(chapters,"notice")?str(chapters,"notice"):json_is_true(json_object_get(chapters,"more"))?"Partial chapter list":"");break;
 case LOAD_PAGES:{
  clear_reader();replace(&pages,w.result);w.result=NULL;
  unsigned start=0,n=json_array_size(items(pages));
  if(!n){note("No pages available");break;}
  if(*chapterKey&&!reader_progress_load(PROGRESS_DIR,chapterKey,n,&start)){
   char msg[64];snprintf(msg,sizeof msg,"Resuming page %u",start+1);logline(msg);
  }
  open_page(start,false);break;
 }
 case LOAD_IMAGE:
  if(screen!=READING)view=(MangaView){100,0,0,0,1};
  show_image(&w.image,w.index);break;
 }
 dirty=true;
}
static void picker(void){
 deferredDown=0;deferredHeld=0;
 if(busy)atomic_store(&w.cancel,true);
 clear_reader();
 contentPrompt=false;screen=WEB_SOURCES;selected=webSelection;
 covers_clear();replace(&catalog,NULL);replace(&chapters,NULL);replace(&pages,NULL);query[0]=0;
 note("");
}
static void back(void){
 if(screen==CATALOG){picker();}
 else if(screen==CHAPTERS){screen=CATALOG;selected=titleIndex;}
 else if(screen==READING){clear_reader();replace(&pages,NULL);screen=CHAPTERS;selected=chapterIndex;}
 note("");
}
static void input(u32 down,u32 held){
 if(down&KEY_TOUCH){
  touchPosition t;hidTouchRead(&t);MangaUI u=ui_state();int hit=ui_touch(&u,t.px,t.py);
  if(hit>=0&&(!busy||w.action==LOAD_COVER||prefetching)){if(selected!=(unsigned)hit){selected=(unsigned)hit;dirty=true;prefetchAttempted=false;if(prefetching)atomic_store(&w.cancel,true);}down|=KEY_A;}
  else if(hit==UI_TOUCH_BACK)down|=KEY_B;
  else if(hit==UI_TOUCH_PICKER)down|=KEY_SELECT;
  else if(hit==UI_TOUCH_SEARCH)down|=KEY_X;
  else if(hit==UI_TOUCH_MODE||hit==UI_TOUCH_SETTINGS)down|=KEY_Y;
  else if(hit==UI_TOUCH_PREV)down|=KEY_L;
  else if(hit==UI_TOUCH_NEXT)down|=KEY_R;
  else if(hit==UI_TOUCH_OPEN)down|=KEY_A;
  else if(hit==UI_TOUCH_MATURE)down|=KEY_ZL;
  else if(hit==UI_TOUCH_READER_MODE&&(!busy||prefetching)){toggle_reader_mode();return;}
 }
 if((down&KEY_SELECT)&&screen!=WEB_SOURCES){deferredDown=0;picker();return;}
 if(busy&&w.action==LOAD_COVER){if(down&~KEY_TOUCH){deferredDown=down&~KEY_TOUCH;deferredHeld=held;atomic_store(&w.cancel,true);}return;}

 if(busy&&!(prefetching&&screen==READING)){if(down&KEY_B){atomic_store(&w.cancel,true);note("Cancelling...");}return;}
 if(prefetching&&(down&KEY_B)){atomic_store(&w.cancel,true);back();return;}
 if(contentPrompt){
  if(down&KEY_B){contentPrompt=false;note("18+ sources remain locked");}
  else if(down&KEY_A){
   contentPrompt=false;
   if(content_preference_save(CONTENT_PREF,true))note("Cannot save preference; 18+ sources locked");
   else{includeAdult=true;note("18+ sources unlocked");}
  }
  return;
 }
 if(down&KEY_B){back();return;}
 if(screen==CHAPTERS&&(down&KEY_X)){toggle_reader_mode();return;}
 if(screen==READING){
  if((held&(KEY_L|KEY_R))==(KEY_L|KEY_R)&&(down&(KEY_L|KEY_R))){toggle_reader_mode();return;}
  unsigned n=json_array_size(items(pages));
  if((down&(rtl?KEY_L:KEY_R))&&readerPage+1<n){stripCarry=0;stripLandEnd=false;turn_page(readerPage+1);return;}
  if((down&(rtl?KEY_R:KEY_L))&&readerPage){stripCarry=0;stripLandEnd=false;turn_page(readerPage-1);return;}
  if(stripMode){
   if(held&KEY_TOUCH){touchPosition t;hidTouchRead(&t);
    if(t.py>=44&&t.py<176){manga_view_touch(&current,&view,top_width(),t.px,t.py);if(stripOffset!=(unsigned)view.pan_y){stripOffset=view.pan_y;panDirty=true;}}}
   circlePosition cp;hidCircleRead(&cp);
   int delta=abs(cp.dy)>18?-cp.dy/12:0;
   if(held&KEY_UP)delta-=8;if(held&KEY_DOWN)delta+=8;
   strip_step(delta,(down&(KEY_DOWN|KEY_UP))!=0);
   return;
  }
  if((down&KEY_ZL)||((held&KEY_X)&&(down&KEY_Y))){view.fit_width=!view.fit_width;view.zoom=100;manga_view_start(&current,&view,wide?800:400);dirty=true;return;}
  if((down&KEY_ZR)||((held&KEY_A)&&(down&KEY_Y))){rtl=!rtl;dirty=true;return;}
  int oldX=view.pan_x,oldY=view.pan_y;
  if(held&KEY_TOUCH){touchPosition t;hidTouchRead(&t);manga_view_touch(&current,&view,wide?800:400,t.px,t.py);}
  circlePosition cp;hidCircleRead(&cp);
  if(abs(cp.dx)>18)view.pan_x+=(cp.dx/12)*(wide?2:1);
  if(abs(cp.dy)>18)view.pan_y-=cp.dy/12;
  if(down&KEY_X){manga_view_zoom(&current,&view,wide?800:400,view.zoom+25);dirty=true;}
  if(down&KEY_Y){manga_view_zoom(&current,&view,wide?800:400,view.zoom>100?view.zoom-25:100);dirty=true;}
  if(down&KEY_A){view.rotate=(view.rotate+1)%4;manga_view_start(&current,&view,wide?800:400);dirty=true;}
  if(held&KEY_UP)view.pan_y-=8;if(held&KEY_DOWN)view.pan_y+=8;
  if(held&KEY_LEFT)view.pan_x-=wide?16:8;if(held&KEY_RIGHT)view.pan_x+=wide?16:8;
  MangaLayout layout;
  if(!manga_view_layout(&current,&view,wide?800:400,240,1,&layout)&&
     (oldX!=view.pan_x||oldY!=view.pan_y))panDirty=true;
  return;
 }
 unsigned n=count();
 if(screen==WEB_SOURCES){
  unsigned old=selected;
  int dx=!!(down&KEY_RIGHT)-!!(down&KEY_LEFT);
  int dy=!!(down&KEY_DOWN)-!!(down&KEY_UP);
  selected=ui_source_move(selected,n,dx,dy);
  if(selected!=old)dirty=true;
 }else{
  if(screen==CATALOG){if((down&KEY_RIGHT)&&selected+1<n){selected++;dirty=true;}if((down&KEY_LEFT)&&selected){selected--;dirty=true;}}
  if((down&KEY_DOWN)&&selected+1<n){selected++;dirty=true;}
  if((down&KEY_UP)&&selected){selected--;dirty=true;}
  if(screen==CHAPTERS){if((down&KEY_R)&&n){selected=selected+10<n?selected+10:n-1;dirty=true;}if(down&KEY_L){selected=selected>10?selected-10:0;dirty=true;}}
 }
 if(screen==WEB_SOURCES&&(down&KEY_Y)){
  if(includeAdult){
   if(content_preference_save(CONTENT_PREF,false))note("Cannot lock 18+ sources: SD write failed");
   else{includeAdult=false;toonilyMature=false;content_preference_save(TOONILY_PREF,false);note("18+ sources locked");}
  }
  else{contentPrompt=true;dirty=true;}
  return;
 }
 if(screen==WEB_SOURCES&&(down&KEY_X)){reload_web_sources("Web sources reloaded");return;}
 if(screen==CATALOG){
  if((down&KEY_ZL)&&!strcmp(str(json_array_get(webSources,webSelection),"id"),"toonily")){
   if(!includeAdult){note("Enable age-restricted sources in settings first");return;}
   if(content_preference_save(TOONILY_PREF,!toonilyMature)){note("Cannot save Toonily preference");return;}
   toonilyMature=!toonilyMature;
   covers_clear();replace(&catalog,NULL);replace(&chapters,NULL);replace(&pages,NULL);
   sourcePage=1;selected=0;strcpy(mode,"popular");query[0]=0;
   submit(OPEN_WEB_SOURCE,webSelection,json_array_get(webSources,webSelection));return;
  }
  if(down&KEY_X){char requested[sizeof query];snprintf(requested,sizeof requested,"%s",query);if(keyboard(requested,sizeof requested))request_catalog("search",1,requested);dirty=true;return;}
  if(down&KEY_Y){request_catalog(!strcmp(mode,"latest")?"popular":"latest",1,"");return;}
  if((down&KEY_R)&&json_is_true(json_object_get(catalog,"more"))){request_catalog(mode,sourcePage+1,query);return;}
  if((down&KEY_L)&&sourcePage>1){request_catalog(mode,sourcePage-1,query);return;}
 }
 if(!(down&KEY_A)||!n)return;
 if(screen==WEB_SOURCES){
  json_t *source=entry(selected);
  const char *unavailable=web_source_unavailable(source,includeAdult);
  if(unavailable){note(unavailable);return;}
  webSelection=selected;snprintf(sourceKey,sizeof sourceKey,"web:%s",str(source,"id"));
  sourcePage=1;strcpy(mode,"popular");query[0]=0;submit(OPEN_WEB_SOURCE,selected,source);
 }
 else if(screen==CATALOG){titleIndex=selected;snprintf(titleKey,sizeof titleKey,"%s",str(entry(selected),"url"));submit(LOAD_CHAPTERS,selected,NULL);}
 else if(screen==CHAPTERS){chapterIndex=selected;chapterKey[0]=0;snprintf(chapterCredit,sizeof chapterCredit,"%s",str(entry(selected),"credit"));
  if(reader_progress_key(sourceKey,titleKey,str(entry(selected),"url"),chapterKey))chapterKey[0]=0;
  submit(LOAD_PAGES,selected,NULL);}
}
int main(void){
 gfxInitDefault();gfxSet3D(false);gfxSetDoubleBuffering(GFX_TOP,true);
 gfxSetScreenFormat(GFX_BOTTOM,GSP_RGB565_OES);gfxSetDoubleBuffering(GFX_BOTTOM,true);
 APT_CheckNew3DS(&w.newer);if(w.newer)osSetSpeedupEnable(true);u8 model=CFG_MODEL_2DS;
 if(R_SUCCEEDED(cfguInit())){CFGU_GetSystemModel(&model);cfguExit();}
 wideAllowed=model!=CFG_MODEL_2DS&&model!=CFG_MODEL_N2DSXL;wide=wideAllowed;gfxSetWide(wide);
 mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/manga3ds",0777);mkdir(WEB_SOURCE_SD,0777);
 includeAdult=content_preference_load(CONTENT_PREF);toonilyMature=includeAdult&&content_preference_load(TOONILY_PREF);
 logline("Manga3DS web reader startup");
 bool rom=R_SUCCEEDED(romfsInit());size_t sockSize=w.newer?4*1024*1024:1024*1024;
 void *sock=memalign(0x1000,sockSize);
 bool soc=sock&&R_SUCCEEDED(socInit(sock,sockSize));
 if(!soc&&w.newer){free(sock);sockSize=1024*1024;sock=memalign(0x1000,sockSize);soc=sock&&R_SUCCEEDED(socInit(sock,sockSize));}
 s32 uiPriority=0x30;svcGetThreadPriority(&uiPriority,CUR_THREAD_HANDLE);net_set_ui_priority(uiPriority);
 bool net=rom&&soc&&net_init("romfs:/ca-bundle")==0;
 Thread thread=NULL;
 if(net){
  atomic_init(&w.ready,false);atomic_init(&w.done,false);atomic_init(&w.stop,false);atomic_init(&w.cancel,false);
  thread=threadCreate(worker_main,&w,768*1024,0x31,0,false);
 }
 if(rom)reload_web_sources(thread?"":"Network/runtime setup failed");
 else note("Source files unavailable");
 logline(thread?"Network ready":"Setup failed");
 while(aptMainLoop()){
  hidScanInput();u32 down=hidKeysDown(),held=hidKeysHeld();if((down&KEY_START)||aptShouldClose())break;
  if(thread&&!aptShouldClose()){complete();if(!busy&&deferredDown){down|=deferredDown;held|=deferredHeld;deferredDown=0;}input(down,held);}
  if(aptShouldClose())break;
  if(thread){maybe_prefetch();maybe_cover();}
  if(panDirty)lastMotion=net_now();
  if(progressPending&&screen==READING&&!panDirty&&net_now()-lastMotion>=500)save_progress();
  /* Top screen can present at every VBlank; its bottom-screen
   * minimap is refreshed at 15 Hz while panning and once at rest. */
  uint64_t now=net_now();
  bool topChanged=dirty||panDirty;
  if(panDirty)bottomPending=true;
  bool bottomChanged=dirty||(bottomPending&&(!panDirty||now-bottomDrawTime>=67));
  if(topChanged||bottomChanged){
   if(topChanged){draw_top();if(aptShouldClose())break;}
   if(bottomChanged){draw_menu();bottomPending=false;bottomDrawTime=net_now();}
   gfxFlushBuffers();
   if(topChanged)gfxScreenSwapBuffers(GFX_TOP,false);
   if(bottomChanged)gfxScreenSwapBuffers(GFX_BOTTOM,false);
   if(panDirty&&!dirty&&screen==READING)scroll_sample(net_now());
   else if(scrollFrames)scroll_report();
   dirty=false;panDirty=false;
  }else if(scrollFrames)scroll_report();
  if(!aptShouldClose())gspWaitForVBlank();
 }
 if(aptShouldClose())logline("APT requested close");
 if(thread){atomic_store(&w.cancel,true);atomic_store(&w.stop,true);if(R_FAILED(threadJoin(thread,20000000000ULL))){logline("Worker shutdown timeout; exiting process");svcExitProcess();}threadFree(thread);}
 save_progress();reader_gpu_close();covers_clear();clear_prefetch();manga_image_free(&current);manga_image_free(&w.image);
 json_decref(webSources);json_decref(w.result);json_decref(w.meta);json_decref(catalog);json_decref(chapters);json_decref(pages);
 if(net)net_exit();if(soc)socExit();free(sock);if(rom)romfsExit();
 gfxExit();logline("Clean exit");return 0;
}
