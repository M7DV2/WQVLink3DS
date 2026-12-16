#include <3ds.h>
#include <3ds/ipc.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>
#include <sys/stat.h>
#include "wqv.h"
#include "ui.h"
#define DIR "sdmc:/3ds/WQVLink3DS"
#define RXMAX 2048
#define RX_IDLE_MS 8
#define DATA_RETRIES 10
#define DATA_MAX 128
#ifndef WQV_DIAGNOSTICS
#define WQV_DIAGNOSTICS 0
#endif
/* IRU maps this page read-only for the caller after iruInit. */
static u32 *shared;
static Handle ev_rx,ev_tx;
static FILE *logfile;
static unsigned session;
static int initialized;
static int gap_ms=25, rx_ms=220, rx_flag=1;
static int current_gap, current_window;
static u64 ms_now(void){return svcGetSystemTick()/268123ULL;}
static void logmsg(const char *fmt,...){va_list a,b;va_start(a,fmt);va_copy(b,a);vprintf(fmt,a);if(logfile){vfprintf(logfile,fmt,b);}va_end(b);va_end(a);}
static void hexlog(const char *tag,const u8 *p,size_t n){FILE *f=logfile;if(!f)return;fprintf(f,"%s [%lu]:",tag,(unsigned long)n);for(size_t i=0;i<n;i++)fprintf(f," %02X",p[i]);fputc('\n',f);}
static int okay(Result r,const char *name){if(R_FAILED(r)){logmsg("%s: %08lX\n",name,(unsigned long)(u32)r);return 0;}return 1;}
static void close_ir(void){if(ev_rx){svcCloseHandle(ev_rx);ev_rx=0;}if(ev_tx){svcCloseHandle(ev_tx);ev_tx=0;}if(initialized){iruExit();initialized=0;}free(shared);shared=NULL;}
static int open_ir(void){shared=memalign(0x1000,0x1000);if(!shared)return 0;memset(shared,0,0x1000);
 if(!okay(iruInit(shared,0x1000),"iruInit"))goto fail;
 initialized=1;
 if(!okay(IRU_SetBitRate(3),"SetBitRate"))goto fail;
 u8 rate=0;if(!okay(IRU_GetBitRate(&rate),"GetBitRate")||rate!=3)goto fail;
 if(!okay(IRU_GetRecvFinishedEvent(&ev_rx),"Rx event")||!okay(IRU_GetSendFinishedEvent(&ev_tx),"Tx event"))goto fail;
 logmsg("IR opened, rate code %u\n",rate);return 1;
 fail:close_ir();return 0;
}
/* Use only one transfer at a time (IRU is half-duplex). No SD I/O between
 * StartSend and StartRecv. All captures are independent; never splice retries. */
static int send_frame(const u8 *raw,size_t len){
 svcClearEvent(ev_tx);
 if(!okay(IRU_StartSendTransfer((u8 *)raw,(u32)len),"StartSend"))return 0;
 Result w=svcWaitSynchronization(ev_tx,300000000LL);
 Result r=IRU_WaitSendTransfer();
 if(w!=0){logmsg("TX event timeout/error: %08lX\n",(unsigned long)(u32)w);return 0;}
 return okay(r,"WaitSend");
}
/* GetRecvTransferCount is documented IRU IPC 0x00070000 but is not
 * wrapped by libctru. Query only while a receive is outstanding. */
static Result recv_count(u32 *n){u32 *cmd=getThreadCommandBuffer();cmd[0]=IPC_MakeHeader(7,0,0);
 Result r=svcSendSyncRequest(iruGetServHandle());if(R_FAILED(r))return r;
 r=(Result)cmd[1];if(!R_FAILED(r))*n=cmd[2];return r;}
