#pragma once
#include <stdint.h>
#include <stdbool.h>
typedef uint8_t u8;typedef uint32_t u32;typedef uint64_t u64;typedef int64_t s64;typedef int32_t Result;typedef int Handle;
#define R_FAILED(r) ((r)<0)
#define GFX_TOP 0
#define KEY_A 1
#define KEY_B 2
#define KEY_X 4
#define KEY_Y 8
#define KEY_START 16
Result iruInit(u32*,u32);void iruExit(void);Handle iruGetServHandle(void);
Result IRU_SetBitRate(u8);Result IRU_GetBitRate(u8*);Result IRU_GetRecvFinishedEvent(Handle*);Result IRU_GetSendFinishedEvent(Handle*);
Result IRU_StartSendTransfer(u8*,u32);Result IRU_WaitSendTransfer(void);Result IRU_StartRecvTransfer(u32,u8);Result IRU_WaitRecvTransfer(u32*);
Result svcClearEvent(Handle);Result svcCloseHandle(Handle);Result svcWaitSynchronization(Handle,s64);void svcSleepThread(s64);u64 svcGetSystemTick(void);Result svcSendSyncRequest(Handle);u32 *getThreadCommandBuffer(void);
void hidScanInput(void);u32 hidKeysHeld(void);u32 hidKeysDown(void);bool aptMainLoop(void);void APT_CheckNew3DS(bool*);void gfxInitDefault(void);void consoleInit(int,void*);void gspWaitForVBlank(void);void gfxFlushBuffers(void);void gfxSwapBuffers(void);void gfxExit(void);
#define GFX_BOTTOM 1
#define GFX_LEFT 0
#define KEY_L 32
#define KEY_LEFT 64
#define KEY_RIGHT 128
#define KEY_TOUCH 256
typedef struct {uint16_t px,py;} touchPosition;
u8 *gfxGetFramebuffer(int,int,uint16_t*,uint16_t*);
void hidTouchRead(touchPosition*);

#define KEY_R 512
