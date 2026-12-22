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
#include "color.h"
#include "color_photo.h"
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
static int gap_ms=25, rx_flag=1;
static int current_gap, current_window;
static u64 ms_now(void){return svcGetSystemTick()/268123ULL;}
/* Presentation only: no protocol decisions depend on these values. */
static unsigned ui_received,ui_total,ui_attempt,ui_bytes;
static u64 ui_started,ui_last,ui_data_started;
static int ui_active,ui_connected;
/* Estimate only from validated payload progress; never influences IR timing. */
static unsigned remaining_seconds(u64 elapsed,unsigned done,unsigned total){
 if(!done||done>=total||elapsed<1000)return 0;
 u64 ms=elapsed*(total-done)/done;
 return ms>3599000?3600:(unsigned)((ms+999)/1000);
}
/* Fixed console rows; repaint a complete padded row only when it changes. */
#define STATUS_COLS 48
#define STATUS_ROWS 18
static char status_color[16];
static char status_cache[STATUS_ROWS][STATUS_COLS+1];
static void duration_text(char *out,size_t cap,unsigned long seconds){
 if(seconds>=3600)snprintf(out,cap,"%lu hr %02lu min %02lu sec",seconds/3600,seconds/60%60,seconds%60);
 else if(seconds>=60)snprintf(out,cap,"%lu min %02lu sec",seconds/60,seconds%60);
 else snprintf(out,cap,"%lu sec",seconds);
}
static void status_begin(void){
 ui_status_clear();status_color[0]=0;
 for(unsigned i=0;i<STATUS_ROWS;i++){memset(status_cache[i],' ',STATUS_COLS);status_cache[i][STATUS_COLS]=0;}
}
static void status_row(unsigned row,const char *color,const char *fmt,...){
 char text[STATUS_COLS+1],line[STATUS_COLS+1];va_list args;
 va_start(args,fmt);vsnprintf(text,sizeof(text),fmt,args);va_end(args);
 memset(line,' ',STATUS_COLS);memcpy(line,text,strlen(text));line[STATUS_COLS]=0;
 char *old=status_cache[row];
 if(row==2&&strcmp(status_color,color)){memset(old,0,STATUS_COLS);snprintf(status_color,sizeof(status_color),"%s",color);}
 if(!memcmp(old,line,STATUS_COLS))return;
 /* Avoid fragmented cursor moves and explicitly overwrite stale glyphs. */
 ui_status_row(row,line,!strcmp(color,"\x1b[32m")?0x07e0:!strcmp(color,"\x1b[33m")?0xffe0:!strcmp(color,"\x1b[31m")?0xf800:0xffff);
 memcpy(old,line,sizeof(line));
}
static void transfer_screen(const char *state,const char *color,int final,unsigned saved,unsigned skipped,unsigned failed){
 if(!ui_active)return;
 char duration[64],bar[25];
 status_row(0,""," WQV LINK 3DS                         %s",model_name(watch_model));
 status_row(2,color," %s",state);
 if(!final&&!ui_connected&&ui_attempt)status_row(4,""," Connection attempt %u",ui_attempt);
 else status_row(4,"", "");
 if(ui_total){unsigned pct=ui_bytes*100/(ui_total*WQV_RECORD);for(unsigned i=0;i<24;i++)bar[i]=i<pct*24/100?'#':'-';bar[24]=0;
 status_row(5,""," Photos received: %u / %u",ui_received,ui_total);status_row(6,""," [%s] %u%%",bar,pct);}
 else {if(ui_connected)status_row(5,""," Photos received: %u",ui_received);else status_row(5,"", "");status_row(6,"", "");}
 if(!final&&ui_total&&ui_bytes<ui_total*WQV_RECORD){
 unsigned eta=ui_data_started?remaining_seconds(ms_now()-ui_data_started,ui_bytes,ui_total*WQV_RECORD):0;
 if(eta==3600)status_row(8,""," Estimated remaining: over 1 hour");
 else if(eta){duration_text(duration,sizeof(duration),eta);status_row(8,""," Estimated remaining: %s",duration);}
 else status_row(8,""," Estimated remaining: calculating...");
 }else status_row(8,"", "");
 if(final){status_row(10,""," Saved: %u",saved);status_row(11,""," Duplicates: %u",skipped);status_row(12,""," Save errors: %u",failed);}
 duration_text(duration,sizeof(duration),(unsigned long)((ms_now()-ui_started)/1000));
 status_row(14,""," Elapsed: %s",duration);
 status_row(16,"","%s",final?" Return watch to transfer menu to retry.":" Keep IR ports close. Hold B to cancel.");
 gfxFlushBuffers();
}
static void transfer_update(void){u64 now=ms_now();if(now-ui_last<250)return;ui_last=now;transfer_screen(ui_connected?"WATCH CONNECTED":"SEARCHING FOR WATCH",ui_connected?"\x1b[32m":"\x1b[33m",0,0,0,0);}
static void logmsg(const char *fmt,...){if(!logfile)return;va_list a;va_start(a,fmt);vfprintf(logfile,fmt,a);va_end(a);}
static void hexlog(const char *tag,const u8 *p,size_t n){FILE *f=logfile;if(!f)return;fprintf(f,"%s [%lu]:",tag,(unsigned long)n);for(size_t i=0;i<n;i++)fprintf(f," %02X",p[i]);fputc('\n',f);}
static int okay(Result r,const char *name){if(R_FAILED(r)){logmsg("%s: %08lX\n",name,(unsigned long)(u32)r);return 0;}return 1;}
static void close_ir(void){if(ev_rx){svcCloseHandle(ev_rx);ev_rx=0;}if(ev_tx){svcCloseHandle(ev_tx);ev_tx=0;}if(initialized){iruExit();initialized=0;}free(shared);shared=NULL;}
static int open_ir_rate(u8 requested){shared=memalign(0x1000,0x1000);if(!shared)return 0;memset(shared,0,0x1000);
 if(!okay(iruInit(shared,0x1000),"iruInit"))goto fail;
 initialized=1;
 if(!okay(IRU_SetBitRate(requested),"SetBitRate"))goto fail;
 u8 rate=0;if(!okay(IRU_GetBitRate(&rate),"GetBitRate")||rate!=requested)goto fail;
 if(!okay(IRU_GetRecvFinishedEvent(&ev_rx),"Rx event")||!okay(IRU_GetSendFinishedEvent(&ev_tx),"Tx event"))goto fail;
 logmsg("IR opened, rate code %u\n",rate);return 1;
 fail:close_ir();return 0;
}
/* Use only one transfer at a time (IRU is half-duplex). No SD I/O between
 * StartSend and StartRecv. All captures are independent; never splice retries. */
