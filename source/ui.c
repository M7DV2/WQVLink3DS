#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include "ui.h"
#include "naming.h"
#include "photo.h"
#include "color_photo.h"
/* 5x7 original compact bitmap alphabet, no font dependency. */
static const uint8_t font[36][7]={
{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}};
#define BG 0x101C24u
#define PANEL 0x243640u
#define ACCENT 0xA7CFB2u
#define TEXT 0xF1F5F0u
#define MUTED 0xADC0C4u
static uint8_t *fb;
static void pixel(int x,int y,uint32_t c){if(!fb||x<0||x>=320||y<0||y>=240)return;uint8_t*p=fb+3*(x*240+239-y);p[0]=c;p[1]=c>>8;p[2]=c>>16;}
static void rect(int x,int y,int w,int h,uint32_t c){for(int i=y;i<y+h;i++)for(int j=x;j<x+w;j++)pixel(j,i,c);}
static void text(int x,int y,const char*s,int scale,uint32_t c){for(;*s;s++,x+=6*scale){int k=*s;if(k>='a'&&k<='z')k-=32;int ix=k>='A'&&k<='Z'?k-'A':k>='0'&&k<='9'?k-'0'+26:-1;if(ix>=0){for(int r=0;r<7;r++)for(int b=0;b<5;b++)if(font[ix][r]&(16>>b))rect(x+b*scale,y+r*scale,scale,scale,c);}else if(k=='.')rect(x+2*scale,y+6*scale,scale,scale,c);else if(k=='-'||k=='_')rect(x,y+(k=='-'?3:6)*scale,5*scale,scale,c);else if(k=='/')for(int r=0;r<5;r++)rect(x+(4-r)*scale,y+(r+1)*scale,scale,scale,c);else if(k==':'){rect(x+2*scale,y+2*scale,scale,scale,c);rect(x+2*scale,y+5*scale,scale,scale,c);}}}
/* Top console uses a single RGB565 framebuffer (consoleInit). Draw opaque
 * cells directly, avoiding ANSI parsing and stale glyph pixels. */
void ui_status_clear(void){uint8_t *p=gfxGetFramebuffer(GFX_TOP,GFX_LEFT,NULL,NULL);if(p)memset(p,0,400*240*2);}
void ui_status_row(unsigned row,const char *line,uint16_t color){
 uint8_t *p=gfxGetFramebuffer(GFX_TOP,GFX_LEFT,NULL,NULL);if(!p||row>=18)return;
 for(unsigned c=0;c<48;c++){unsigned k=(unsigned char)line[c];if(k>='a'&&k<='z')k-=32;
 int ix=k>='A'&&k<='Z'?(int)(k-'A'):k>='0'&&k<='9'?(int)(k-'0'+26):-1;
 for(unsigned y=0;y<12;y++)for(unsigned x=0;x<8;x++){
 int on=0;if(x>=1&&x<=5&&y>=2&&y<=8){unsigned a=x-1,b=y-2;
 if(ix>=0)on=!!(font[ix][b]&(16>>a));else switch(k){case '-':on=b==3;break;case '_':on=b==6;break;case '.':on=a==2&&b==6;break;case ':':on=a==2&&(b==2||b==5);break;case '/':on=a+b==5;break;case '%':on=a+b==5||(a==0&&b==0)||(a==4&&b==6);break;case '#':on=a==1||a==3||b==2||b==4;break;case '[':on=a==0||b==0||b==6;break;case ']':on=a==4||b==0||b==6;break;}}
 unsigned off=2*((8+c*8+x)*240+239-(8+row*12+y));uint16_t v=on?color:0;p[off]=(uint8_t)v;p[off+1]=(uint8_t)(v>>8);
 }}
}
static void start(void){fb=gfxGetFramebuffer(GFX_BOTTOM,GFX_LEFT,NULL,NULL);rect(0,0,320,240,BG);}
static void button(int x,int y,int w,int h,const char*s,int primary){rect(x,y,w,h,primary?ACCENT:PANEL);int len=(int)strlen(s)*6;text(x+(w-len)/2,y+(h-7)/2,s,1,primary?BG:TEXT);}
void ui_home(int window,int busy,const char *status){start();text(12,12,"WQV LINK 3DS",2,TEXT);text(308-6*strlen(model_name(watch_model)),17,model_name(watch_model),1,ACCENT);text(12,34,"WRIST CAMERA / IMAGE TRANSFER",1,MUTED);rect(12,49,296,2,ACCENT);text(12,57,status,1,ACCENT);text(12,69,"ALIGN IR PORTS - ALMOST TOUCHING",1,MUTED);
 if(busy){text(12,92,"TRANSFER IN PROGRESS",2,TEXT);text(12,126,"KEEP IR PORTS VERY CLOSE",1,MUTED);text(12,143,"HOLD B TO CANCEL",1,MUTED);text(12,163,"SEE TOP SCREEN FOR PROGRESS",1,MUTED);return;}
 button(12,80,296,32,model_supported(watch_model)?"X  DOWNLOAD PHOTOS":"DOWNLOAD NOT AVAILABLE",model_supported(watch_model));button(12,118,296,28,"L  PHOTO GALLERY",0);(void)window;button(12,152,296,28,"A WATCH MODEL",0);button(12,186,144,28,"R  ADV SETTINGS",0);button(164,186,144,28,"SELECT HELP",0);text(12,226,"SELECT HELP / START EXIT",1,MUTED);}
