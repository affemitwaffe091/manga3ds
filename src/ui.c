#include "ui.h"
#include <stdio.h>
#include <string.h>
#include "ui_font.inc"
typedef unsigned Color;
typedef struct {unsigned char *p;int w,h,bpp,scale;} Surface;
typedef struct {const char *id,*name,*section,*latest,*label;Color bg,panel,raised,ink,muted,accent;unsigned cols,style;} Theme;
static const Theme themes[]={
 {"","Manga3DS","Choose a source","Sources","Native web reader",0x101923,0x1c2a38,0x25394a,0xf5f8fc,0x9caec0,0x62d6c6,2,0},
 {"mangadex","MangaDex","Popular titles","Latest updates","MANGA / DISCOVER",0x151515,0x242424,0x343434,0xfafafa,0xb7b7b7,0xff6740,4,1},
 {"atsu","Atsumaru","Most viewed","Recently added","DISCOVER / BROWSE",0x101114,0x1c1e23,0x282b33,0xf2f2f4,0xa2a8b5,0xa99bf8,3,2},
 {"mangadot","MangaDot","Most viewed","Latest releases","MANGA / SEARCH",0x101115,0x1c1d23,0x292a34,0xf6f5f7,0xb4aebc,0x8b7bfa,5,3},
 {"comix","Comix","Trending today","Recently updated","TRENDING",0x15161a,0x22242a,0x30333b,0xf5f5f8,0xa7aab2,0xf1a750,3,4},
 {"toonily","Toonily","Popular series","Latest updates","WEB COMICS",0x15151b,0x23232c,0x353540,0xf8f8fc,0xa9a9ba,0xe66ca5,2,5},
 {"nhentai","NHentai","Popular","Recent galleries","GALLERIES",0x171719,0x252527,0x343437,0xf5f5f5,0xb4b4ba,0xed477c,3,6},
 {"mgeko","Mgeko","Catalogue","Latest","UNAVAILABLE",0x15181c,0x252b30,0x333e47,0xf5f5fa,0xb4bdc8,0x73ac94,3,2},
 {"mangafire","MangaFire","Catalogue","Latest","UNAVAILABLE",0x18171a,0x2a272b,0x3c353d,0xf5f5fa,0xc0b4c0,0xf3935d,3,2}
};
static const char *str(json_t *j,const char *k){const char *s=json_string_value(json_object_get(j,k));return s?s:"";}
static const Theme *theme(json_t *j){const char *id=str(j,"id");for(unsigned i=1;i<sizeof themes/sizeof *themes;i++)if(!strcmp(id,themes[i].id))return themes+i;return themes;}
static const Theme *active(const MangaUI *u){return u->screen?theme(u->source):themes;}
static unsigned nrows(const MangaUI *u){return json_array_size(u->rows);}
static json_t *row(const MangaUI *u,unsigned i){return json_array_get(u->rows,i);}
static void subpixel(Surface s,int x,int y,int k,Color c){if((unsigned)x>=(unsigned)s.w||(unsigned)y>=(unsigned)s.h||(unsigned)k>=(unsigned)s.scale)return;size_t i=((size_t)x*s.scale+k)*s.h+s.h-1-y;if(s.bpp==3){unsigned char *p=s.p+3*i;p[0]=c;p[1]=c>>8;p[2]=c>>16;}else ((uint16_t*)s.p)[i]=((c>>19)<<11)|(((c>>10)&63)<<5)|((c>>3)&31);}
static void pixel(Surface s,int x,int y,Color c){for(int k=0;k<s.scale;k++)subpixel(s,x,y,k,c);}
static Color readpixel(Surface s,int x,int y,int k){size_t i=((size_t)x*s.scale+k)*s.h+s.h-1-y;if(s.bpp==3){unsigned char *p=s.p+3*i;return (p[2]<<16)|(p[1]<<8)|p[0];}uint16_t p=((uint16_t*)s.p)[i];return ((p>>11)*255/31<<16)|(((p>>5)&63)*255/63<<8)|((p&31)*255/31);}
static void rect(Surface s,int x,int y,int w,int h,Color c){int x1=x+w,y1=y+h;if(x<0)x=0;if(y<0)y=0;if(x1>s.w)x1=s.w;if(y1>s.h)y1=s.h;for(int xx=x;xx<x1;xx++)for(int yy=y;yy<y1;yy++)pixel(s,xx,yy,c);}
static void border(Surface s,int x,int y,int w,int h,Color c){rect(s,x,y,w,1,c);rect(s,x,y+h-1,w,1,c);rect(s,x,y,1,h,c);rect(s,x+w-1,y,1,h,c);}
static Color mix(Color bg,Color fg,unsigned a){Color r=0;for(int sh=0;sh<=16;sh+=8)r|=((((bg>>sh)&255)*(255-a)+((fg>>sh)&255)*a)/255)<<sh;return r;}
typedef struct {const unsigned char *width,*bits,*wide;unsigned w,h;} Font;
static const Font fonts[]={{small_width,small_bits,small_wide,16,15},{body_width,body_bits,body_wide,19,18},{heading_width,heading_bits,heading_wide,26,24}};
static unsigned codepoint(const char **s){const unsigned char *p=(const unsigned char*)*s;unsigned c=*p++;if(c>=0xc2&&c<=0xdf&&(*p&0xc0)==0x80){c=((c&31)<<6)|(*p++&63);}else if(c>=0xe0){while((*p&0xc0)==0x80)p++;c='?';}if(c<32||c>255)c='?';*s=(const char*)p;return c-32;}
static void glyph(Surface s,int x,int y,unsigned c,unsigned f,Color color,int right){Font a=fonts[f];unsigned stride=a.w*s.scale;const unsigned char *p=(s.scale==2?a.wide:a.bits)+c*stride*a.h;for(unsigned i=0;i<stride;i++)for(unsigned j=0;j<a.h;j++){int xx=x+i/s.scale,yy=y+j,k=i%s.scale;unsigned alpha=p[j*stride+i];if(alpha&&xx<right&&xx>=0&&yy>=0&&xx<s.w&&yy<s.h)subpixel(s,xx,yy,k,mix(readpixel(s,xx,yy,k),color,alpha));}}
static void text(Surface s,int x,int y,int w,const char *t,unsigned f,Color c){int xx=x;while(*t){unsigned k=codepoint(&t),adv=fonts[f].width[k];if(xx+(int)adv>x+w)break;glyph(s,xx,y,k,f,c,x+w);xx+=adv;}}
static void wrap(Surface s,int x,int y,int w,const char *t,unsigned f,Color c,unsigned lines){for(unsigned l=0;l<lines&&*t;l++){while(*t==' ')t++;if(!*t)break;const char *p=t,*last=t;int width=0;while(*p){const char *q=p;unsigned a=codepoint(&p);if(width+fonts[f].width[a]>(unsigned)w){p=q;break;}width+=fonts[f].width[a];if(*p==' ')last=p;}if(p==t){codepoint(&p);}else if(*p&&last>t)p=last;char b[512];size_t n=p-t;if(n>=sizeof b)n=sizeof b-1;memcpy(b,t,n);b[n]=0;text(s,x,y+l*(fonts[f].h-1),w,b,f,c);t=p;}}
static void header(Surface s,const Theme *t,const char *tag){rect(s,0,0,s.w,40,t->panel);rect(s,0,0,4,40,t->accent);text(s,12,5,s.w-24,t->name,2,t->ink);text(s,s.w-132,13,122,tag,0,t->muted);rect(s,0,39,s.w,1,t->raised);}
static void pill(Surface s,const Theme *t,int x,int y,int w,int h,const char *label,bool on){rect(s,x,y,w,h,on?t->accent:t->panel);text(s,x+6,y+(h-15)/2,w-12,label,0,on?0x101114:t->ink);}
static void mark(Surface s,const Theme *t,int x,int y,int w,int h){rect(s,x,y,w,h,mix(t->panel,t->accent,30));for(int i=0;i<h;i+=14)rect(s,x,y+i,w,1,mix(t->panel,t->accent,65));int cx=x+w/2,cy=y+h/2,a=w<38?w/4:16;rect(s,cx-a-2,cy-13,a,26,t->accent);rect(s,cx+2,cy-13,a,26,t->accent);}
static void image_fit(Surface s,const MangaImage *im,int x,int y,int w,int h){if(!im||!im->rgb||!im->w||!im->h)return;unsigned dw=w,dh=(unsigned)((uint64_t)im->h*w/im->w);if(dh>(unsigned)h){dh=h;dw=(unsigned)((uint64_t)im->w*h/im->h);}if(!dw||!dh)return;x+=(w-dw)/2;y+=(h-dh)/2;for(unsigned j=0;j<dh;j++)for(unsigned i=0;i<dw*s.scale;i++){const uint8_t *p=im->rgb+3*((size_t)((uint64_t)j*im->h/dh)*im->w+(uint64_t)i*im->w/(dw*s.scale));subpixel(s,x+i/s.scale,y+j,i%s.scale,(p[0]<<16)|(p[1]<<8)|p[2]);}}
static void cover(Surface s,const Theme *t,const MangaUI *u,unsigned i,int x,int y,int w,int h){const MangaImage *im=u->cover?u->cover(i):NULL;if(im){rect(s,x,y,w,h,t->panel);image_fit(s,im,x,y,w,h);}else mark(s,t,x,y,w,h);}
static const char *state(json_t *j,bool adult){if(!json_is_true(json_object_get(j,"enabled")))return "Disabled";if(json_is_true(json_object_get(j,"adult"))&&!adult)return "18+ locked";const char *s=str(j,"status");if(!strcmp(s,"blocked"))return "Unavailable";if(!strcmp(s,"partial"))return json_is_true(json_object_get(j,"adult"))?"18+ partial":"Partial";if(!strcmp(s,"catalogue"))return "Browse only";return "Available";}
/* The source picker is a two-column grid, not a row-major list.
 * Stop at the visible edges rather than wrapping into another row. */