static int open_ir(void){return open_ir_rate(3);}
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
   if(tmp[0]!=addr||(tmp[1]!=ctrl&&!(ctrl==0x61&&tmp[1]==0x43))){other++;if(logfile)fprintf(logfile,"Unexpected addr/control %02X/%02X expected %02X/%02X\n",tmp[0],tmp[1],addr,ctrl);continue;}
   if(k-2>cap){logmsg("Reply exceeds output buffer\n");return -1;}
   if(ctrl==0x61)logmsg("Close response accepted: %02X\n",tmp[1]);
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
static int discover(u8 *token){int initial=rx_flag;for(int i=0;i<16&&!cancelled();i++){ui_attempt=i+1;transfer_update();rx_flag=(i/4)%2?1-initial:initial;int n=exchange(0xff,0xb3,NULL,0,0xa3,token,8);if(n==6){logmsg("Connection attempt %d: connected!\n",i+1);if(logfile)fprintf(logfile,"WATCH FOUND: %02X %02X %02X %02X\n",token[0],token[1],token[2],token[3]);return 1;}if(n<0){logmsg("Connection attempt %d: IR error\n",i+1);return 0;}logmsg("Connection attempt %d: no reply\n",i+1);}return 0;}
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
 unsigned count=out[4];ui_total=count;transfer_update();logmsg("Watch reports %u photos\n",count);if(!count)return 1;b=6;if(exchange(addr,0x32,&b,1,0x41,out,sizeof(out))<2)return 0;
 unsigned seq=0,index=0;size_t used=0;ui_data_started=ms_now();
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
  current_window=seq==0?1000:(receive_window>500?receive_window:500);
  n=exchange(addr,get,NULL,0,ret,out,sizeof(out));
  if(n>3&&out[0]==5&&(size_t)(n-3)<=DATA_MAX&&(size_t)(n-3)<=remaining){accepted=1;preferred=rx_flag;break;}
  if(n<0){logmsg("IR service failure at frame %u; stopping\n",seq);save_partial(record,used,index+1);return 0;}
  retries++;
  logmsg("Frame %u attempt %d failed (result=%d); no bytes committed\n",seq,attempt+1,n);
 }
 if(!accepted){logmsg("Data stopped: frame %u, %u complete photos saved, %u failed attempts\n",seq,index,retries);save_partial(record,used,index+1);return 0;}
 for(int i=1;i<n-2;i++){record[used++]=out[i];if(used==WQV_RECORD){if(!save_photo(record,++index)){logmsg("SD write failed\n");return 0;}used=0;}}
 if(seq%8==0)logmsg("Frame %u accepted; %lu/%lu bytes\n",seq,(unsigned long)((size_t)index*WQV_RECORD+used),(unsigned long)((size_t)count*WQV_RECORD));
 ui_received=index;ui_bytes=index*WQV_RECORD+used;transfer_update();seq++;}
 if(index!=count||used){save_partial(record,used,index+1);return 0;}
 logmsg("Receiving stage elapsed: %lums\n",(unsigned long)(ms_now()-ui_data_started));
 logmsg("All data accepted: %u packets, %u failed attempts\n",seq,retries);
 current_gap=gap_ms;current_window=receive_window;
 /* Termination only after all records have been saved. */
 transfer_screen("CLOSING IR CONNECTION","\x1b[33m",0,0,0,0);
 u64 closing_started=ms_now();
 logmsg("Closing session: command 54, argument %02X, expected 61 or 43\n",b);
 n=exchange(addr,0x54,&b,1,0x61,out,sizeof(out));logmsg("Close response result: %d\n",n);if(n<2)logmsg("Final ACK differs or missing; files kept.\n");
 logmsg("Close command elapsed: %lums\n",(unsigned long)(ms_now()-closing_started));
 u64 disconnect_started=ms_now();
 n=exchange(addr,0x53,NULL,0,0x63,out,sizeof(out));logmsg("Disconnect response result: %d\n",n);if(n<2)logmsg("Disconnect ACK differs or missing.\n");logmsg("Disconnect command elapsed: %lums | Closing stage elapsed: %lums\n",(unsigned long)(ms_now()-disconnect_started),(unsigned long)(ms_now()-closing_started));return 1;}
