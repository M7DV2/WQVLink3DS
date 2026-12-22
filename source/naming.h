#ifndef NAMING_H
#define NAMING_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <errno.h>
static inline unsigned image_id(const char *s){unsigned n=0;int end=0;if(strncmp(s,"IMG_",4))return 0;const char *p=s+4;while(*p>='0'&&*p<='9'){if(n>9999999)return 0;n=n*10+(*p++-'0');end++;}return end>=4&&end<=8&&*p=='.'&&n?n:0;}
static inline int image_scan(const char *dir,unsigned *max){DIR*d=opendir(dir);if(!d)return errno==ENOENT;struct dirent *e;for(;;){errno=0;e=readdir(d);if(!e){int ok=!errno;closedir(d);return ok;}unsigned n=image_id(e->d_name);if(n>*max)*max=n;}}
typedef struct {unsigned next;} ImageNames;
static inline int image_names_init(ImageNames *a,const char *dir){char raw[512];unsigned max=0;a->next=0;if(snprintf(raw,sizeof raw,"%s/../captures",dir)>=(int)sizeof raw||!image_scan(dir,&max)||!image_scan(raw,&max)||max>=99999999)return 0;a->next=max+1;return 1;}
static inline int image_absent(const char *path){struct stat st;if(!stat(path,&st))return 0;return errno==ENOENT?1:-1;}
/* One scan per batch; reserve a name in RAM, never overwrite any existing file. */
static inline unsigned image_allocate(ImageNames *a,const char *dir){char p[600];while(a->next&&a->next<=99999999){unsigned n=a->next++;const char *suffix[]={".png",".jpg"};int occupied=0;for(int i=0;i<2;i++){if(snprintf(p,sizeof p,"%s/IMG_%04u%s",dir,n,suffix[i])>=(int)sizeof p)return 0;int r=image_absent(p);if(r<0)return 0;if(!r)occupied=1;}if(snprintf(p,sizeof p,"%s/../captures/IMG_%04u.wqv",dir,n)>=(int)sizeof p)return 0;int r=image_absent(p);if(r<0)return 0;if(!r)occupied=1;if(!occupied)return n;}return 0;}
#endif
