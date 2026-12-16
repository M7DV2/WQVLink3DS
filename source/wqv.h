#ifndef WQV_H
#define WQV_H
#include <stddef.h>
#include <stdint.h>
#define WQV_RECORD 7229
#define WQV_FRAME_MAX 2048
size_t wqv_encode(const uint8_t *data,size_t n,uint8_t *out,size_t cap);
/* Returns valid payload size, or zero. start/end delimiters included in input. */
size_t wqv_decode(const uint8_t *in,size_t n,uint8_t *out,size_t cap);
void wqv_pixels(const uint8_t record[WQV_RECORD], uint8_t *out, int low_first);
#endif