/* Separate color path: 9600 baud, X25 CRC, multiple frames per receive.
 * Complete JPEGs are queued in RAM so the next IR reply is not delayed by SD IO. */
typedef struct {u8 raw[RXMAX];size_t n,pos;struct {u8 *p;size_t n;} photos[100];unsigned count;} ColorContext;
static int color_tx(void *ctx,u8 addr,u8 seq,const u8 *p,size_t n,unsigned bof){(void)ctx;u8 raw[RXMAX];size_t k=color_encode(addr,seq,p,n,raw,sizeof raw,bof);if(!k)return 0;svcSleepThread(5000000LL);hexlog("COLOR TX",raw,k);return send_frame(raw,k);}
static int color_rx(void *ctx,ColorFrame *f,unsigned timeout){ColorContext*c=ctx;u8 d[1026];for(unsigned pass=0;pass<2;pass++){size_t k=color_stream_next(c->raw,c->n,&c->pos,d,sizeof d);if(k>=2&&k-2<=sizeof f->data){f->addr=d[0];f->seq=d[1];f->n=k-2;memcpy(f->data,d+2,f->n);return 1;}
 if(pass)break;
 int n=capture(c->raw,sizeof c->raw,1,(int)timeout);if(n<0)return -1;if(!n)return 0;c->n=(size_t)n;c->pos=0;}return 0;}
static int color_cancel(void *ctx){(void)ctx;return cancelled();}
static int color_queue(void *ctx,const u8 *p,size_t n,unsigned w,unsigned h){ColorContext*c=ctx;(void)w;(void)h;if(c->count>=100||n>65536)return 0;u8*copy=malloc(n);if(!copy)return 0;memcpy(copy,p,n);c->photos[c->count].p=copy;c->photos[c->count].n=n;c->count++;ui_received=c->count;transfer_update();return 1;}
static void color_log(void *ctx,const char *msg,unsigned n){(void)ctx;logmsg("%s: %u\n",msg,n);if(!strcmp(msg,"Color connection established, attempt"))ui_connected=1;else if(!strcmp(msg,"Color connection attempt failed"))ui_attempt=n;transfer_update();}
static void run_color(void){ColorContext *c=calloc(1,sizeof *c);if(!c){logmsg("Not enough memory\n");return;}int ok=0;unsigned saved=0,duplicates=0,failed=0;ColorIO io={c,color_tx,color_rx,color_cancel,color_queue,color_log};
 logmsg("Experimental %s color transfer (9600 baud)\n",model_name(watch_model));
 if(open_ir_rate(11)){ok=color_transfer(&io,watch_model,(unsigned)receive_window);close_ir();}
 mkdir(PHOTO_DIR,0777);ImageNames names;image_names_init(&names,PHOTO_DIR);for(unsigned i=0;i<c->count;i++){int r=color_save_jpeg_batch(&names,PHOTO_DIR,session,i+1,c->photos[i].p,c->photos[i].n);if(r==1)saved++;else if(r==2)duplicates++;else failed++;free(c->photos[i].p);}free(c);
 logmsg("%s\nNew JPEG photos: %u\nAlready saved: %u\nSave errors: %u\n",ok?"Download complete":"Download interrupted",saved,duplicates,failed);transfer_screen(failed?"PHOTO SAVE FAILED":ok?"TRANSFER COMPLETE":"TRANSFER INTERRUPTED",ok&&!failed?"\x1b[32m":"\x1b[31m",1,saved,duplicates,failed);}
