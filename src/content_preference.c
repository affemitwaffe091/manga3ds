#include "content_preference.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
/* An absent, truncated or unrecognized record is always safe-only. */
static const char marker[]="Manga3DS content opt-in v1\n";
bool content_preference_load(const char *path){
 FILE *f=fopen(path,"rb");if(!f)return false;
 char b[sizeof marker];
 bool ok=fread(b,1,sizeof b,f)==sizeof marker-1&&!ferror(f)&&
         !memcmp(b,marker,sizeof marker-1);
 fclose(f);return ok;
}
int content_preference_save(const char *path,bool enabled){
 if(!enabled)return unlink(path)==0||errno==ENOENT?0:-1;
 if(content_preference_load(path))return 0;
 char tmp[512];int n=snprintf(tmp,sizeof tmp,"%s.tmp",path);
 if(n<0||n>=(int)sizeof tmp)return -1;
 FILE *f=fopen(tmp,"wb");if(!f)return -1;
 bool ok=fwrite(marker,1,sizeof marker-1,f)==sizeof marker-1&&fflush(f)==0;
 int closed=fclose(f);
 if(ok&&!closed&&(unlink(path)==0||errno==ENOENT)&&rename(tmp,path)==0&&content_preference_load(path))return 0;
 unlink(tmp);return -1;
}
