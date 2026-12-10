#ifndef MANGA_UI_H
#define MANGA_UI_H
#include <jansson.h>
#include <stdbool.h>
#include "viewport.h"
typedef struct {
 unsigned screen,selected,source_page,reader_page,title_index,chapter_index;
 bool adult,mature,confirm,busy,wide,rtl,gpu,more,strip;
 const char *mode,*query,*message,*credit;
 json_t *source,*rows,*catalog,*chapters,*pages;
 MangaImage *image; MangaView *view;
 const MangaImage *(*cover)(unsigned);
} MangaUI;
unsigned ui_source_move(unsigned selected,unsigned count,int dx,int dy);
unsigned ui_columns(const MangaUI *u);
unsigned ui_bottom_start(const MangaUI *u);
int ui_touch(const MangaUI *u,int x,int y);
void ui_draw_top(const MangaUI *u,void *fb,unsigned width);
void ui_draw_bottom(const MangaUI *u,void *fb);
enum { UI_TOUCH_BACK=-2,UI_TOUCH_SEARCH=-3,UI_TOUCH_MODE=-4,UI_TOUCH_PREV=-5,UI_TOUCH_NEXT=-6,UI_TOUCH_PICKER=-7,UI_TOUCH_SETTINGS=-8,UI_TOUCH_MATURE=-9,UI_TOUCH_OPEN=-10,UI_TOUCH_READER_MODE=-11 };
#endif
