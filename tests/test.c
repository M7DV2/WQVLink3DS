#include "../source/wqv.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){uint8_t out[2048],decoded[2048],p[258],record[WQV_RECORD]={0},pixels[14400];
 uint8_t discovery[]={0xff,0xb3},expected[]={0xc0,0xff,0xb3,0x01,0xb2,0xc1};
 assert(wqv_encode(discovery,2,out,sizeof(out))==sizeof(expected));assert(!memcmp(out,expected,sizeof(expected)));
 for(int i=0;i<258;i++)p[i]=(uint8_t)i;
 for(size_t i=2;i<=258;i++){size_t n=wqv_encode(p,i,out,sizeof(out));assert(n);assert(wqv_decode(out,n,decoded,sizeof(decoded))==i);assert(!memcmp(p,decoded,i));assert(!wqv_decode(out,n-1,decoded,sizeof(decoded)));}
 size_t n=wqv_encode(discovery,2,out,sizeof(out));out[2]^=1;assert(!wqv_decode(out,n,decoded,sizeof(decoded)));assert(!wqv_encode(discovery,2,out,5));
 uint8_t malformed[]={0xc0,0xff,0xb3,0x7d,0xc1,0xc1};assert(!wqv_decode(malformed,sizeof(malformed),decoded,sizeof(decoded)));
 record[29]=0xf0;wqv_pixels(record,pixels,1);assert(pixels[0]==255&&pixels[1]==0);wqv_pixels(record,pixels,0);assert(pixels[0]==0&&pixels[1]==255);
 puts("PASS: discovery bytes, all 257 frame lengths, escaping, checksum, bounds and pixel order");return 0;}
