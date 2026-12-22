/* Color protocol based on WQV Blink by Roger Braunstein (MIT),
 * firmware/wqv310/src/{frame,chunk,main}. See THIRD-PARTY-WQV-BLINK.txt. */
#include "color.h"
#include <string.h>
uint16_t color_crc(const uint8_t *p,size_t n){uint16_t c=0xffff;while(n--){c^=*p++;for(int i=0;i<8;i++)c=(uint16_t)((c>>1)^((c&1)?0x8408:0));}return c^0xffff;}
static int esc(uint8_t b){return b==0xc0||b==0xc1||b==0x7d;}
static int put(uint8_t b,uint8_t *o,size_t cap,size_t *k){if(cap-*k<(esc(b)?2u:1u))return 0;if(esc(b)){o[(*k)++]=0x7d;b^=0x20;}o[(*k)++]=b;return 1;}
size_t color_encode(uint8_t addr,uint8_t seq,const uint8_t *p,size_t n,uint8_t *out,size_t cap,unsigned bof){uint8_t d[1024];if(n>sizeof(d)-2||!bof||bof>=cap)return 0;d[0]=addr;d[1]=seq;if(n)memcpy(d+2,p,n);uint16_t c=color_crc(d,n+2);size_t k=bof;memset(out,0xc0,bof);for(size_t i=0;i<n+2;i++)if(!put(d[i],out,cap,&k))return 0;if(!put((uint8_t)c,out,cap,&k)||!put(c>>8,out,cap,&k)||k==cap)return 0;out[k++]=0xc1;return k;}
size_t color_decode(const uint8_t *p,size_t n,uint8_t *out,size_t cap){size_t i=0,k=0;while(i<n&&p[i]==0xff)i++;if(i==n||p[i]!=0xc0)return 0;while(i<n&&p[i]==0xc0)i++;if(n<2||p[n-1]!=0xc1)return 0;for(;i<n-1;i++){uint8_t b=p[i];if(b==0x7d){if(++i>=n-1)return 0;b=p[i]^0x20;if(!esc(b))return 0;}else if(b==0xc0||b==0xc1)return 0;if(k==cap)return 0;out[k++]=b;}if(k<4||color_crc(out,k-2)!=(uint16_t)(out[k-2]|out[k-1]<<8))return 0;return k-2;}
size_t color_stream_next(const uint8_t *p,size_t n,size_t *pos,uint8_t *out,size_t cap){
 size_t start=n;for(size_t i=*pos;i<n;i++){if(p[i]==0xc0){if(start==n||i==0||p[i-1]!=0xc0)start=i;}else if(p[i]==0xc1&&start!=n){size_t k=color_decode(p+start,i-start+1,out,cap);*pos=i+1;if(k)return k;start=n;}}*pos=n;return 0;
}
int color_model(const uint8_t *p,size_t n){if(n<32)return 0;if(!memcmp(p+15,"CASIO WIC 2411/IR",17))return 3;if(!memcmp(p+15,"CASIO WIC 2412/IR",17))return 10;return 0;}
static uint32_t be32(const uint8_t *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
int color_chunk(const uint8_t *p,size_t n,size_t *length,uint32_t *index,uint32_t *remaining,int *final){if(n<18||memcmp(p,"\x00\x20\x03\xff",4))return 0;uint32_t left=be32(p+14);size_t len=(size_t)p[8]*256+p[9];if(!left||!len||n-18>len)return 0;*length=len;*index=be32(p+10);*remaining=left-1;*final=!!(p[7]&0x80);return 1;}
/* Walk actual JPEG markers, not a blind search for FF D9 inside metadata. */
int color_jpeg(const uint8_t *p,size_t n,size_t *offset,size_t *length,unsigned *width,unsigned *height){size_t start=0;while(start+3<n&&memcmp(p+start,"\xff\xd8\xff\xe0",4))start++;if(start+3>=n)return 0;size_t i=start+2;int scan=0,seen_scan=0;unsigned w=0,h=0;while(i<n){if(p[i++]!=0xff){if(scan)continue;return 0;}while(i<n&&p[i]==0xff)i++;if(i==n)return 0;unsigned m=p[i++];if(scan&&(m==0||(m>=0xd0&&m<=0xd7)))continue;if(m==0xd9){if(!w||!h||!seen_scan)return 0;*offset=start;*length=i-start;*width=w;*height=h;return 1;}scan=0;if(m==0||m==0xd8||i+2>n)return 0;size_t z=(size_t)p[i]*256+p[i+1];if(z<2||z>n-i)return 0;if(m==0xc0||m==0xc1||m==0xc2){if(z<8)return 0;h=(unsigned)p[i+3]*256+p[i+4];w=(unsigned)p[i+5]*256+p[i+6];}if(m==0xda){scan=1;seen_scan=1;}i+=z;}return 0;}