uint32_t ui_touch_home(uint32_t keys){if(!(keys&KEY_TOUCH))return keys;touchPosition p;hidTouchRead(&p);if(p.px<12||p.px>=308)return keys;if(p.py>=80&&p.py<112)return keys|KEY_X;if(p.py>=118&&p.py<146)return keys|KEY_L;if(p.py>=152&&p.py<180)return keys|KEY_A;if(p.py>=186&&p.py<214){if(p.px<156)return keys|KEY_R;if(p.px>=164)return keys|KEY_SELECT;}return keys;}
int save_logs=0,keep_wqv=0,watch_model=1,receive_window=220;
int model_supported(int model){return model==1||model==2||model==3||model==10;}
const char *model_name(int model){switch(model){case 2:return "WQV-2";case 3:return "WQV-3";case 10:return "WQV-10";default:return "WQV-1";}}
void model_next(void){switch(watch_model){case 1:watch_model=2;break;case 2:watch_model=3;break;case 3:watch_model=10;break;default:watch_model=1;break;}}
#define SETTINGS_PATH "sdmc:/3ds/WQVLink3DS/settings.cfg"
void settings_load(void){int a,b,m=1;save_logs=keep_wqv=0;watch_model=1;FILE*f=fopen(SETTINGS_PATH,"r");if(f){if(fscanf(f,"logs=%d\nwqv=%d",&a,&b)==2&&(a==0||a==1)&&(b==0||b==1)){save_logs=a;keep_wqv=b;if(fscanf(f,"\nmodel=%d",&m)==1&&(m==1||m==2||m==3||m==10))watch_model=m;}fclose(f);}}
int settings_save(void){FILE*f=fopen(SETTINGS_PATH ".tmp","w");if(!f)return 0;int ok=fprintf(f,"logs=%d\nwqv=%d\nmodel=%d\n",save_logs,keep_wqv,watch_model)>0;if(fclose(f))ok=0;if(ok&&rename(SETTINGS_PATH ".tmp",SETTINGS_PATH))ok=0;if(!ok)remove(SETTINGS_PATH ".tmp");return ok;}
void ui_models(void){const int models[]={1,2,3,10};int selected=0,error=0;for(int i=0;i<4;i++)if(models[i]==watch_model)selected=i;
 while(aptMainLoop()){gspWaitForVBlank();hidScanInput();uint32_t k=hidKeysDown();if(k&(KEY_B|KEY_START))break;
 if(k&KEY_UP){selected=(selected+3)%4;}if(k&KEY_DOWN)selected=(selected+1)%4;
 if(k&KEY_TOUCH){touchPosition p;hidTouchRead(&p);if(p.px>=12&&p.px<308){if(p.py>=48&&p.py<192){selected=(p.py-48)/36;k|=KEY_A;}else if(p.py>=202)break;}}
 if(k&KEY_A){int old=watch_model;watch_model=models[selected];if(settings_save())break;watch_model=old;error=1;}
 start();text(12,12,"WATCH MODEL",2,TEXT);for(int i=0;i<4;i++)button(12,48+i*36,296,32,model_name(models[i]),i==selected);text(12,193,error?"SETTINGS SAVE FAILED":"A SELECT",1,MUTED);button(12,202,296,32,"B BACK",0);gfxFlushBuffers();gfxSwapBuffers();}}
