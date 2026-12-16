#include "wqv.h"
static int escaped(uint8_t b){return b==0xc0||b==0xc1||b==0x7d;}
size_t wqv_encode(const uint8_t *d,size_t n,uint8_t *o,size_t cap){
 if(n<2||n>WQV_FRAME_MAX-2||cap<2)return 0;
 unsigned sum=0;for(size_t i=0;i<n;i++)sum+=d[i];size_t k=0;o[k++]=0xc0;
 for(size_t i=0;i<n+2;i++){uint8_t b=i<n?d[i]:i==n?(uint8_t)(sum>>8):(uint8_t)sum;
 if(escaped(b)){if(k+2>=cap)return 0;o[k++]=0x7d;o[k++]=b^0x20;}else{if(k+1>=cap)return 0;o[k++]=b;}}
 o[k++]=0xc1;return k;
}
size_t wqv_decode(const uint8_t *in,size_t n,uint8_t *out,size_t cap){
 if(n<6||in[0]!=0xc0||in[n-1]!=0xc1)return 0;
 size_t k=0;for(size_t i=1;i<n-1;i++){uint8_t b=in[i];if(b==0x7d){if(++i>=n-1)return 0;b=in[i]^0x20;if(!escaped(b))return 0;}else if(b==0xc0||b==0xc1)return 0;if(k>=cap)return 0;out[k++]=b;}
 if(k<4)return 0;
 unsigned sum=0;for(size_t i=0;i<k-2;i++)sum+=out[i];
 if((uint16_t)sum!=((unsigned)out[k-2]<<8|out[k-1]))return 0;
 return k-2;
}
void wqv_pixels(const uint8_t r[WQV_RECORD],uint8_t *o,int low){for(size_t i=0;i<7200;i++){uint8_t b=r[i+29];o[2*i]=(uint8_t)(255-17*(low?b&15:b>>4));o[2*i+1]=(uint8_t)(255-17*(low?b>>4:b&15));}}
