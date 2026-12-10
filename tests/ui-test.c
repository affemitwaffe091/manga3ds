#include "../src/ui.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#define TOP (400u*240u*3u)
#define BOT (320u*240u*2u)
static unsigned char top[TOP+16],bottom[BOT+16];
static unsigned hash(const unsigned char *p,size_t n){unsigned h=2166136261u;for(size_t i=0;i<n;i++)h=(h^p[i])*16777619u;return h;}
int main(void){
 const char *ids[]={"mangadex","atsu","mangadot","comix","mgeko","toonily","mangafire","nhentai"};
 json_t *sources=json_array(),*rows=json_array(),*catalog=json_object(),*chapters=json_object(),*pages=json_object();
 for(unsigned i=0;i<8;i++){json_array_append_new(sources,json_pack("{s:s,s:s,s:b,s:s}","id",ids[i],"name",ids[i],"enabled",1,"status","ready"));json_array_append_new(rows,json_pack("{s:s,s:s}","name","A long title with accents: éàñ and multiple lines","credit","Test group"));}
 json_object_set(catalog,"items",rows);json_object_set(chapters,"items",rows);json_object_set(pages,"items",rows);
 MangaView view={100,0,0,0,1};MangaImage im={0};
 MangaUI u={.rows=sources,.mode="popular",.query="",.message="",.credit="",.catalog=catalog,.chapters=chapters,.pages=pages,.source_page=1,.view=&view,.image=&im};
 memset(top,0xa5,sizeof top);memset(bottom,0x5a,sizeof bottom);
 ui_draw_top(&u,top,400);ui_draw_bottom(&u,bottom);
 assert(ui_touch(&u,10,40)==0);assert(ui_touch(&u,200,40)==1);assert(ui_touch(&u,200,150)==7);
 assert(ui_touch(&u,10,220)==UI_TOUCH_SETTINGS);assert(ui_touch(&u,200,220)==UI_TOUCH_OPEN);
 unsigned hashes[8];
 u.screen=1;u.rows=rows;
 for(unsigned i=0;i<8;i++){u.source=json_array_get(sources,i);ui_draw_top(&u,top,400);ui_draw_bottom(&u,bottom);hashes[i]=hash(top,TOP);for(unsigned j=0;j<i;j++)assert(hashes[j]!=hashes[i]);}
 assert(ui_touch(&u,20,40)==UI_TOUCH_MODE);assert(ui_touch(&u,200,40)==UI_TOUCH_SEARCH);assert(ui_touch(&u,100,220)==UI_TOUCH_PICKER);
 for(unsigned sc=2;sc<=4;sc++){u.screen=sc;ui_draw_top(&u,top,400);ui_draw_bottom(&u,bottom);}
 assert(ui_touch(&u,260,195)==UI_TOUCH_PICKER);assert(ui_touch(&u,160,195)==UI_TOUCH_WIDE);
 for(unsigned i=0;i<16;i++){assert(top[TOP+i]==0xa5);assert(bottom[BOT+i]==0x5a);}
 json_decref(pages);json_decref(chapters);json_decref(catalog);json_decref(rows);json_decref(sources);
 puts("Graphical themes, touch actions and framebuffer bounds PASS");
}
