#ifndef VIDEO_H
#define VIDEO_H
#include "game.h"
extern uint32_t pixels[STRIDE * H];
void video_init(void);
void video_show(void);
void video_log_menu(void);
void video_shutdown(void);
#endif
