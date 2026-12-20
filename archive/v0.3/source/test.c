#include "game.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
extern const unsigned short terrain[];
static uint32_t fb[STRIDE * H];
static void tick(Game *g, unsigned key) { game_step(g, key, 0, 0, 1.f / 30); }
static void run_ticks(Game *g, unsigned key, int n) {
  while (n-- > 0)
    tick(g, key);
}
static void near_value(float a, float b) { assert(fabsf(a - b) < .002f); }
int main(void) {
  Game g;
  game_init(&g, 0);
  tick(&g, LIGHT);
  assert(g.mode == MODE_SETTINGS);
  tick(&g, RIGHT);
  tick(&g, CANCEL);
  assert(!g.en && !g.config_dirty);
  tick(&g, LIGHT);
  tick(&g, LEFT);
  tick(&g, COLLECT);
  assert(g.en && g.config_dirty && g.mode == MODE_TITLE);
  tick(&g, START);
  tick(&g, 0);
  assert(g.z < 0 && g.mode == MODE_PLAY);
  assert(g.en);
  tick(&g, DIVE);
  run_ticks(&g, 0, 104);
  near_value(g.z, 0);
  run_ticks(&g, 0, 106);
  near_value(g.z, 4);
  near_value(g.launch, LOWER);
  float old = g.oxygen;
  float battery = g.battery;
  run_ticks(&g, UP | DIVE, 36);
  near_value(g.speed, .5f);
  near_value(g.heave, .5f);
  run_ticks(&g, UP | DIVE, 36);
  near_value(g.speed, 1);
  near_value(g.heave, 1);
  run_ticks(&g, 0, 72);
  near_value(old - g.oxygen, 4.8f * .30f);
  near_value(battery - g.battery, 4.8f * .24f);
  near_value(g.speed, 0);
  near_value(g.heave, 0);
  near_value(g.y, 2.4f * 13 / 1.5f);
  near_value(g.z, 4 + 2.4f * 6);
  run_ticks(&g, RIGHT, 30);
  run_ticks(&g, 0, 14);
  near_value(g.heading, 1.45f / 1.5f);
  g.x = -5;
  g.y = 14;
  g.z = 4;
  run_ticks(&g, RISE, 60);
  near_value(g.z, 3.6f);
  g.x = 0;
  g.y = 0;
  g.z = 0;
  g.heading = 0;
  run_ticks(&g, UP, 100);
  assert(g.y > 10 && g.y <= 10.55 && g.z == 0 && !g.hold && !g.lift);
  run_ticks(&g, DOWN, 60);
  run_ticks(&g, 0, 80);
  assert(g.y < 0 && !g.hold);
  game_start(&g);
  g.launch = LOWER;
  g.z = 4;
  tick(&g, SONAR);
  assert(g.ping > 0);
  tick(&g, LIGHT);
  assert(!g.lights);
  tick(&g, LOOK);
  assert(g.pitch > 0);
  tick(&g, START);
  assert(g.mode == MODE_PAUSE);
  tick(&g, 0);
  tick(&g, START);
  for (int i = 0; i < 3; i++) {
    Object o = g.obj[i];
    g.x = o.x;
    g.y = o.y;
    g.z = o.z;
    assert((terrain[(512 + (int)o.y) * 1024 + 512 + (int)o.x] & 511) >=
           o.z + 2);
    tick(&g, 0);
    tick(&g, COLLECT);
    assert(g.cargo == i + 1);
  }
  g.x = 10.05f;
  g.y = 0;
  g.z = 0;
  tick(&g, 0);
  assert(g.mode == MODE_PLAY);
  g.x = 6;
  g.y = 8;
  g.z = 1;
  tick(&g, 0);
  assert(g.mode == MODE_PLAY);
  g.z = 0;
  tick(&g, 0);
  assert(g.hold > 0 && !g.lift);
  run_ticks(&g, 0, 110);
  tick(&g, LEFT);
  assert(!g.hold && !g.lift);
  run_ticks(&g, 0, 60);
  g.x = 6.01f;
  tick(&g, 0);
  assert(!g.hold);
  g.x = 6;
  run_ticks(&g, 0, 149);
  assert(g.hold > 4.9f && !g.lift);
  tick(&g, 0);
  assert(g.lift > 0 && g.mode == MODE_PLAY && g.z == 0);
  run_ticks(&g, 0, 90);
  assert(g.z < 0 && g.z > -4 && g.mode == MODE_PLAY);
  run_ticks(&g, 0, 100);
  near_value(g.z, -4);
  near_value(g.x, 0);
  near_value(g.y, 0);
  assert(g.mode == MODE_WIN && g.save_dirty);
  game_start(&g);
  g.launch = LOWER;
  g.oxygen = .001;
  tick(&g, 0);
  assert(g.mode == MODE_LOSE);
  game_start(&g);
  g.launch = LOWER;
  g.hull = 20;
  g.mx = g.x;
  g.my = g.y;
  g.mz = g.z = 10;
  tick(&g, 0);
  assert(g.mode == MODE_LOSE);
  for (int i = 0; i < 400; i++) {
    game_start(&g);
    g.launch = LOWER;
    g.x = (i % 2 ? 1 : -1) * (i % 3 ? 500 : i);
    g.y = (i % 4 ? 500 : -500);
    g.z = i % 300;
    g.heading = i * .014;
    tick(&g, UP | LOOK);
    game_draw(&g, fb);
  }
  for (int i = 0; i < 320; i++) {
    game_start(&g);
    g.launch = LOWER;
    g.x = sin(i * .1f) * 16 - 6;
    g.y = cos(i * .1f) * 9 + 14;
    g.z = (i % 80) * .045f;
    g.heading = i * .32f;
    g.pitch = (i % 3 - 1) * 48;
    game_draw(&g, fb);
  }
  puts("OK: RU/EN, inertia, surface, 5s hold, lift, 320 waterline views,  "
       "crane, instruments, cargo, docking at 10 m, loss, 400 boundary "
       "views");
}
