#ifndef SOUND_H
#define SOUND_H
#include "game.h"
typedef struct {
  float near[2], pan[2], wind;
  int active, loss, ping, warning[2], attacker;
  unsigned hit, step;
} Sound;
Sound sound_read(const Game *g);
void sound_init(void);
void sound_mix(Sound s, short *stereo, int frames);
#endif
