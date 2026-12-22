#include "color_photo.h"
#include "color.h"
#include "naming.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <dirent.h>
#include <jpeglib.h>
#define JPEG_LIMIT 65536u
struct decode {struct jpeg_decompress_struct c;struct jpeg_error_mgr e;jmp_buf jump;uint8_t *pixels;};
static void fatal(j_common_ptr c){struct decode *d=(struct decode *)c->client_data;longjmp(d->jump,1);}
static void warning(j_common_ptr c,int level){if(level<0)fatal(c);}
uint8_t *color_rgb(const uint8_t *data,size_t n,unsigned *w,unsigned *h){
 size_t off,len;unsigned width,height;if(!data||n>JPEG_LIMIT||!color_jpeg(data,n,&off,&len,&width,&height)||off||len!=n||width>640||height>480)return NULL;
 struct decode *d=calloc(1,sizeof(*d));if(!d)return NULL;d->c.err=jpeg_std_error(&d->e);d->e.error_exit=fatal;d->e.emit_message=warning;d->c.client_data=d;
 if(setjmp(d->jump)){jpeg_destroy_decompress(&d->c);free(d->pixels);free(d);return NULL;}
 jpeg_create_decompress(&d->c);jpeg_mem_src(&d->c,data,(unsigned long)n);if(jpeg_read_header(&d->c,TRUE)!=JPEG_HEADER_OK)fatal((j_common_ptr)&d->c);
 d->c.out_color_space=JCS_RGB;if(!jpeg_start_decompress(&d->c)||d->c.output_width!=width||d->c.output_height!=height||d->c.output_components!=3)fatal((j_common_ptr)&d->c);
 d->pixels=malloc((size_t)width*height*3);if(!d->pixels)fatal((j_common_ptr)&d->c);while(d->c.output_scanline<height){JSAMPROW row=d->pixels+(size_t)d->c.output_scanline*width*3;if(jpeg_read_scanlines(&d->c,&row,1)!=1)fatal((j_common_ptr)&d->c);}
 if(!jpeg_finish_decompress(&d->c))fatal((j_common_ptr)&d->c);
 jpeg_destroy_decompress(&d->c);uint8_t *p=d->pixels;free(d);*w=width;*h=height;return p;}
uint8_t *color_rgb_file(const char *path,unsigned *w,unsigned *h){FILE *f=fopen(path,"rb");if(!f)return NULL;uint8_t *data=malloc(JPEG_LIMIT+1);if(!data){fclose(f);return NULL;}size_t n=fread(data,1,JPEG_LIMIT+1,f);int ok=!ferror(f);fclose(f);uint8_t *p=ok?color_rgb(data,n,w,h):NULL;free(data);return p;}
static int same(const char *path,const uint8_t *p,size_t n){FILE*f=fopen(path,"rb");if(!f)return 0;uint8_t b[512];int equal=1;while(n){size_t k=n<sizeof b?n:sizeof b;if(fread(b,1,k,f)!=k||memcmp(b,p,k)){equal=0;break;}p+=k;n-=k;}equal=equal&&fgetc(f)==EOF&&!ferror(f);fclose(f);return equal;}
int color_save_jpeg_batch(ImageNames *names,const char *dir,unsigned session,unsigned index,const uint8_t *data,size_t n){unsigned w,h;uint8_t *p=color_rgb(data,n,&w,&h);if(!p)return 0;free(p);char path[256],tmp[264];DIR *d=opendir(dir);if(!d)return 0;struct dirent *e;while((e=readdir(d))){size_t k=strlen(e->d_name);if(k<4||k>32||strcmp(e->d_name+k-4,".jpg"))continue;if(snprintf(path,sizeof path,"%s/%s",dir,e->d_name)>=(int)sizeof path)continue;if(same(path,data,n)){closedir(d);return 2;}}closedir(d);
 if(!session||session>=9999||!index||index>100)return 0;
 unsigned id=image_allocate(names,dir);if(!id||snprintf(path,sizeof path,"%s/IMG_%04u.jpg",dir,id)>=(int)sizeof path)return 0;
 struct stat st;if(!stat(path,&st)||errno!=ENOENT)return 0;FILE *f;snprintf(tmp,sizeof tmp,"%s.tmp",path);f=fopen(tmp,"wb");if(!f)return 0;int ok=fwrite(data,1,n,f)==n;if(fclose(f))ok=0;if(ok&&rename(tmp,path))ok=0;if(!ok)remove(tmp);return ok;}

int color_save_jpeg(const char *dir,unsigned session,unsigned index,const uint8_t *data,size_t n){ImageNames names;image_names_init(&names,dir);return color_save_jpeg_batch(&names,dir,session,index,data,n);}
