#define _GNU_SOURCE
#include "../source/photo.h"
#include <assert.h>
#include <sys/mman.h>
#include <unistd.h>
#define main app_main
#include "../source/main.c"
#undef main
static u64 clock_ms,rx_start;
static u32 cmdbuf[16];static u8 pending[RXMAX],truth[2*WQV_RECORD];
static size_t pending_n,observed,offset;
static unsigned step,frame,attempt,reaps,discovery;
static int fault_mode,active,receive_flag;
static u8 *page;
#ifdef REAL_REPLAY
#include "real_replay.h"
#endif
static void prepare(u8 addr,u8 ctrl,const u8 *body,size_t len){u8 d[RXMAX];d[0]=addr;d[1]=ctrl;if(len)memcpy(d+2,body,len);pending_n=wqv_encode(d,len+2,pending,sizeof(pending));assert(pending_n);}
static void reset(int fault){clock_ms=rx_start=0;pending_n=observed=offset=0;step=frame=attempt=reaps=discovery=0;active=0;fault_mode=fault;current_gap=gap_ms;current_window=rx_ms;rx_flag=1;for(size_t i=0;i<sizeof(truth);i++)truth[i]=(u8)(i*17+i/128);
#ifdef REAL_REPLAY
 if(fault>=3)memcpy(truth,replay_truth,sizeof(replay_truth));
#endif
}
Result iruInit(u32 *p,u32 n){assert(n==4096);page=(u8*)p;assert(!mprotect(p,n,PROT_READ));return 0;}
void iruExit(void){assert(!active);assert(!mprotect(page,4096,PROT_READ|PROT_WRITE));page=NULL;}
Handle iruGetServHandle(void){return 7;}Result IRU_SetBitRate(u8 b){assert(b==3);return 0;}Result IRU_GetBitRate(u8 *b){*b=3;return 0;}Result IRU_GetRecvFinishedEvent(Handle*h){*h=1;return 0;}Result IRU_GetSendFinishedEvent(Handle*h){*h=2;return 0;}
Result IRU_StartSendTransfer(u8 *raw,u32 n){assert(!active);u8 d[64];size_t k=wqv_decode(raw,n,d,sizeof(d));assert(k>=2);u8 a=d[0],c=d[1];pending_n=0;static const u8 token[]={0x10,0x1f,0x02,0x1d};
 if(a==0xff&&c==0xb3){assert(k==2&&step==0);discovery++;prepare(0xff,0xa3,token,4);if(fault_mode==1&&discovery==1){memmove(pending,pending+4,pending_n-4);pending_n-=4;}return 0;}
 switch(step){case 0:assert(a==0xff&&c==0x93&&k==7&&d[6]==0x20&&!memcmp(d+2,token,4));prepare(0x20,0x63,NULL,0);break;
 case 1:assert(a==0x20&&c==0x11&&k==2);prepare(a,1,NULL,0);break;
 case 2:assert(c==0x10&&k==3&&d[2]==1);prepare(a,0x21,NULL,0);break;
 case 3:{assert(c==0x11&&k==2);u8 meta[]={7,0xfa,0x1c,0x3d,2};prepare(a,0x20,meta,5);break;}
 case 4:assert(c==0x32&&k==3&&d[2]==6);prepare(a,0x41,NULL,0);break;
 default:
  assert(a==0x20);
  if(offset==sizeof(truth)&&c==0x54){assert(k==3&&d[2]==6);prepare(a,0x61,NULL,0);step=99;return 0;}
  if(step==99){assert(c==0x53&&k==2);prepare(a,0x63,NULL,0);step=100;return 0;}
  assert(c==(u8)(0x31+0x20*(frame%8))&&k==2);attempt++;
#ifdef REAL_REPLAY
  if(fault_mode>=3&&frame<11){
   unsigned num=replay_counts[frame];
   if(attempt<=num || (fault_mode==4&&frame==10)){
    unsigned copy=(attempt-1)%num;
    pending_n=replay_sizes[frame][copy];
    memcpy(pending,replay_raw[frame][copy],pending_n);
    u8 body[RXMAX];size_t k=wqv_decode(pending,pending_n,body,sizeof(body));
    if(k==131&&body[0]==0x20&&body[1]==(u8)(0x40+2*((frame+1)%8))&&body[2]==5){
     assert(!memcmp(body+3,truth+offset,128));offset+=128;frame++;attempt=0;
    }
    return 0;
   }
   /* Frame 10 has no clean capture. A checksum-matching estimated payload
    * stands in for a hypothetical clean fourth hardware reply, NOT proof
    * that the watch will deliver one. */
  }
#endif
  if(fault_mode==2)return 0; /* permanent no response at frame zero */
  if(fault_mode==1&&(frame==0||frame==17)&&attempt==1)return 0;
  size_t len=sizeof(truth)-offset;if(len>128)len=128;u8 body[129];body[0]=5;memcpy(body+1,truth+offset,len);
  prepare(a,(u8)(0x40+2*((frame+1)%8)),body,len+1);
  if(fault_mode==1&&frame==1&&attempt==1){pending[pending_n-2]^=1;return 0;} /* retry checksum */
  offset+=len;frame++;attempt=0;return 0;
 }
 step++;return 0;
}
Result IRU_WaitSendTransfer(void){return 0;}
Result IRU_StartRecvTransfer(u32 n,u8 flag){assert(n==RXMAX&&!active);active=1;rx_start=clock_ms;observed=0;receive_flag=flag;return 0;}
static void advance(void){if(!active||!pending_n)return;u64 e=clock_ms-rx_start;size_t count=e<2?0:e<15&&pending_n>30?pending_n/2:pending_n;if(count>observed){assert(!mprotect(page,4096,PROT_READ|PROT_WRITE));memcpy(page,pending,count);assert(!mprotect(page,4096,PROT_READ));observed=count;}}
Result svcWaitSynchronization(Handle h,s64 ns){if(h==2)return 0;assert(active);clock_ms+=(u64)ns/1000000;advance();return !receive_flag&&observed==pending_n&&pending_n?0:(Result)0x09401BFE;}
Result IRU_WaitRecvTransfer(u32*n){assert(active);advance();*n=(u32)observed;active=0;reaps++;return 0;}
Result svcClearEvent(Handle h){(void)h;return 0;}Result svcCloseHandle(Handle h){(void)h;return 0;}void svcSleepThread(s64 ns){clock_ms+=(u64)ns/1000000;}
u64 svcGetSystemTick(void){return clock_ms*268123ULL;}u32 *getThreadCommandBuffer(void){return cmdbuf;}
Result svcSendSyncRequest(Handle h){assert(h==7&&active&&cmdbuf[0]==0x70000);advance();cmdbuf[1]=0;cmdbuf[2]=(u32)observed;return 0;}
static u32 ui_keys[8];static unsigned ui_key_len,ui_key_pos;static touchPosition touch;
void hidScanInput(void){}u32 hidKeysHeld(void){return 0;}u32 hidKeysDown(void){return ui_key_pos<ui_key_len?ui_keys[ui_key_pos++]:0;}bool aptMainLoop(void){return true;}void APT_CheckNew3DS(bool*p){*p=false;}void gfxInitDefault(void){}void consoleInit(int a,void*b){(void)a;(void)b;}void gspWaitForVBlank(void){}void gfxFlushBuffers(void){}void gfxSwapBuffers(void){}void gfxExit(void){}
static u8 framebuffer[320*240*3];
u8 *gfxGetFramebuffer(int screen,int side,uint16_t*w,uint16_t*h){(void)side;(void)w;(void)h;assert(screen==GFX_BOTTOM);return framebuffer;}
void hidTouchRead(touchPosition*p){*p=touch;}
static void verify(unsigned runid){char p[200];u8 r[WQV_RECORD];for(unsigned i=0;i<2;i++){snprintf(p,sizeof(p),DIR "/captures/run%03u_%03u.wqv",runid,i+1);FILE*f=fopen(p,"rb");assert(f);assert(fread(r,1,sizeof(r),f)==sizeof(r)&&fgetc(f)==EOF);fclose(f);assert(!memcmp(r,truth+i*WQV_RECORD,sizeof(r)));}}
int main(void){mkdir("sdmc:",0777);mkdir("sdmc:/3ds",0777);mkdir(DIR,0777);mkdir(DIR "/captures",0777);
 keep_wqv=1;logfile=tmpfile();assert(logfile);u8 token[8];for(int f=0;f<=2;f++){reset(f);session=(unsigned)f+1;assert(open_ir());assert(discover(token));int ok=download(token);close_ir();if(f<2){assert(ok&&step==100&&offset==sizeof(truth));verify(session);unsigned skipped,failed;assert(export_run(session,&skipped,&failed)==(f?0u:2u));assert(skipped==(f?2u:0u)&&failed==0);printf("PASS simulated %s: %u packets, two exact records, %u RX reaps\n",f?"loss / split bursts / checksum retry":"clean transfer",frame,reaps);}else{assert(!ok&&offset==0&&attempt==DATA_RETRIES);puts("PASS persistent frame-zero timeout: bounded retries, no data committed");}}
 /* A changed header must not create another copy; recover missing LOW PNG. */
 session=5;u8 changed[WQV_RECORD];memcpy(changed,truth,WQV_RECORD);changed[0]^=0xff;
 assert(save_photo(changed,1));assert(!remove(DIR "/photos/run001_001.png"));
 unsigned skipped,failed;assert(export_run(session,&skipped,&failed)==0&&skipped==1&&failed==0);
 assert(!fopen(DIR "/captures/run005_001.wqv","rb"));
 FILE *recovered=fopen(DIR "/photos/run001_001.png","rb");assert(recovered);fclose(recovered);
 puts("PASS duplicate payload with changed header, missing PNG regenerated, original preserved");
 assert(!remove(DIR "/photos/run001_002.png"));assert(sync_photos()==0);assert(sync_photos()==0);verify(1);puts("PASS automatic legacy photo recovery and repeat startup preservation");
 u8 partial[]={0x1e,0x2e,0x2a,2,0x28,0xc1},valid[]={0xc0,0xff,0xa3,0x10,0x1e,0x2e,0x2a,2,0x28,0xc1};assert(!reply(partial,sizeof(partial),0xff,0xa3,token,sizeof(token)));assert(reply(valid,sizeof(valid),0xff,0xa3,token,sizeof(token))==6);puts("PASS replay of run015 partial and full discovery replies");
#ifdef REAL_REPLAY
 for(int f=3;f<=4;f++){
  reset(f);session=(unsigned)f+1;assert(open_ir());assert(discover(token));int ok=download(token);close_ir();
  if(f==3){assert(ok&&offset==sizeof(truth)&&frame==113);verify(session);puts("PASS actual run004 first 11 packet groups, hypothetical clean fourth reply, and simulated continuation to two exact records");}
  else{assert(!ok&&offset==1280&&frame==10&&attempt==DATA_RETRIES);char p[200];snprintf(p,sizeof(p),DIR "/captures/run%03u_001.partial",session);FILE *file=fopen(p,"rb");if(WQV_DIAGNOSTICS){assert(file);u8 partial_record[1280];assert(fread(partial_record,1,sizeof(partial_record),file)==sizeof(partial_record)&&fgetc(file)==EOF);fclose(file);assert(!memcmp(partial_record,truth,sizeof(partial_record)));}else assert(!file);snprintf(p,sizeof(p),DIR "/captures/run%03u_001.wqv",session);assert(!fopen(p,"rb"));puts("PASS actual run004 persistent frame-10 errors: 10 attempts, 1280 verified bytes received, no fake full photo");}
 }
#endif
 ui_home(220,0,"READY");assert(framebuffer[0]||framebuffer[1]||framebuffer[2]);touch.px=50;touch.py=100;assert(ui_touch_home(KEY_TOUCH)&KEY_X);touch.py=130;assert(ui_touch_home(KEY_TOUCH)&KEY_L);touch.px=200;assert((ui_touch_home(KEY_TOUCH)&(KEY_L|KEY_A))==KEY_L);touch.py=165;assert(ui_touch_home(KEY_TOUCH)&KEY_Y);touch.py=195;assert(ui_touch_home(KEY_TOUCH)&KEY_R);
 assert(next_session()>=2);ui_keys[0]=KEY_Y;ui_keys[1]=KEY_A;ui_keys[2]=KEY_B;ui_key_len=3;ui_key_pos=0;ui_gallery();assert(ui_key_pos==3);puts("PASS host framebuffer drawing, touch hitboxes, gallery controls / exit and capture session numbering");
 fclose(logfile);logfile=NULL;
 if(!WQV_DIAGNOSTICS){session=next_session();unsigned id=session;reset(0);run(1);char p[200];snprintf(p,sizeof(p),DIR "/run%03u.log",id);assert(!fopen(p,"rb"));assert(logfile==NULL);assert(save_partial(truth,128,1));snprintf(p,sizeof(p),DIR "/captures/run%03u_001.partial",session);assert(!fopen(p,"rb"));puts("PASS normal download creates no disk log or incomplete capture");}
 /* Test preferences and PNG-only operation without changing legacy originals. */
 save_logs=0;keep_wqv=1;ui_keys[0]=KEY_X;ui_keys[1]=KEY_Y;ui_keys[2]=KEY_B;ui_key_len=3;ui_key_pos=0;ui_settings();assert(save_logs==1&&keep_wqv==0&&ui_key_pos==3);assert(settings_save());save_logs=0;keep_wqv=1;settings_load();assert(save_logs==1&&keep_wqv==0);
 session=next_session();u8 novel[WQV_RECORD];memcpy(novel,truth,WQV_RECORD);novel[29]^=0xff;assert(save_photo(novel,1));assert(export_run(session,&skipped,&failed)==1&&failed==0);char rawpath[200],pngpath[200];snprintf(rawpath,sizeof(rawpath),DIR "/captures/run%03u_001.wqv",session);snprintf(pngpath,sizeof(pngpath),DIR "/photos/run%03u_001.png",session);assert(!fopen(rawpath,"rb"));u8 pix[14400],expected[14400];assert(photo_png_read(pngpath,pix));wqv_pixels(novel,expected,1);assert(!memcmp(pix,expected,sizeof(pix)));
 ui_keys[0]=0;ui_keys[1]=KEY_B;ui_key_len=2;ui_key_pos=0;ui_gallery();assert(ui_key_pos==2);session=next_session();assert(save_photo(novel,1));assert(export_run(session,&skipped,&failed)==0&&skipped==1&&failed==0);keep_wqv=1;session=next_session();assert(save_photo(novel,1));assert(export_run(session,&skipped,&failed)==0&&skipped==1&&failed==0);assert(photo_read(rawpath,novel));assert(!remove(rawpath));assert(!remove(pngpath));keep_wqv=1;session=next_session();unsigned logid=session;reset(0);run(1);char logpath[200];snprintf(logpath,sizeof(logpath),DIR "/run%03u.log",logid);FILE*lf=fopen(logpath,"r");assert(lf);fclose(lf);puts("PASS persistent settings, PNG-only exact pixels, PNG-only duplicates, optional original recovery and disk logs");
 return 0;}
