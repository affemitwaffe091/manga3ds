#ifndef MANGA_KEI_BINDINGS_H
#define MANGA_KEI_BINDINGS_H
#include "dex_aot.h"
#define SCHAPTER "Leu/kanade/tachiyomi/source/model/SChapter;"
static const DexProperty kei_chapter_properties[]={
 {SCHAPTER,"getUrl","Ljava/lang/String;","url"},
 {SCHAPTER,"getName","Ljava/lang/String;","name"},
 {SCHAPTER,"getChapter_number","F","chapterNumber"},
 {SCHAPTER,"getScanlator","Ljava/lang/String;","scanlator"},
 {SCHAPTER,"getDate_upload","J","dateUpload"},
 {SCHAPTER,"getMemo","Lkotlinx/serialization/json/JsonObject;","memo"}
};
#undef SCHAPTER
#define KEI_CHAPTER_PROPERTY_COUNT (sizeof(kei_chapter_properties)/sizeof(*kei_chapter_properties))
#endif
