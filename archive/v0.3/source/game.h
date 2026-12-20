#ifndef ABYSS_GAME_H
#define ABYSS_GAME_H
#include <stdint.h>
#define W 480
#define H 272
#define STRIDE 512
#define UP 1u
#define DOWN 2u
#define LEFT 4u
#define RIGHT 8u
#define DIVE 16u
#define RISE 32u
#define COLLECT 64u
#define LIGHT 128u
#define SONAR 256u
#define LOOK 2048u
#define START 512u
#define CANCEL 1024u
#define SZ 8
#define ART 3
#define PI 3.14159265358979323846f
#define MODE_SETTINGS 6
#define LOWER 7.0f
#define MODE_TITLE 0
#define MODE_PLAY 1
#define MODE_PAUSE 2
#define MODE_WIN 3
#define MODE_LOSE 4
#define MODE_HELP 5
typedef struct {
  float x, y, z;
  int type, taken;
} Object;
typedef struct {
  float x, y, z, heading, clock, launch, pitch, oxygen, battery, hull, elapsed,
      ping, ping_cd, hit, alert, flash, notice;
  int mode, lights, cargo, best, score, save_dirty, reason;
  float speed, heave, yaw, hold, lift, liftx, lifty, lifta, liftPitch;
  int en, menu, config_dirty, pending, back, quit;
  unsigned prev;
  Object obj[SZ];
  float mx, my, mz;
} Game;
void game_init(Game *g, int best);
void game_start(Game *g);
void game_step(Game *g, unsigned held, float ax, float ay, float dt);
int ship_inside(float x, float y);
void ship_view(Game *g, uint32_t *fb);
void game_draw(Game *g, uint32_t *fb);
#endif
