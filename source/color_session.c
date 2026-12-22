/* Session protocol adapted from WQV Blink by Roger Braunstein (MIT).
 * See THIRD-PARTY-WQV-BLINK.txt and COLOR-DEVELOPMENT.md. */
#include "color.h"
#include <string.h>
#include <stdlib.h>
#define LIMIT 65536u
#define MAX_PHOTOS 100u
#define CHECK(x) do {if(!(x)){note(s,"Protocol check failed at source line",__LINE__);goto fail;}}while(0)
typedef struct {const ColorIO *io;ColorFrame f;uint8_t port,watch,sid,upper,lower;unsigned window;int fatal;} State;
static int tx(State *s,uint8_t a,uint8_t c,const uint8_t *p,size_t n,unsigned bof){return !s->fatal&&!s->io->cancel(s->io->ctx)&&s->io->send(s->io->ctx,a,c,p,n,bof)>0;}
static int rx(State *s,unsigned ms){if(s->fatal||s->io->cancel(s->io->ctx))return 0;int r=s->io->recv(s->io->ctx,&s->f,ms);if(r<0)s->fatal=1;return r>0;}
static int prefix(State *s,const uint8_t *p,size_t n){return s->f.n>=n&&!memcmp(s->f.data,p,n);}
static int ack(State *s){return s->f.addr==s->watch&&(s->f.seq&15)==1&&!s->f.n;}
static int sendseq(State *s,int data,int up,int low,const uint8_t *p,size_t n){if(up)s->upper+=2;if(low)s->lower+=2;return tx(s,s->port,(uint8_t)((s->upper&15)*16+(data?(s->lower&15):1)),p,n,10);}
static int waitdata(State *s){for(unsigned j=0;j<11&&!s->io->cancel(s->io->ctx);j++){if(rx(s,s->window)){if(s->f.seq==0x53)return 0;if(s->f.addr==s->watch&&s->f.n)return 1;}if(!sendseq(s,0,0,0,NULL,0))return 0;}return 0;}
static int app_prefix(State *s){const uint8_t p[]={s->sid,3,0,0};return s->f.addr==s->watch&&prefix(s,p,sizeof p);}
static int iter(State *s){const uint8_t p[]={s->sid,3,1};return waitdata(s)&&s->f.n==3&&prefix(s,p,3)&&sendseq(s,0,1,0,NULL,0);}
static int append(uint8_t *b,size_t *used,const uint8_t *p,size_t n){if(n>LIMIT-*used)return 0;memcpy(b+*used,p,n);*used+=n;return 1;}
static void note(State *s,const char *msg,unsigned n){if(s->io->log)s->io->log(s->io->ctx,msg,n);}
static const uint8_t start_session[]={0x19, 0x36, 0x66, 0xBE, 0,    0x01, 0x01, 0x02, 0x82,
                                      0x01, 0x01, 0x83, 0x01, 0x3F, 0x84, 0x01, 0x0F, 0x85,
                                      0x01, 0x80, 0x86, 0x02, 0x80, 0x03, 0x08, 0x01, 0x07};
static const uint8_t irda_hi[]={0x01, 0,    0,    0,    0,    0x19, 0x36, 0x66, 0xbe, 0x01, 0x05, 0x00, 0x84,
                      0x25, 0x00, 0x51, 0x56, 0x31, 0x2d, 0x42, 0x4c, 0x49, 0x4e, 0x4b, 0x00};
static const uint8_t connect_str[]={0x0e, 0x03, 0x00, 0x00, 0x19, 0x36, 0x66, 0xbe, 0x01, 0x01,
                                    0x02, 0x82, 0x01, 0x01, 0x83, 0x01, 0x3f, 0x84, 0x01, 0x0f,
                                    0x85, 0x01, 0x80, 0x86, 0x02, 0x80, 0x03, 0x08, 0x01, 0x04};
static const uint8_t fw_ident[]={0x03, 0, 0x00, 0x00, 0x00, 0x11, 0x01, 0x30, 0x10, 0x04, 0x08, 0x00, 0x74, 0x03,
                       0x00, 0x00,    0x00, 0x00, 0x08, 0x00, 0x74, 0x03, 0x10, 0x00, 0x00, 0x00, 0x11, 0x66,
                       0x72, 0x3A,    0x31, 0x0D, 0x0A, 0x69, 0x64, 0x3A, 0x4C, 0x49, 0x4E, 0x4B, 0x20, 0x51,
                       0x57, 0x32,    0x34, 0x31, 0x31, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x0D, 0x0A};