void ui_settings(void){int error=0;while(aptMainLoop()){gspWaitForVBlank();hidScanInput();uint32_t k=hidKeysDown();if(k&KEY_TOUCH){touchPosition p;hidTouchRead(&p);if(p.px>=12&&p.px<308){if(p.py>=60&&p.py<99)k|=KEY_X;if(p.py>=102&&p.py<119)k|=KEY_R;if(p.py>=122&&p.py<161)k|=KEY_Y;if(p.py>=202&&p.py<234)k|=KEY_B;if(p.py>=181&&p.py<200)k|=KEY_A;}}if(k&(KEY_B|KEY_START))break;
 if(k&KEY_A){int a=save_logs,b=keep_wqv;save_logs=keep_wqv=0;error=!settings_save();if(error){save_logs=a;keep_wqv=b;}}if(k&KEY_X){save_logs=!save_logs;error=!settings_save();if(error)save_logs=!save_logs;}if(k&KEY_Y){keep_wqv=!keep_wqv;error=!settings_save();if(error)keep_wqv=!keep_wqv;}if(k&KEY_R)receive_window=receive_window==220?700:220;
 start();text(12,12,"ADVANCED SETTINGS",2,TEXT);rect(12,40,296,2,ACCENT);
 button(12,60,296,39,save_logs?"X  SAVE LOGS - ON":"X  SAVE LOGS - OFF",save_logs);char win[40];snprintf(win,sizeof win,"R RECEIVE WINDOW %d MS",receive_window);button(12,102,296,17,win,0);
 button(12,122,296,39,keep_wqv?"Y  KEEP WQV ORIGINALS - ON":"Y  KEEP WQV ORIGINALS - OFF",keep_wqv);text(12,165,"WQV ORIGINALS - GRAYSCALE ONLY",1,MUTED);text(12,174,error?"SETTINGS SAVE FAILED":"EXISTING FILES ARE NOT DELETED",1,error?TEXT:MUTED);button(12,184,296,16,"A RESET LOG / ORIGINAL SETTINGS",0);button(12,202,296,32,"B  BACK",0);gfxFlushBuffers();gfxSwapBuffers();}}
static int name_ok(const char*s){unsigned a,b;int end=0;if(strlen(s)>20)return 0;if(image_id(s)&&!strcmp(strrchr(s,'.'),".wqv"))return 1;return sscanf(s,"run%4u_%3u.wqv%n",&a,&b,&end)==2&&end==(int)strlen(s)&&a>0&&a<9999&&b>0&&b<=100;}
static int jpg_name_ok(const char*s){size_t n=strlen(s);if(n<5||n>20||strcmp(s+n-4,".jpg"))return 0;char raw[32];memcpy(raw,s,n-4);strcpy(raw+n-4,".wqv");return name_ok(raw);}
static int png_name_ok(const char*s){size_t n=strlen(s);if(n<5||n>20||strcmp(s+n-4,".png"))return 0;char raw[32];memcpy(raw,s,n-4);strcpy(raw+n-4,".wqv");return name_ok(raw);}
unsigned next_session(void){unsigned max=0;const char *dirs[]={"sdmc:/3ds/WQVLink3DS",CAPTURE_DIR,PHOTO_DIR};for(int i=0;i<3;i++){DIR*d=opendir(dirs[i]);if(!d)continue;struct dirent *e;while((e=readdir(d))){unsigned n=0;char sep=0;if(sscanf(e->d_name,"run%4u%c",&n,&sep)==2&&(sep=='.'||sep=='_')&&n>max)max=n;}closedir(d);}return max>=9998?9999:max+1;}
static int cmp(const void*a,const void*b){/* Numeric run and photo ordering, even past run999. */unsigned ai=image_id(a),bi=image_id(b);if(ai||bi)return ai!=bi?(ai<bi?-1:1):strcmp(a,b);unsigned ar=0,ap=0,br=0,bp=0;sscanf(a,"run%u_%u",&ar,&ap);sscanf(b,"run%u_%u",&br,&bp);if(ar!=br)return ar<br?-1:1;return ap<bp?-1:ap>bp;}
/* Match image payload, not mutable record metadata or watch slot. Only
 * compare against older captures, so a newly received copy never removes
 * the last surviving original. Run after IR closes to avoid timing changes. */
