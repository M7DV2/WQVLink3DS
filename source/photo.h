#ifndef PHOTO_H
#define PHOTO_H
#include "wqv.h"
int photo_read(const char *path, uint8_t record[WQV_RECORD]);
int photo_png(const char *path, const uint8_t record[WQV_RECORD], int low);
int photo_png_read(const char *path, uint8_t pixels[14400]);
#endif
