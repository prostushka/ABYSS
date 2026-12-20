#include "game.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
extern const unsigned short terrain[];
static uint32_t fb[STRIDE * H];
static void tick(Game *g, unsigned key) { game_step(g, key, 0, 0, 1.f / 30); }
int main(void) {
  Game g;
  game_init(&g, 0);
  tick(&g, START);
  tick(&g, 0);
  assert(g.z < 0 && g.mode == MODE_PLAY);
  for (int i = 0; i < 91; i++)
    tick(&g, DIVE);
  assert(g.z > 0);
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
  assert(g.mode == MODE_WIN && g.save_dirty);
  game_start(&g);
  g.launch = 4;
  g.oxygen = .001;
  tick(&g, 0);
  assert(g.mode == MODE_LOSE);
  game_start(&g);
  g.launch = 4;
  g.hull = 20;
  g.mx = g.x;
  g.my = g.y;
  g.mz = g.z = 10;
  tick(&g, 0);
  assert(g.mode == MODE_LOSE);
  for (int i = 0; i < 400; i++) {
    game_start(&g);
    g.launch = 4;
    g.x = (i % 2 ? 1 : -1) * (i % 3 ? 500 : i);
    g.y = (i % 4 ? 500 : -500);
    g.z = i % 300;
    g.heading = i * .014;
    tick(&g, UP | LOOK);
    game_draw(&g, fb);
  }
  puts("OK: crane, instruments, cargo, docking at 10 m, loss, 400 boundary "
       "views");
}