static int older_match(unsigned session,unsigned idx,const uint8_t *record,char *match,size_t cap){
 DIR *d=opendir(CAPTURE_DIR);if(!d)return 0;struct dirent *e;uint8_t other[WQV_RECORD];int found=0;
 while((e=readdir(d))){unsigned r,p;if(!name_ok(e->d_name))continue;
 if(!image_id(e->d_name)&&(sscanf(e->d_name,"run%u_%u",&r,&p)!=2||r>session||(r==session&&p>=idx)))continue;
 snprintf(match,cap,CAPTURE_DIR "/%.*s",20,e->d_name);
 if(photo_read(match,other)&&!memcmp(record+29,other+29,WQV_RECORD-29)){found=1;break;}}
 closedir(d);return found;}
/* Compare exact decoded pixels in our PNGs, including PNG-only sessions. */
static int older_png_match(unsigned session,unsigned idx,const uint8_t *record,char *match,size_t cap){
 DIR*d=opendir(PHOTO_DIR);if(!d)return 0;struct dirent*e;uint8_t *pixels=malloc(28800);if(!pixels){closedir(d);return 0;}wqv_pixels(record,pixels,1);int found=0;
 while((e=readdir(d))){unsigned r,p;if(!png_name_ok(e->d_name))continue;if(!image_id(e->d_name)&&(sscanf(e->d_name,"run%u_%u",&r,&p)!=2||r>session||(r==session&&p>=idx)))continue;
 snprintf(match,cap,PHOTO_DIR "/%.*s",20,e->d_name);if(photo_png_read(match,pixels+14400)&&!memcmp(pixels,pixels+14400,14400)){found=1;break;}}
 free(pixels);closedir(d);return found;}