unsigned ui_source_move(unsigned selected,unsigned count,int dx,int dy){
 if(!count)return 0;
 if(selected>=count)selected=count-1;
 if(dy<0){if(selected>=2)selected-=2;}
 else if(dy>0){if(count-selected>2)selected+=2;}
 else if(dx<0){if(selected%2)selected--;}
 else if(dx>0){if(!(selected%2)&&count-selected>1)selected++;}
 return selected;
}
unsigned ui_columns(const MangaUI *u){return u->screen==0?2:u->screen==1?active(u)->cols:1;}
unsigned ui_bottom_start(const MangaUI *u){unsigned n=u->screen==0?8:4;return u->selected/n*n;}
int ui_touch(const MangaUI *u,int x,int y){
 if(u->confirm)return y>=176?(x<160?UI_TOUCH_OPEN:UI_TOUCH_BACK):-1;
 if(u->screen==4){if(y>=20&&y<39&&x>=205)return UI_TOUCH_READER_MODE;if(y>=181&&y<211)return x<160?UI_TOUCH_BACK:UI_TOUCH_PICKER;return -1;}
 if(y>=208){if(u->screen==0)return x<160?UI_TOUCH_SETTINGS:UI_TOUCH_OPEN;return x<80?UI_TOUCH_BACK:x<160?UI_TOUCH_PICKER:x<240?UI_TOUCH_PREV:UI_TOUCH_NEXT;}
 if(u->screen==1&&active(u)->style==5&&y>=187&&y<208)return UI_TOUCH_MATURE;
 if(u->screen==2&&y>=32&&y<60&&x>=180)return UI_TOUCH_READER_MODE;
 if(u->screen==1&&y>=32&&y<60)return x<110?UI_TOUCH_MODE:UI_TOUCH_SEARCH;
 unsigned i=ui_bottom_start(u);
 if(u->screen==0){if(y<38||y>=182)return -1;i+=(unsigned)((y-38)/36)*2+(x>=160);}
 else{if(y<62||y>=186)return -1;i+=(unsigned)((y-62)/31);}
 return i<nrows(u)?(int)i:-1;
}
void ui_draw_top(const MangaUI *u,void *fb,unsigned width){
 if(!fb||(width!=400&&width!=800))return;Surface s={fb,400,240,3,width/400};const Theme *t=active(u);rect(s,0,0,400,240,t->bg);
 if(!u->screen){
  header(s,t,"SOURCE SELECT");text(s,14,47,370,"Choose your reading service",2,t->ink);
  text(s,14,76,365,"Each source has its own browsing interface.",1,t->muted);
  json_t *j=row(u,u->selected);const Theme *a=theme(j);
  rect(s,14,108,372,104,t->panel);rect(s,14,108,5,104,a->accent);
  mark(s,a,26,120,82,80);text(s,122,117,252,str(j,"name"),2,t->ink);
  text(s,122,146,250,state(j,u->adult),1,a->accent);
  wrap(s,122,168,250,*u->message?u->message:str(j,"detail"),0,t->muted,2);
  text(s,14,219,370,"D-pad / touch to choose   A to open   START to exit",0,t->muted);return;
 }
 header(s,t,t->label);
 if(u->screen==1){
  const char *title=!strcmp(u->mode,"search")?"Search results":!strcmp(u->mode,"latest")?t->latest:t->section;
  text(s,12,45,375,title,2,t->ink);
  unsigned cols=t->cols,start=u->selected/cols*cols;int gap=7,cardw=(376-(cols-1)*gap)/cols;
  if(t->style==5){
   for(unsigned k=0;k<2&&start+k<nrows(u);k++){
    unsigned i=start+k;int y=78+k*73;bool sel=i==u->selected;
    rect(s,12,y,376,66,sel?t->raised:t->panel);cover(s,t,u,i,18,y+5,44,56);
    text(s,73,y+3,300,"SERIES",0,t->accent);wrap(s,73,y+20,300,str(row(u,i),"name"),1,t->ink,2);
    if(sel)border(s,12,y,376,66,t->accent);
   }
  }else if(t->style==4){
   for(unsigned k=0;k<3&&start+k<nrows(u);k++){
    unsigned i=start+k;int y=76+k*48;bool sel=i==u->selected;rect(s,12,y,376,43,sel?t->raised:t->panel);if(sel)rect(s,12,y,3,43,t->accent);
    char rank[16];snprintf(rank,sizeof rank,"%02u",i+1);text(s,20,y+8,30,rank,2,t->accent);
    cover(s,t,u,i,52,y+3,28,37);wrap(s,87,y+3,286,str(row(u,i),"name"),1,t->ink,2);
   }
  }else{
   int h=t->style==3?112:126;
   for(unsigned k=0;k<cols&&start+k<nrows(u);k++){
    unsigned i=start+k;int x=12+k*(cardw+gap),y=78;bool sel=i==u->selected;
    rect(s,x,y,cardw,h+28,sel?t->raised:t->panel);cover(s,t,u,i,x+3,y+3,cardw-6,h-6);
    wrap(s,x+4,y+h,cardw-8,str(row(u,i),"name"),0,t->ink,2);
    if(sel)border(s,x,y,cardw,h+28,t->accent);
   }
  }
  if(!nrows(u))text(s,12,90,370,u->busy?"Loading catalogue...":"No titles found",1,t->muted);
  return;
 }
 json_t *m=json_array_get(json_object_get(u->catalog,"items"),u->title_index);
 text(s,12,46,375,u->screen==2?"Title details":"Reading chapter",2,t->ink);
 rect(s,12,80,100,142,t->panel);cover(s,t,u,u->title_index,15,83,94,136);
 wrap(s,124,80,262,str(m,"name"),2,t->ink,3);
 if(u->screen==2){const char *summary=str(u->chapters,"summary");char b[60];snprintf(b,sizeof b,"%u chapters available",nrows(u));text(s,124,151,262,b,1,t->accent);wrap(s,124,173,262,*summary?summary:str(row(u,u->selected),"name"),0,t->muted,3);}
 else {json_t *ch=json_array_get(json_object_get(u->chapters,"items"),u->chapter_index);wrap(s,124,151,262,str(ch,"name"),1,t->accent,2);wrap(s,124,190,262,str(ch,"credit"),0,t->muted,2);}
}
void ui_draw_bottom(const MangaUI *u,void *fb){
 if(!fb)return;Surface s={fb,320,240,2,1};const Theme *t=active(u);rect(s,0,0,320,240,t->bg);
 if(u->confirm){header(s,t,"SETTINGS");text(s,12,54,296,"Content settings",2,t->ink);wrap(s,12,90,296,"Enable age-restricted sources only if you meet the site's age requirements.",1,t->muted,4);pill(s,t,12,176,144,35,"A  Confirm",true);pill(s,t,164,176,144,35,"B  Cancel",false);return;}
 if(u->screen==4){
  rect(s,0,0,320,39,t->panel);char b[96];snprintf(b,sizeof b,"Page %u / %zu   %u%%   %s",u->reader_page+1,json_array_size(json_object_get(u->pages,"items")),u->view->zoom,u->gpu?"GPU":"CPU");text(s,8,2,304,b,1,t->ink);snprintf(b,sizeof b,"%s | %s | %s",u->rtl?"RTL":"LTR",u->wide?"800px":"400px",u->strip?"Fit width":u->view->fit_width?"Fit width":"Fit page");text(s,8,20,190,b,0,t->muted);pill(s,t,205,20,111,19,u->strip?"Strip  /  Page":"Page  /  Strip",u->strip);
  if(u->image)manga_view_preview(u->image,u->view,fb,u->wide?800:400);
  pill(s,t,4,181,150,29,"B  Back",false);pill(s,t,164,181,152,29,"SELECT  Sources",true);
  text(s,6,214,308,u->strip?"Up/Down scroll  L/R pages  L+R mode":"L/R pages  X/Y zoom  A rotate  ZL fit",0,t->muted);if(*u->message){rect(s,0,228,320,12,t->panel);text(s,5,225,310,u->message,0,t->accent);}return;
 }
 rect(s,0,0,320,32,t->panel);text(s,8,5,222,u->screen==0?"Web sources":u->screen==1?"Browse":"Chapters",2,t->ink);
 char b[64];snprintf(b,sizeof b,"%u / %u",nrows(u)?u->selected+1:0,nrows(u));text(s,244,10,70,b,0,t->muted);
 unsigned start=ui_bottom_start(u);
 if(u->screen==0){
  for(unsigned k=0;k<8&&start+k<nrows(u);k++){unsigned i=start+k;json_t *j=row(u,i);const Theme *a=theme(j);int x=5+(k%2)*159,y=38+(k/2)*36;bool sel=i==u->selected;
   rect(s,x,y,152,33,sel?t->raised:t->panel);rect(s,x,y,3,33,a->accent);text(s,x+8,y+1,140,str(j,"name"),1,t->ink);text(s,x+8,y+16,140,state(j,u->adult),0,a->accent);if(sel)border(s,x,y,152,33,t->accent);}
  pill(s,t,5,209,150,26,u->adult?"Y  Age settings: on":"Y  Age settings",false);pill(s,t,164,209,151,26,"A  Open source",true);
 }else{
  if(u->screen==1){pill(s,t,5,34,106,25,!strcmp(u->mode,"latest")?t->latest:t->section,false);pill(s,t,117,34,198,25,*u->query?u->query:"X  Search titles",false);}
  else {text(s,8,39,170,"Open chapter",1,t->muted);pill(s,t,180,34,136,25,u->strip?"X  Strip mode":"X  Page mode",u->strip);}
  for(unsigned k=0;k<4&&start+k<nrows(u);k++){unsigned i=start+k;int y=62+k*31;bool sel=i==u->selected;rect(s,5,y,310,28,sel?t->raised:t->panel);if(sel)rect(s,5,y,3,28,t->accent);
   const char *credit=str(row(u,i),"credit");if(*credit){text(s,12,y,296,str(row(u,i),"name"),1,t->ink);text(s,12,y+13,296,credit,0,t->muted);}else wrap(s,12,y,296,str(row(u,i),"name"),0,t->ink,2);
  }
  if(!nrows(u))wrap(s,8,75,304,*u->message?u->message:"No entries available",1,t->muted,4);
  pill(s,t,5,209,70,26,"B  Back",false);pill(s,t,80,209,76,26,"Sources",true);pill(s,t,162,209,73,26,"L  Prev",false);pill(s,t,240,209,75,26,"R  Next",false);
 }
 if(*u->message){rect(s,3,188,314,19,t->panel);text(s,8,189,304,u->message,0,t->accent);}else if(u->screen==1&&t->style==5){pill(s,t,5,187,310,20,u->mature?"ZL  NSFW content: On":"ZL  NSFW content: Off",u->mature);}else if(u->screen==1){char status[64];snprintf(status,sizeof status,"Catalogue page %u%s",u->source_page,u->more?"  |  More titles available":"");text(s,8,189,304,status,0,t->muted);}
}