static void run(int full){if(!model_supported(watch_model)){printf("%s: protocol not implemented.\n",model_name(watch_model));return;}ui_active=1;ui_connected=0;ui_received=ui_total=ui_attempt=ui_bytes=0;ui_started=ms_now();ui_last=0;ui_data_started=0;status_begin();transfer_screen("SEARCHING FOR WATCH","\x1b[33m",0,0,0,0);u8 token[8];
 if(save_logs){char p[160];snprintf(p,sizeof(p),DIR "/run%03u.log",session);logfile=fopen(p,"w");if(logfile)setvbuf(logfile,NULL,_IOFBF,16384);else status_row(17,""," LOG FILE COULD NOT BE CREATED");}
 current_gap=gap_ms;current_window=receive_window;rx_flag=1;
 logmsg("WQV Link 3DS 1.2 | %s | %s | gap=%d RX=%d\n",model_name(watch_model),full?"download":"discovery",gap_ms,receive_window);
 bool isnew=false;APT_CheckNew3DS(&isnew);logmsg("New3DS: %d\n",isnew);
 if(watch_model==3||watch_model==10){run_color();if(logfile)fclose(logfile);logfile=NULL;session=next_session();ui_active=0;return;}
 int success=0;if(open_ir()){if(discover(token)){ui_connected=1;transfer_screen("WATCH CONNECTED","\x1b[32m",0,0,0,0);success=full?download(token):1;}u64 release_started=ms_now();close_ir();logmsg("IR release elapsed: %lums\n",(unsigned long)(ms_now()-release_started));}
 if(full){transfer_screen("SAVING PHOTOS","\x1b[33m",0,0,0,0);status_row(8,"", "");status_row(16,""," Please wait for SD card processing.");gfxFlushBuffers();u64 saving_started=ms_now();unsigned skipped=0,failed=0;unsigned exported=export_run(session,&skipped,&failed);logmsg("Saving stage elapsed: %lums\n",(unsigned long)(ms_now()-saving_started));logmsg("New photos saved: %u | Duplicates skipped: %u | Export errors: %u\n",exported,skipped,failed);transfer_screen(failed?"PHOTO SAVE FAILED":success?"TRANSFER COMPLETE":ui_connected?"TRANSFER INTERRUPTED":"CONNECTION FAILED",success&&!failed?"\x1b[32m":"\x1b[31m",1,exported,skipped,failed);}
 if(!full){printf("%s\n",success?"Connection successful":"Watch not found. Try again.");}if(logfile){logmsg("Session finished: %lums\n",(unsigned long)(ms_now()-ui_started));int flush_error=fflush(logfile);int close_error=fclose(logfile);if(flush_error||close_error){status_row(17,""," LOG WRITE FAILED");gfxFlushBuffers();}}logfile=NULL;session=next_session();ui_active=0;}
int main(void){gfxInitDefault();consoleInit(GFX_TOP,NULL);mkdir("sdmc:/3ds",0777);mkdir(DIR,0777);mkdir(DIR "/captures",0777);
 settings_load();
 printf("Preparing saved photos...\n");unsigned pending=sync_photos();if(pending)printf("Could not prepare %u photos.\n",pending);
 session=next_session();
 if(session==9999){printf("Photo numbering limit reached. Back up files.\n");}
 printf("WQV Link 3DS 1.2\nCOM > PC > REMOTE on watch.\nAlign IR ports, almost touching.\nX download / L gallery / R settings\nHold B to cancel during transfer.\nPhotos saved automatically to photos/.\n");
 const char *status="READY - SET WATCH TO REMOTE";
 while(aptMainLoop()){gspWaitForVBlank();hidScanInput();u32 k=ui_touch_home(hidKeysDown());if(k&KEY_START)break;

 if(k&KEY_A){ui_models();status="READY - SET WATCH TO REMOTE";}
 else if(k&KEY_SELECT){ui_help();status="READY - SET WATCH TO REMOTE";}
 else if(k&KEY_R){ui_settings();status="READY - SET WATCH TO REMOTE";}
 else if(k&KEY_L){ui_gallery();status="READY - SET WATCH TO REMOTE";}
 else if(session<9999&&(k&KEY_X)&&!model_supported(watch_model)){printf("%s is not supported in this build.\n",model_name(watch_model));status="UNSUPPORTED MODEL";}
 else if(session<9999&&(k&KEY_X)){ui_home(receive_window,1,"PLEASE KEEP DEVICES STILL");gfxFlushBuffers();gfxSwapBuffers();run(1);status="FINISHED - SEE TOP SCREEN";}
 else if(session>=9999)status="NUMBER LIMIT - BACK UP FILES";
 ui_home(receive_window,0,status);gfxFlushBuffers();gfxSwapBuffers();}gfxExit();return 0;}