static int png_copy(const char *name,const uint8_t *record){
 char png[180];snprintf(png,sizeof(png),PHOTO_DIR "/%.*s.png",(int)strlen(name)-4,name);
 uint8_t *pixels=malloc(14400);if(!pixels)return 0;int valid=photo_png_read(png,pixels);if(valid){for(size_t i=0;i<7200;i++){uint8_t b=record[i+29];if(pixels[2*i]!=255-17*(b&15)||pixels[2*i+1]!=255-17*(b>>4)){valid=0;break;}}}free(pixels);if(valid)return 1;
 struct stat st;if(!stat(png,&st)||errno!=ENOENT)return 0;
 return photo_png(png,record,1);
}
/* Snapshot names before renaming any pending legacy captures on FAT. */
unsigned sync_photos(void){
 unsigned failed=0;uint8_t record[WQV_RECORD];mkdir(PHOTO_DIR,0777);
 DIR *d=opendir(CAPTURE_DIR);if(!d)return errno==ENOENT?0:1;
 char (*pending)[32]=NULL;size_t count=0,cap=0;struct dirent *e;
 for(;;){errno=0;e=readdir(d);if(!e){if(errno)failed++;break;}if(!name_ok(e->d_name))continue;
 if(count==cap){size_t next=cap?cap*2:64;if(next>SIZE_MAX/sizeof(*pending)){failed++;break;}void *p=realloc(pending,next*sizeof(*pending));if(!p){failed++;break;}pending=p;cap=next;}strcpy(pending[count++],e->d_name);}
 closedir(d);ImageNames names;image_names_init(&names,PHOTO_DIR);
 for(size_t i=0;i<count;i++){char raw[160],png[180],target[160];char name[32];strcpy(name,pending[i]);
 snprintf(raw,sizeof raw,CAPTURE_DIR "/%s",name);if(!photo_read(raw,record)){failed++;continue;}
 snprintf(png,sizeof png,PHOTO_DIR "/%.*s.png",(int)strlen(name)-4,name);
 if(!image_id(name)&&image_absent(png)==1){unsigned id=image_allocate(&names,PHOTO_DIR);if(!id){failed++;continue;}snprintf(target,sizeof target,CAPTURE_DIR "/IMG_%04u.wqv",id);if(image_absent(target)!=1||rename(raw,target)){failed++;continue;}snprintf(name,sizeof name,"IMG_%04u.wqv",id);}
 if(!png_copy(name,record))failed++;
 }free(pending);return failed;
}
unsigned export_run(unsigned session,unsigned *skipped,unsigned *failed){
 uint8_t record[WQV_RECORD];unsigned count=0;*skipped=*failed=0;mkdir(PHOTO_DIR,0777);ImageNames names;image_names_init(&names,PHOTO_DIR);
 for(unsigned i=1;i<=100;i++){char raw[160],match[160];
 snprintf(raw,sizeof(raw),CAPTURE_DIR "/run%03u_%03u.wqv",session,i);
 if(!photo_read(raw,record))continue;
 int duplicate=older_match(session,i,record,match,sizeof(match));
 if(duplicate){if(!png_copy(strrchr(match,'/')+1,record)){(*failed)++;continue;}}
 else if(older_png_match(session,i,record,match,sizeof(match))){duplicate=1;
  if(keep_wqv){char original[160];const char *name=strrchr(match,'/')+1;snprintf(original,sizeof(original),CAPTURE_DIR "/%.*s.wqv",(int)strlen(name)-4,name);FILE*f=fopen(original,"rb");if(f)fclose(f);else{if(rename(raw,original)){(*failed)++;continue;}(*skipped)++;continue;}}}
 else {unsigned id=image_allocate(&names,PHOTO_DIR);char target[160];if(!id){(*failed)++;continue;}snprintf(target,sizeof target,CAPTURE_DIR "/IMG_%04u.wqv",id);if(image_absent(target)!=1||rename(raw,target)){(*failed)++;continue;}strcpy(raw,target);if(!png_copy(strrchr(raw,'/')+1,record)){(*failed)++;continue;}}
 if(duplicate||!keep_wqv){if(remove(raw)!=0){(*failed)++;continue;}}
 if(duplicate)(*skipped)++;else count++;
 }return count;}
