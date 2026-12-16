#ifndef UI_H
#define UI_H
#include <stdint.h>
#define CAPTURE_DIR "sdmc:/3ds/WQVLink3DS/captures"
#define PHOTO_DIR "sdmc:/3ds/WQVLink3DS/photos"
extern int save_logs, keep_wqv;
void settings_load(void);
int settings_save(void);
void ui_settings(void);
unsigned sync_photos(void);
void ui_home(int window,int busy,const char *status);
/* Returns keypad-equivalent commands for the home screen. */
uint32_t ui_touch_home(uint32_t keys);
void ui_gallery(void);
unsigned export_run(unsigned session, unsigned *skipped, unsigned *failed);
unsigned next_session(void);
#endif
