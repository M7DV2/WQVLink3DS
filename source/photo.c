#include "photo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* Standalone grayscale PNG encoder, one stored DEFLATE block. No external
 * dependency; 8-bit grayscale samples retain all sixteen original levels. */
static void be32(uint8_t *p,uint32_t x){p[0]=x>>24;p[1]=x>>16;p[2]=x>>8;p[3]=x;}
static uint32_t crc(uint32_t c,const uint8_t *p,size_t n){while(n--){c^=*p++;for(int j=0;j<8;j++)c=(c>>1)^(0xedb88320u& (0u-(c&1u)));}return c;}
static int write_bytes(FILE*f,const void*p,size_t n){return !n||fwrite(p,1,n,f)==n;}
static int chunk(FILE*f,const char *type,const uint8_t*p,size_t n){uint8_t b[4];be32(b,(uint32_t)n);if(!write_bytes(f,b,4)||!write_bytes(f,type,4)||!write_bytes(f,p,n))return 0;be32(b,crc(crc(0xffffffffu,(const uint8_t*)type,4),p,n)^0xffffffffu);return write_bytes(f,b,4);}
int photo_read(const char *path,uint8_t record[WQV_RECORD]){FILE*f=fopen(path,"rb");if(!f)return 0;int ok=fread(record,1,WQV_RECORD,f)==WQV_RECORD&&fgetc(f)==EOF&&!ferror(f);fclose(f);return ok;}
int photo_png(const char *path,const uint8_t record[WQV_RECORD],int low){
 enum{RAW=120*121};uint8_t *pixels=malloc(14400),*z=malloc(RAW+11);if(!pixels||!z){free(pixels);free(z);return 0;}
 wqv_pixels(record,pixels,low);z[0]=0x78;z[1]=0x01;z[2]=1;z[3]=RAW&255;z[4]=RAW>>8;z[5]=(uint8_t)~z[3];z[6]=(uint8_t)~z[4];
 for(int y=0;y<120;y++){z[7+y*121]=0;memcpy(z+8+y*121,pixels+y*120,120);}free(pixels);
 uint32_t a=1,b=0;for(size_t i=7;i<7+RAW;i++){a=(a+z[i])%65521;b=(b+a)%65521;}be32(z+7+RAW,(b<<16)|a);
 const uint8_t sig[]={137,80,78,71,13,10,26,10},ihdr[]={0,0,0,120,0,0,0,120,8,0,0,0,0};
 char *tmp=malloc(strlen(path)+5);if(!tmp){free(z);return 0;}sprintf(tmp,"%s.tmp",path);FILE*f=fopen(tmp,"wb");int ok=0;
 if(f){ok=write_bytes(f,sig,8)&&chunk(f,"IHDR",ihdr,13)&&chunk(f,"IDAT",z,RAW+11)&&chunk(f,"IEND",NULL,0);if(fclose(f))ok=0;if(ok&&rename(tmp,path))ok=0;if(!ok)remove(tmp);}free(tmp);free(z);return ok;
}

/* Read the exact lossless PNG layout emitted by this application. Reject
 * malformed data and unrelated PNG encodings rather than guessing pixels. */
static uint32_t read_be32(const uint8_t *p){return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static int read_chunk(FILE *f,const char *type,uint8_t *data,size_t n){
 uint8_t h[8],c[4];return fread(h,1,8,f)==8&&read_be32(h)==n&&!memcmp(h+4,type,4)&&(!n||fread(data,1,n,f)==n)&&fread(c,1,4,f)==4&&read_be32(c)==(crc(crc(0xffffffffu,h+4,4),data,n)^0xffffffffu);
}
int photo_png_read(const char *path,uint8_t pixels[14400]){
 enum{RAW=120*121};const uint8_t sig[]={137,80,78,71,13,10,26,10},ihdr[]={0,0,0,120,0,0,0,120,8,0,0,0,0};
 uint8_t h[13],*z=malloc(RAW+11);if(!z)return 0;FILE *f=fopen(path,"rb");int ok=0;
 if(f){ok=fread(h,1,8,f)==8&&!memcmp(h,sig,8)&&read_chunk(f,"IHDR",h,13)&&!memcmp(h,ihdr,13)&&read_chunk(f,"IDAT",z,RAW+11)&&read_chunk(f,"IEND",NULL,0)&&fgetc(f)==EOF&&!ferror(f);fclose(f);}
 if(ok){ok=z[0]==0x78&&z[1]==1&&z[2]==1&&z[3]==(RAW&255)&&z[4]==(RAW>>8)&&z[5]==(uint8_t)~(RAW&255)&&z[6]==(uint8_t)~(RAW>>8);uint32_t a=1,b=0;for(size_t i=7;i<7+RAW;i++){a=(a+z[i])%65521;b=(b+a)%65521;}ok=ok&&read_be32(z+7+RAW)==((b<<16)|a);}
 if(ok){for(int y=0;y<120;y++){if(z[7+y*121]){ok=0;break;}memcpy(pixels+y*120,z+8+y*121,120);}}
 free(z);return ok;
}