static const uint8_t negotiate0[]={0x01, 0x00, 0x84, 0x00, 0x00, 0x01, 0x00,
                                                   0x05, 0x01, 0x00, 0x00, 0x00, 0x09};
static const uint8_t negotiate1[]={0x01, 0x00, 0x84, 0x00, 0x00, 0x01, 0x00, 0x05, 0x02,
                                                   0x00, 0x06, 0x00, 0x01, 0x06, 0x01, 0x01, 0x01};
static const uint8_t rinf_extra_data[]={0x00, 0x00, 0x10, 0xFF, 0xFF, 0x11, 0xFF, 0xFF};
static const uint8_t rcmd_extra_data[]={0x00, 0x00, 0x20, 0x00, 0x01, 0x00, 0x01};
static const uint8_t rimg_extra_data[]={0x00, 0x00, 0x00, 0x01, 0x01, 0x01, 0x08, 0x00, 0x06, 0x00, 0x02, 0x07, 0x08,
                                    0x00, 0x06, 0x00, 0x06, 0x40, 0x04, 0xB0, 0x05, 0x00, 0x03, 0xC0, 0x04, 0x00,
                                    0x03, 0x00, 0x03, 0x20, 0x02, 0x58, 0x02, 0x80, 0x01, 0xE0, 0x01, 0x40, 0x00,
                                    0xF0, 0x03, 0xC4, 0x20, 0x04, 0x01, 0xC4, 0x20, 0x05, 0x00, 0x00, 0x18, 0x00};
