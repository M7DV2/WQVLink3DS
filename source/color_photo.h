#ifndef COLOR_PHOTO_H
#define COLOR_PHOTO_H
#include <stddef.h>
#include <stdint.h>
/* Decode to RGB, with bounded allocation. Caller frees result. */
uint8_t *color_rgb(const uint8_t *data,size_t n,unsigned *w,unsigned *h);
uint8_t *color_rgb_file(const char *path,unsigned *w,unsigned *h);
/* 1 new, 2 byte-identical duplicate, 0 failure. No existing files overwritten. */
#include "naming.h"
int color_save_jpeg_batch(ImageNames *names,const char *dir,unsigned session,unsigned index,const uint8_t *data,size_t n);
int color_save_jpeg(const char *dir,unsigned session,unsigned index,const uint8_t *data,size_t n);
#endif
