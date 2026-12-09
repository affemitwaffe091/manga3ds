#ifndef MANGA_CONTENT_PREFERENCE_H
#define MANGA_CONTENT_PREFERENCE_H
#include <stdbool.h>
bool content_preference_load(const char *path);
int content_preference_save(const char *path,bool enabled);
#endif