static int capture(u8 *out,size_t cap,int flag,int window){
 u32 n=0,last=0,peak=0;Result w=0,poll=0;
 u64 start=ms_now(),first=0,changed=start;const char *reason="deadline";
 svcClearEvent(ev_rx);
 /* shared remains read-only after iruInit; service owns its contents. */
 if(!okay(IRU_StartRecvTransfer(RXMAX,(u8)flag),"StartRecv"))return -1;
 if(flag){
  for(;;){
   w=svcWaitSynchronization(ev_rx,1000000LL);
   if(w==0){reason="event";break;}
   if((u32)w!=0x09401BFEu){reason="event wait error";break;}
   u64 now=ms_now();u32 cur=0;poll=recv_count(&cur);
   if(R_FAILED(poll)){reason="count unavailable"; /* bounded legacy event wait */
    int left=window-(int)(now-start);if(left>0)w=svcWaitSynchronization(ev_rx,(s64)left*1000000LL);break;}
   if(cur>peak)peak=cur;
   if(cur>RXMAX){reason="ring overflow";break;}
   if(cur!=last){if(!last&&cur)first=now-start;last=cur;changed=now;}
   /* Finish only after a quiet interval AND a complete expected frame is
    * possible (actual validation below). Wait out partial bursts until EOF. */
   if(cur&&now-changed>=RX_IDLE_MS&&((const volatile u8*)shared)[cur-1]==0xc1){reason="frame idle";break;}
   if(now-start>=(u64)window)break;
  }
 }else{w=svcWaitSynchronization(ev_rx,(s64)window*1000000LL);reason=w==0?"event":"deadline/error";}
 Result r=IRU_WaitRecvTransfer(&n);u64 elapsed=ms_now()-start;
 if(!R_FAILED(r)&&n<=RXMAX&&n<=cap&&peak<=RXMAX&&n)memcpy(out,shared,n);
 if(logfile)fprintf(logfile,"RX mode=%d wait=%08lX finish=%08lX poll=%08lX count=%lu peak=%lu first=%lums elapsed=%lums end=%s\n",flag,(unsigned long)(u32)w,(unsigned long)(u32)r,(unsigned long)(u32)poll,(unsigned long)n,(unsigned long)peak,(unsigned long)first,(unsigned long)elapsed,reason);
 if(R_FAILED(r)){okay(r,"WaitRecv");return -1;}
 if(n>RXMAX||n>cap||peak>RXMAX){logmsg("Invalid RX size / ring overflow\n");return -1;}
 if(n)hexlog("RX",out,n);
 return (int)n;
}
/* A frame may arrive in multiple bursts in one capture. Validate the full
 * escaped frame, and distinguish missing prefixes/EOF/checksums in the log. */
static int reply(const u8 *raw,int n,u8 addr,u8 ctrl,u8 *body,size_t cap){
 if(n<=0)return n;
 u8 tmp[RXMAX];int start=-1,invalid=0,other=0;
 for(int i=0;i<n;i++){
  if(raw[i]==0xc0)start=i;
  else if(raw[i]==0xc1&&start>=0){
   size_t k=wqv_decode(raw+start,(size_t)(i-start+1),tmp,sizeof(tmp));start=-1;
   if(k<2){invalid++;continue;}
   if(tmp[0]!=addr||tmp[1]!=ctrl){other++;if(logfile)fprintf(logfile,"Unexpected addr/control %02X/%02X expected %02X/%02X\n",tmp[0],tmp[1],addr,ctrl);continue;}
   if(k-2>cap){logmsg("Reply exceeds output buffer\n");return -1;}
   memcpy(body,tmp+2,k-2);return (int)k;
  }
 }
 if(logfile)fprintf(logfile,"No matching frame: bytes=%d invalid=%d other=%d unfinished=%d\n",n,invalid,other,start>=0);
 return 0;
}
static int transact(const u8 *msg,size_t n,u8 addr,u8 expected,u8 *out,size_t cap){
 u8 tx[64],raw[RXMAX];size_t len=wqv_encode(msg,n,tx,sizeof(tx));if(!len)return -1;
 svcSleepThread((s64)current_gap*1000000LL);
 hexlog("TX",tx,len); /* buffered, never flushed in turnaround */
 u64 t=ms_now();if(!send_frame(tx,len))return -1;
 u64 sent=ms_now();int got=capture(raw,sizeof(raw),rx_flag,current_window);
 if(logfile)fprintf(logfile,"Timing: gap=%dms TX/reap=%lums exchange=%lums expected=%02X/%02X\n",current_gap,(unsigned long)(sent-t),(unsigned long)(ms_now()-t),addr,expected);
 return reply(raw,got,addr,expected,out,cap);
}
static int exchange(u8 addr,u8 ctrl,const u8 *data,size_t n,u8 expected,u8 *out,size_t cap){u8 msg[32];if(n>sizeof(msg)-2)return -1;msg[0]=addr;msg[1]=ctrl;if(n)memcpy(msg+2,data,n);return transact(msg,n+2,addr,expected,out,cap);}
static int cancelled(void){hidScanInput();return (hidKeysHeld()&KEY_B)!=0||!aptMainLoop();}
static int discover(u8 *token){int initial=rx_flag;for(int i=0;i<16&&!cancelled();i++){rx_flag=(i/4)%2?1-initial:initial;int n=exchange(0xff,0xb3,NULL,0,0xa3,token,8);if(n==6){logmsg("Connection attempt %d: connected!\n",i+1);if(logfile)fprintf(logfile,"WATCH FOUND: %02X %02X %02X %02X\n",token[0],token[1],token[2],token[3]);return 1;}if(n<0){logmsg("Connection attempt %d: IR error\n",i+1);return 0;}logmsg("Connection attempt %d: no reply\n",i+1);}return 0;}
static int save_photo(const u8 *r,unsigned idx){char p[180],tmp[190];
 snprintf(p,sizeof(p),DIR "/captures/run%03u_%03u.wqv",session,idx);
 snprintf(tmp,sizeof(tmp),"%s.tmp",p);FILE *f=fopen(tmp,"wb");if(!f)return 0;
 size_t n=fwrite(r,1,WQV_RECORD,f);int c=fclose(f);
 if(n!=WQV_RECORD||c||rename(tmp,p)){remove(tmp);return 0;}
 logmsg("Received photo %u\n",idx);return 1;}