void ui_gallery(void){char (*names)[32]=NULL;size_t capacity=0;unsigned count=0,idx=0;int scan_error=0,loaded=0,dirty=1;uint8_t pixels[14400];uint8_t *rgb=NULL;unsigned iw=0,ih=0;char path[160];
 DIR*d=opendir(PHOTO_DIR);if(d){struct dirent *e;for(;;){errno=0;e=readdir(d);if(!e){if(errno)scan_error=1;break;}if(!png_name_ok(e->d_name)&&!jpg_name_ok(e->d_name))continue;if(count==capacity){size_t next=capacity?capacity*2:64;if(next>SIZE_MAX/sizeof(*names)||next>1000000){scan_error=1;break;}void *p=realloc(names,next*sizeof(*names));if(!p){scan_error=1;break;}names=p;capacity=next;}strcpy(names[count++],e->d_name);}closedir(d);}else if(errno!=ENOENT)scan_error=1;if(scan_error)count=0;if(count){qsort(names,count,sizeof(*names),cmp);idx=count-1;}
 while(aptMainLoop()){gspWaitForVBlank();hidScanInput();uint32_t k=hidKeysDown();if(k&KEY_START)break;if(k&KEY_B)break;if(k&KEY_TOUCH){touchPosition p;hidTouchRead(&p);if(p.py>=202&&p.py<234){if(p.px>=4&&p.px<102)k|=KEY_LEFT;else if(p.px>=110&&p.px<208)k|=KEY_RIGHT;else if(p.px>=216&&p.px<316)k|=KEY_B;}}if(k&KEY_B)break;
 if(count){if((k&KEY_L)&&idx){idx=0;dirty=1;}if((k&KEY_R)&&idx!=count-1){idx=count-1;dirty=1;}if((k&KEY_LEFT)&&idx){idx--;dirty=1;}if((k&KEY_RIGHT)&&idx+1<count){idx++;dirty=1;}if(dirty){snprintf(path,sizeof(path),PHOTO_DIR "/%s",names[idx]);free(rgb);rgb=NULL;if(jpg_name_ok(names[idx])){rgb=color_rgb_file(path,&iw,&ih);loaded=rgb!=NULL;}else loaded=photo_png_read(path,pixels);dirty=0;}}
 start();text(12,10,"PHOTO GALLERY",2,TEXT);if(count){char info[40];snprintf(info,sizeof(info),"PHOTO %u / %u",idx+1,count);text(12,35,info,1,ACCENT);if(loaded&&rgb){unsigned w=iw,h=ih;if(h>120){w=w*120/h;h=120;}if(w>296){h=h*296/w;w=296;}for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){const uint8_t *p=rgb+3*((y*ih/h)*iw+x*iw/w);pixel((320-w)/2+x,52+y,((uint32_t)p[0]<<16)|((uint32_t)p[1]<<8)|p[2]);}}else if(loaded){for(int y=0;y<120;y++)for(int x=0;x<120;x++){uint32_t c=pixels[y*120+x];pixel(100+x,52+y,c*0x010101u);}}else text(12,100,"PHOTO COULD NOT BE READ",1,TEXT);text(12,176,"L FIRST / R LAST",1,MUTED);text(12,186,names[idx],1,MUTED);}else text(12,100,scan_error?"COULD NOT LIST PHOTOS":"NO PHOTOS YET",1,TEXT);button(4,202,98,32,"PREV",0);button(110,202,98,32,"NEXT",0);button(216,202,100,32,"B BACK",0);gfxFlushBuffers();gfxSwapBuffers();}
 free(rgb);free(names);}

void ui_help(void){
 while(aptMainLoop()){gspWaitForVBlank();hidScanInput();uint32_t k=hidKeysDown();if(k&(KEY_B|KEY_START|KEY_SELECT))break;
 if(k&KEY_TOUCH){touchPosition p;hidTouchRead(&p);if(p.py>=202&&p.py<234)break;}
 start();text(12,12,"TRANSFER HELP",2,TEXT);rect(12,40,296,2,ACCENT);
 text(12,53,"1 SELECT YOUR WATCH MODEL",1,TEXT);
 text(12,68,"2 SET WATCH TO COM / PC / REMOTE",1,TEXT);
 text(12,83,"3 ALIGN IR PORTS VERY CLOSE",1,TEXT);
 text(12,98,"4 PRESS X TO DOWNLOAD",1,TEXT);
 text(12,118,"IF CONNECTION FAILS CHECK ALIGNMENT",1,MUTED);
 text(12,133,"RETURN WATCH TO REMOTE AND RETRY",1,MUTED);
 text(12,148,"HOLD B TO CANCEL A TRANSFER",1,MUTED);
 text(12,168,"PHOTOS: /3DS/WQVLINK3DS/PHOTOS",1,MUTED);
 text(12,183,"ENABLE LOGS IN ADV SETTINGS FOR HELP",1,MUTED);
 button(12,202,296,32,"B BACK",0);gfxFlushBuffers();gfxSwapBuffers();}
}