static const uint8_t rpl0_cmd[]={0,    0,    0x00, 0x00, 0x00, 0x20, 0x03, 0xFF, 0x00, 0x38, 0x10, 0xC1, 0x00, 0x34,
                                 0x58, 0x40, 0x00, 0x00, 0x00, 0x2E, 0x08, 0x00, 0x74, 0x03, 0x00, 0x00, 0x00, 0x00,
                                 0x08, 0x00, 0x74, 0x03, 0x10, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x08, 0x00, 0,
                                 0x00, 0x01, 0x52, 0x50, 0x4C, 0x30, 0x00, 0x00, 0x00, 0x0E, 0x01, 0x00, 0x00, 0x00,
                                 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
static int response(State *s,const char *name,const uint8_t *extra,size_t n,int shift){uint8_t r[128];if(!app_prefix(s)||s->f.n<44||memcmp(s->f.data+s->f.n-4,name,4)||n>sizeof(r)-52)return 0;memcpy(r,s->f.data,44);r[0]=3;r[1]=s->sid;r[43]=1;r[15]=0x40;r[24]=s->f.data[32];r[32]=s->f.data[24];r[9]=(uint8_t)(r[9]+shift);r[13]=(uint8_t)(r[13]+shift);r[19]=(uint8_t)(r[19]+shift);memcpy(r+44,"BDY0",4);r[48]=r[49]=r[50]=0;r[51]=(uint8_t)n;memcpy(r+52,extra,n);return sendseq(s,1,1,1,r,52+n);}
int color_transfer(const ColorIO *io,int model,unsigned window){
 if(!io||!io->send||!io->recv||!io->cancel||!io->photo||(model!=3&&model!=10))return 0;
 State state={.io=io,.window=window>1000?window:1000},*s=&state;
 uint8_t *buf=malloc(LIMIT);if(!buf)return 0;
 uint8_t d[128];unsigned count=0;size_t used=0;
 /* Fixed local token is distinct from the documented watch token. */
 const uint8_t local[]={0x0e,0x03,0x00,0x00};uint8_t remote[4];
 uint8_t hello[]={1,0x0e,3,0,0,255,255,255,255,1,0,0};
 int found=0;for(unsigned i=0;i<6;i++){hello[10]=(uint8_t)i;CHECK(tx(s,0xff,0x3f,hello,sizeof hello,11));if(rx(s,window)&&s->f.addr==0xfe&&s->f.seq==0xbf){int detected=color_model(s->f.data,s->f.n);if(detected&&detected!=model){note(s,"Wrong selected watch model; detected WQV",(unsigned)detected);goto fail;}if(detected==model&&s->f.n>=9&&s->f.data[0]==1&&!memcmp(s->f.data+5,local,4)){memcpy(remote,s->f.data+1,4);found=1;note(s,"Color connection established, attempt",i+1);break;}}note(s,"Color connection attempt failed",i+1);}CHECK(found);
 s->watch=0x20;s->port=0x21;memcpy(d,local,4);memcpy(d+4,start_session,sizeof start_session);memcpy(d+4,remote,4);d[8]=s->watch;
 CHECK(tx(s,0xff,0x93,d,4+sizeof start_session,10)&&rx(s,s->window));s->upper=1;s->lower=0;
 {const uint8_t a[]={0x80,3,1,0},b[]={0x80,3,2,1},c[]={0x83,4,1,0,0x0e};CHECK(sendseq(s,1,0,0,a,sizeof a)&&rx(s,s->window));CHECK(sendseq(s,1,1,1,b,sizeof b)&&rx(s,s->window)&&ack(s));CHECK(sendseq(s,1,0,1,c,sizeof c)&&rx(s,s->window)&&s->f.n>=2);s->sid=4;CHECK(sendseq(s,0,1,0,NULL,0));(void)rx(s,s->window);}
 note(s,"Reversing connection roles",0);
 {const uint8_t a[]={3,s->sid,0,0,1,0,0},b[]={0x83,s->sid,2,1};CHECK(sendseq(s,1,0,1,a,model==3?5:7));(void)rx(s,s->window);CHECK(sendseq(s,0,1,0,NULL,0));(void)rx(s,s->window);CHECK(sendseq(s,0,1,0,NULL,0));(void)rx(s,s->window);CHECK(sendseq(s,1,0,1,b,sizeof b));(void)rx(s,s->window);CHECK(sendseq(s,0,0,1,NULL,0));(void)rx(s,s->window);CHECK(tx(s,s->port,0x53,NULL,0,10));(void)rx(s,s->window);}
 s->watch=0xff;s->port=0xfe;s->lower=0;s->upper=1;
 CHECK(rx(s,5000)&&s->f.addr==0xff&&s->f.seq==0x3f&&s->f.n>=5&&s->f.data[0]==1&&!memcmp(s->f.data+1,remote,4));
 memcpy(d,irda_hi,sizeof irda_hi);memcpy(d+1,local,4);memcpy(d+5,remote,4);CHECK(tx(s,s->port,0xbf,d,sizeof irda_hi,10));
 found=0;for(unsigned i=0;i<8;i++){CHECK(rx(s,s->window));if(s->f.n>=11&&s->f.data[0]==1&&!memcmp(s->f.data+1,remote,4)&&s->f.data[10]==0xff){CHECK(color_model(s->f.data,s->f.n)==model);found=1;break;}}CHECK(found);
 CHECK(rx(s,s->window)&&s->f.seq==0x93&&s->f.n>=9&&prefix(s,remote,4)&&!memcmp(s->f.data+4,local,4));s->port=s->f.data[8];s->watch=(uint8_t)(s->port+1);
 memcpy(d,connect_str,sizeof connect_str);memcpy(d,local,4);memcpy(d+4,remote,4);CHECK(tx(s,s->port,0x73,d,sizeof connect_str,10));
 {const uint8_t a[]={0x80,1,1,0},b[]={0x81,0,0x81,0};CHECK(waitdata(s)&&prefix(s,a,sizeof a)&&sendseq(s,1,1,0,b,sizeof b));}
 found=0;unsigned negotiations=0;for(unsigned i=0;i<11;i++){CHECK(rx(s,s->window)&&s->f.addr==s->watch);if(s->f.n==5&&s->f.data[0]>0x80&&s->f.data[0]<=0x8f){s->sid=s->f.data[0]&15;uint8_t a[]={0x83,s->sid,0x81,0,0x0e};CHECK(sendseq(s,1,1,1,a,sizeof a));found=1;break;}else if(prefix(s,(const uint8_t[]){0,1,0x84},3)){CHECK(negotiations<2);CHECK(sendseq(s,1,1,1,negotiations?negotiate1:negotiate0,negotiations?sizeof negotiate1:sizeof negotiate0));negotiations++;}else if(ack(s)){CHECK(sendseq(s,0,0,0,NULL,0));}else goto fail;}CHECK(found);
 {const uint8_t a[]={s->sid,3,0,3},b[]={s->sid,3,0,0x0c};CHECK(rx(s,s->window)&&prefix(s,a,sizeof a)&&sendseq(s,0,1,0,NULL,0));CHECK(rx(s,s->window)&&prefix(s,b,sizeof b)&&sendseq(s,0,1,0,NULL,0));}
 note(s,"Receiving color photos",0);
 (void)rx(s,s->window);CHECK(sendseq(s,0,0,0,NULL,0));
 {const uint8_t a[]={s->sid,3,0,0,0,0x10};CHECK(waitdata(s)&&prefix(s,a,sizeof a)&&sendseq(s,0,1,0,NULL,0));CHECK(rx(s,s->window)&&ack(s));memcpy(d,fw_ident,sizeof fw_ident);d[1]=s->sid;CHECK(sendseq(s,1,0,1,d,sizeof fw_ident));}
 CHECK(iter(s)&&waitdata(s)&&response(s,"RIMG",rimg_extra_data,sizeof rimg_extra_data,0x20));
 CHECK(iter(s)&&waitdata(s)&&response(s,"RINF",rinf_extra_data,sizeof rinf_extra_data,-0x0c));
 CHECK(iter(s)&&waitdata(s)&&response(s,"RCMD",rcmd_extra_data,sizeof rcmd_extra_data,-0x0d));CHECK(iter(s));
 for(;;){CHECK(waitdata(s)&&app_prefix(s)&&s->f.n>=6);if(s->f.data[5]==0x30){CHECK(sendseq(s,0,1,0,NULL,0));/* Briefly service trailing ACKs; completed files are not invalidated by a missing disconnect. */for(unsigned i=0;i<4;i++){if(!rx(s,250)||s->f.seq==0x53)break;if(!ack(s)||!sendseq(s,0,0,0,NULL,0))break;}free(buf);return 1;}CHECK(count<MAX_PHOTOS&&s->f.data[5]==0x20&&s->f.n>=0x58&&memcmp(s->f.data+0x42,"FIL0",4)==0);
 uint8_t rpl[sizeof rpl0_cmd];memcpy(rpl,rpl0_cmd,sizeof rpl);rpl[0]=3;rpl[1]=s->sid;rpl[0x29]=s->f.data[0x31];memcpy(rpl+0x36,s->f.data+0x4c,12);
 used=0;CHECK(sendseq(s,0,1,0,NULL,0));CHECK(rx(s,s->window)&&app_prefix(s));CHECK(append(buf,&used,s->f.data+4,s->f.n-4));CHECK(sendseq(s,0,1,0,NULL,0));
 int final=0;uint32_t previous=0,previous_remaining=0;unsigned chunks=0;
 while(!final){CHECK(rx(s,s->window)&&app_prefix(s));size_t want=0,got=0;uint32_t index=0,remaining=0;CHECK(color_chunk(s->f.data+4,s->f.n-4,&want,&index,&remaining,&final));CHECK(chunks<1024&&(!chunks||(index==previous+1&&previous_remaining==remaining+1)));CHECK(!final||remaining==0);CHECK(final||remaining>0);previous=index;previous_remaining=remaining;chunks++;
 size_t off=22;for(;;){CHECK(s->f.n>=off&&s->f.n-off<=want-got);size_t len=s->f.n-off;CHECK(len&&append(buf,&used,s->f.data+off,len));got+=len;uint8_t more[]={3,s->sid,6};if(s->f.seq%15>8){CHECK(sendseq(s,1,1,1,more,sizeof more));}else CHECK(sendseq(s,0,1,0,NULL,0));if(got==want)break;CHECK(rx(s,s->window)&&app_prefix(s));off=4;}}
 size_t offset=0,length=0;unsigned w=0,h=0;CHECK(color_jpeg(buf,used,&offset,&length,&w,&h));CHECK(io->photo(io->ctx,buf+offset,length,w,h));note(s,"Received color photo",++count);
 CHECK(rx(s,s->window)&&ack(s)&&sendseq(s,1,0,1,rpl,sizeof rpl)&&iter(s));}
 fail:note(s,"Color protocol stopped; completed images kept",count);free(buf);return 0;
}