/* Partial records are never named .wqv: they are incomplete, not photos. */
static int save_partial(const u8 *r,size_t used,unsigned idx){
 if(!used)return 1;
 if(!WQV_DIAGNOSTICS){logmsg("Incomplete photo discarded: %lu bytes\n",(unsigned long)used);return 1;}
 char p[180];snprintf(p,sizeof(p),DIR "/captures/run%03u_%03u.partial",session,idx);
 FILE *f=fopen(p,"wb");if(!f){logmsg("Cannot save partial record\n");return 0;}
 size_t n=fwrite(r,1,used,f);int c=fclose(f);
 if(n!=used||c){logmsg("Partial record write failed\n");return 0;}
 logmsg("Saved partial photo %u: %lu verified bytes\n",idx,(unsigned long)used);return 1;
}
static int download(const u8 *token){const u8 addr=0x20;u8 msg[8],out[RXMAX],record[WQV_RECORD];memcpy(msg+2,token,4);msg[0]=0xff;msg[1]=0x93;msg[6]=addr;
 if(transact(msg,7,addr,0x63,out,sizeof(out))<2){logmsg("Address assignment failed\n");return 0;}
 int n=exchange(addr,0x11,NULL,0,0x01,out,sizeof(out));if(n<0)return 0;
 if(n==0)logmsg("No final handshake ACK; trying read-only request (known WQV-1 variant).\n");
 u8 b=1;if(exchange(addr,0x10,&b,1,0x21,out,sizeof(out))<2)return 0;
 n=exchange(addr,0x11,NULL,0,0x20,out,sizeof(out));if(n!=7||out[0]!=7||out[1]!=0xfa||out[2]!=0x1c||out[3]!=0x3d||out[4]>100){logmsg("Unexpected image metadata\n");return 0;}
 unsigned count=out[4];logmsg("Watch reports %u photos\n",count);if(!count)return 1;b=6;if(exchange(addr,0x32,&b,1,0x41,out,sizeof(out))<2)return 0;
 unsigned seq=0,index=0;size_t used=0;
 int preferred=rx_flag;unsigned retries=0;
 while(index<count&&!cancelled()){
 u8 get=(u8)(0x31+0x20*(seq%8)),ret=(u8)(0x40+2*((seq+1)%8));
 size_t remaining=(size_t)(count-index)*WQV_RECORD-used;
 int accepted=0;
 for(int attempt=0;attempt<DATA_RETRIES&&!cancelled();attempt++){
  /* Keep the successful receive mode; alternate only when a reply fails.
   * Preserve the 25 ms minimum turnaround observed to work on this watch.
   * First response took 283 ms in run004, so allow extra startup time. */
  rx_flag=(attempt%2)?1-preferred:preferred;
  current_gap=attempt>=6?80:attempt>=3?60:seq==0?50:gap_ms;
  current_window=seq==0?1000:(rx_ms>500?rx_ms:500);
  n=exchange(addr,get,NULL,0,ret,out,sizeof(out));
  if(n>3&&out[0]==5&&(size_t)(n-3)<=DATA_MAX&&(size_t)(n-3)<=remaining){accepted=1;preferred=rx_flag;break;}
  if(n<0){logmsg("IR service failure at frame %u; stopping\n",seq);save_partial(record,used,index+1);return 0;}
  retries++;
  logmsg("Frame %u attempt %d failed (result=%d); no bytes committed\n",seq,attempt+1,n);
 }
 if(!accepted){logmsg("Data stopped: frame %u, %u complete photos saved, %u failed attempts\n",seq,index,retries);save_partial(record,used,index+1);return 0;}
 for(int i=1;i<n-2;i++){record[used++]=out[i];if(used==WQV_RECORD){if(!save_photo(record,++index)){logmsg("SD write failed\n");return 0;}used=0;}}
 if(seq%8==0)logmsg("Frame %u accepted; %lu/%lu bytes\n",seq,(unsigned long)((size_t)index*WQV_RECORD+used),(unsigned long)((size_t)count*WQV_RECORD));
 seq++;}
 if(index!=count||used){save_partial(record,used,index+1);return 0;}
 logmsg("All data accepted: %u packets, %u failed attempts\n",seq,retries);
 current_gap=gap_ms;current_window=rx_ms;
 /* Termination only after all records have been saved. */
 n=exchange(addr,0x54,&b,1,0x61,out,sizeof(out));if(n<2)logmsg("Final ACK differs or missing; files kept.\n");
 n=exchange(addr,0x53,NULL,0,0x63,out,sizeof(out));if(n<2)logmsg("Disconnect ACK differs or missing.\n");return 1;}
