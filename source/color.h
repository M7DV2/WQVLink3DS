#ifndef WQV_COLOR_H
#define WQV_COLOR_H
#include <stddef.h>
#include <stdint.h>
/* Independent color-watch transport. No changes to grayscale framing. */
uint16_t color_crc(const uint8_t *p,size_t n);
size_t color_encode(uint8_t addr,uint8_t seq,const uint8_t *p,size_t n,uint8_t *out,size_t cap,unsigned bof);
size_t color_decode(const uint8_t *p,size_t n,uint8_t *out,size_t cap);
/* Advance through a captured burst, resynchronizing after malformed frames. */
size_t color_stream_next(const uint8_t *p,size_t n,size_t *pos,uint8_t *out,size_t cap);
int color_model(const uint8_t *p,size_t n);
int color_chunk(const uint8_t *p,size_t n,size_t *length,uint32_t *index,uint32_t *remaining,int *final);
int color_jpeg(const uint8_t *p,size_t n,size_t *offset,size_t *length,unsigned *width,unsigned *height);
/* Send and receive complete unescaped frames, with address/control separate.
 * recv returns 1 for a validated frame, 0 for timeout or bad CRC, -1 for fatal IO. */
typedef struct { uint8_t addr,seq,data[1024]; size_t n; } ColorFrame;
typedef struct {
 void *ctx;
 int (*send)(void *,uint8_t,uint8_t,const uint8_t *,size_t,unsigned);
 int (*recv)(void *,ColorFrame *,unsigned);
 int (*cancel)(void *);
 int (*photo)(void *,const uint8_t *,size_t,unsigned,unsigned);
 void (*log)(void *,const char *,unsigned);
} ColorIO;
int color_transfer(const ColorIO *io,int model,unsigned window);
#endif
