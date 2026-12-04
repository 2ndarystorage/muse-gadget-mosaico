// SPDX-License-Identifier: Apache-2.0
#include "muse_photo_files.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/time.h>
#include <inttypes.h>
static bool photo_name(const char *n) {
    if(strlen(n)!=30 || strncmp(n,"photo-",6) || strcmp(n+26,".jpg"))return false;
    for(int i=6;i<26;i++)if(n[i]<'0'||n[i]>'9')return false;
    return true;
}
/* Scan rather than keeping a bounded list, so every saved photo is reachable. */
bool muse_photo_files_select(const char *dirpath,const char *current,int direction,char *name,int *position,int *total) {
    *total=0;*position=0;name[0]=0;
    DIR *dir=opendir(dirpath);if(!dir)return false;
    char chosen[48]="";struct dirent *e;*total=0;
    while((e=readdir(dir))) {
        if(!photo_name(e->d_name))continue;
        (*total)++;
        bool candidate=direction==0 || !current[0] || (direction>0?strcmp(e->d_name,current)<0:strcmp(e->d_name,current)>0);
        if(candidate && (!chosen[0] || (direction<0?strcmp(e->d_name,chosen)<0:strcmp(e->d_name,chosen)>0)))
            snprintf(chosen,sizeof(chosen),"%.30s",e->d_name);
    }
    rewinddir(dir);
    if(!chosen[0] && current[0])snprintf(chosen,sizeof(chosen),"%s",current);
    *position=1;
    while((e=readdir(dir)))if(photo_name(e->d_name) && strcmp(e->d_name,chosen)>0)(*position)++;
    closedir(dir);
    if(!chosen[0])return false;
    snprintf(name,48,"%s",chosen);return true;
}
bool muse_photo_files_save(const char *dirpath,const uint8_t *jpeg,size_t len) {
    int position,total;char latest[48];
    if(!jpeg || len<4 || len>153600 || jpeg[0]!=0xff || jpeg[1]!=0xd8 || jpeg[len-2]!=0xff || jpeg[len-1]!=0xd9)return false;
    uint64_t last=muse_photo_files_select(dirpath,"",0,latest,&position,&total)?strtoull(latest+6,NULL,10):0;
    struct timeval tv;gettimeofday(&tv,NULL);
    uint64_t id=(uint64_t)tv.tv_sec*1000000+tv.tv_usec;if(id<=last)id=last+1;
    char path[128],temp[132];
    snprintf(path,sizeof(path),"%s/photo-%020" PRIu64 ".jpg",dirpath,id);
    snprintf(temp,sizeof(temp),"%s.tmp",path);
    FILE *f=fopen(temp,"wb");if(!f)return false;
    bool ok=fwrite(jpeg,1,len,f)==len;
    if(fflush(f)!=0)ok=false;
    if(ok && fsync(fileno(f))!=0)ok=false;
    if(fclose(f)!=0)ok=false;
    if(ok && rename(temp,path)!=0)ok=false;
    if(!ok)unlink(temp);
    return ok;
}