static void run(int full){printf("\x1b[2JWaiting for your watch...\nKeep IR ports very close.\nHold B to cancel.\n");u8 token[8];
 if(save_logs){char p[160];snprintf(p,sizeof(p),DIR "/run%03u.log",session);logfile=fopen(p,"w");if(logfile)setvbuf(logfile,NULL,_IOFBF,16384);else printf("Cannot create diagnostic log; continuing.\n");}
 current_gap=gap_ms;current_window=rx_ms;rx_flag=1;
 logmsg("WQV Link 3DS 1.0.0 | %s | gap=%d RX=%d\n",full?"download":"discovery",gap_ms,rx_ms);
 bool isnew=false;APT_CheckNew3DS(&isnew);logmsg("New3DS: %d\n",isnew);
 int success=0;if(open_ir()){if(discover(token)){printf(full?"Receiving photos...\n":"Watch connected.\n");success=full?download(token):1;}close_ir();}
 if(full){unsigned skipped=0,failed=0;unsigned exported=export_run(session,&skipped,&failed);logmsg("New photos saved: %u | Duplicates skipped: %u | Export errors: %u\n",exported,skipped,failed);printf("\n%s\nNew photos saved: %u\nAlready saved: %u\n",success?"Download complete":"Download interrupted",exported,skipped);if(failed)printf("Photos needing PNG retry: %u\n",failed);printf("PNG folder: photos/\n");}
 if(!full){printf("%s\n",success?"Connection successful":"Watch not found. Try again.");}if(logfile)fclose(logfile);logfile=NULL;session=next_session();printf("Return watch to COM/PC to retry.\n");}
int main(void){gfxInitDefault();consoleInit(GFX_TOP,NULL);mkdir("sdmc:/3ds",0777);mkdir(DIR,0777);mkdir(DIR "/captures",0777);
 settings_load();
 printf("Preparing saved photos...\n");unsigned pending=sync_photos();if(pending)printf("Could not prepare %u photos.\n",pending);
 session=next_session();
 if(session==9999){printf("Photo numbering limit reached. Back up files.\n");}
 printf("WQV Link 3DS 1.0.0\nCOM > PC > REMOTE on watch.\nAlign IR ports, almost touching.\nX download / L gallery / R settings\nHold B to cancel during transfer.\nPhotos saved automatically to photos/.\n");
 const char *status="READY - SET WATCH TO REMOTE";
 while(aptMainLoop()){gspWaitForVBlank();hidScanInput();u32 k=ui_touch_home(hidKeysDown());if(k&KEY_START)break;
 if(k&KEY_Y){rx_ms=rx_ms==220?700:220;printf("Receive window %d ms\n",rx_ms);}
 if(k&KEY_R){ui_settings();status="READY - SET WATCH TO REMOTE";}
 else if(k&KEY_L){ui_gallery();status="READY - SET WATCH TO REMOTE";}
 else if(session<9999&&(k&KEY_X)){ui_home(rx_ms,1,"PLEASE KEEP DEVICES STILL");gfxFlushBuffers();gfxSwapBuffers();run(1);status="FINISHED - SEE TOP SCREEN";}
 else if(session>=9999)status="NUMBER LIMIT - BACK UP FILES";
 ui_home(rx_ms,0,status);gfxFlushBuffers();gfxSwapBuffers();}gfxExit();return 0;}
