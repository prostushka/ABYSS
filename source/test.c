#include "game.h"
#include "sound.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t fb[STRIDE * H];
static void tick(Game *g, unsigned key) { game_step(g, key, 0, 0, 1.f / 30); }
static void run_ticks(Game *g, unsigned key, int n) {
  while (n-- > 0)
    tick(g, key);
}
static void near_value(float a, float b) { assert(fabsf(a - b) < .002f); }
static void detour(int k, int column, int from, int to) {
  Game g;
  game_init(&g, 0);
  game_start(&g);
  g.launch = LOWER;
  g.x = column;
  g.y = to;
  g.z = floor_depth(column, to) - 3;
  Beast *b = g.enemy + k;
  *b = (Beast){.x = column, .y = from, .z = k ? floor_depth(column, from) : 42};
  assert(nav_free(k, b->x, b->y) && nav_free(k, g.x, g.y));
  assert(!nav_line(k, b->x, b->y, g.x, g.y));
  float side = 0;
  for (int n = 0; n < 2500; n++) {
    float x = b->x, y = b->y, z = b->z;
    b->alert = 6;
    enemies_step(&g, .05f, 0);
    assert(nav_line(k, x, y, b->x, b->y));
    assert(hypotf(b->x - x, b->y - y) <= (k ? 4.6f : 11.4f) * .05f + .001f);
    if (k)
      near_value(b->z, floor_depth(b->x, b->y));
    else {
      assert(b->z + 6 <= floor_depth(b->x, b->y));
      assert(fabsf(b->z - z) < .341f);
    }
    side = fmaxf(side, fabsf(b->x - g.x));
    if (hypotf(b->x - g.x, b->y - g.y) < 15)
      break;
  }
  printf("Enemy %d detour to (%.1f,%.1f), lateral %.1f m\n", k, b->x, b->y,
         side);
  assert(side >= 22 && hypotf(b->x - g.x, b->y - g.y) < 15);
}
static void combat(void) {
  Game g;
  game_init(&g, 0);
  // Narrow piece of the first wreck between two clear points. Force
  // a pending blow here, even closer than the normal navigation margin.
  assert(!sight_clear(41, 116, 49, 49, 116, 49));
  assert(sight_clear(41, 116, 40, 49, 116, 40));
  for (int k = 0; k < COUNT_BEASTS; k++) {
    game_start(&g);
    g.launch = LOWER;
    g.x = 49;
    g.y = 116;
    g.z = 49;
    g.enemy[k] = (Beast){.x = 41,
                         .y = 116,
                         .z = k ? 74 : 49,
                         .yaw = PI * .5f,
                         .aim = PI * .5f,
                         .attack = .01f};
    enemies_step(&g, .033f, 0);
    assert(g.hull == 100 && !g.damage_event);
  }
  for (int evade = 0; evade < 2; evade++) {
    game_start(&g);
    g.launch = LOWER;
    g.x = 0;
    g.y = 60;
    g.z = 40;
    g.enemy[HUNTER] = (Beast){.x = 0, .y = 72, .z = 40, .yaw = PI};
    run_ticks(&g, 0, 9);
    assert(g.enemy[HUNTER].attack > 0 && g.hull == 100);
    if (evade)
      g.x = 9;
    run_ticks(&g, 0, 12);
    assert(g.hull == (evade ? 100 : 74));
    assert(g.enemy[HUNTER].cool > 0);
    run_ticks(&g, 0, 90);
    assert(g.damage_event == (unsigned)!evade);
  }
  for (int dodge = 0; dodge < 2; dodge++) {
    game_start(&g);
    g.launch = LOWER;
    g.x = 0;
    g.y = 71;
    g.z = 48;
    g.enemy[WALKER] =
        (Beast){.x = 0, .y = 84, .z = floor_depth(0, 84), .yaw = PI};
    run_ticks(&g, 0, 44);
    assert(g.enemy[WALKER].attack > 0 && g.hull == 100);
    if (dodge)
      g.x = 14;
    run_ticks(&g, 0, 6);
    assert(g.hull == (dodge ? 100 : 66));
    assert(dodge || (g.damage_event == 1 && g.attacker == WALKER));
  }
}
static void audio_test(void) {
  Game g;
  short samples[2048];
  game_init(&g, 0);
  game_start(&g);
  g.launch = LOWER;
  g.z = 40;
  for (int k = 0; k < COUNT_BEASTS; k++) {
    sound_init();
    g.enemy[k] = (Beast){.x = 30, .y = 0, .z = k ? 57 : 40};
    g.enemy[1 - k] = (Beast){.x = 300, .y = 300, .z = 90};
    enemies_step(&g, .05f, 0);
    float gain = g.enemy[k].noise;
    assert(gain > 0 && gain < .1f && g.enemy[k].pan > 0);
    for (int n = 0; n < 60; n++) {
      enemies_step(&g, .05f, 0);
      assert(fabsf(g.enemy[k].noise - gain) <= .066f);
      gain = g.enemy[k].noise;
    }
    assert(gain > .65f);
    Sound s = sound_read(&g);
    g.heading = PI;
    enemies_step(&g, .05f, 0);
    assert(g.enemy[k].pan < 0);
    g.heading = 0;
    double l = 0, r = 0;
    for (int i = 0; i < 400; i++) {
      sound_mix(s, samples, 1024);
      for (int j = 0; j < 2048; j += 2) {
        l += samples[j] * samples[j];
        r += samples[j + 1] * samples[j + 1];
      }
    }
    assert(r > 1.5 * l);
    s.hit++;
    s.attacker = k;
    int peak = 0;
    for (int n = 0; n < 12; n++) {
      sound_mix(s, samples, 1024);
      for (int j = 0; j < 2048; j++)
        if (abs(samples[j]) > peak)
          peak = abs(samples[j]);
    }
    assert(peak > 9000 && peak < 30000);
  }
}
// Sweep through both head meshes with a live attack. Rendering a new pose
// must not affect pursuit, hit timing, player controls or any other state.
static void walker_views(void) {
  Game g, snap;
  game_init(&g, 0);
  game_start(&g);
  g.launch = LOWER;
  g.lights = 1;
  g.enemy[HUNTER].x = 240;
  g.z = 45;
  for (int m = 0; m < 2; m++) {
    g.lights = m;
    for (int i = 0; i < 80; i++) {
      float d = 10 + .9f * i;
      g.enemy[WALKER] = (Beast){.x = 0,
                                .y = d,
                                .z = g.z + 30,
                                .yaw = PI,
                                .attack = 1.2f,
                                .alert = 3,
                                .aim = 1.4f};
      memcpy(&snap, &g, sizeof g);
      memset(scene_depth, 0, sizeof scene_depth);
      enemies_draw(&g, fb, 100);
      assert(!memcmp(&snap, &g, sizeof g));
      int count = 0;
      for (int y = 10; y < 186; y++)
        for (int x = 5; x < 235; x++)
          count += scene_depth[y][x] != 0;
      assert(count > 100 || (!m && d > 30));
      if (!m && d >= 35)
        assert(!count);
    }
  }
}

static void tap(Game *g, unsigned key) {
  tick(g, key);
  tick(g, 0);
}
static void visit(Game *g, int i) {
  g->x = g->obj[i].x;
  g->y = g->obj[i].y - 4;
  g->z = g->obj[i].z;
  g->speed = g->heave = g->yaw = 0;
}
static void recover(Game *g, int ch) {
  assert(story_complete(g) && g->cleared == ch - 1 && !g->campaign_dirty);
  g->x = g->y = g->z = 0;
  run_ticks(g, 0, 145);
  assert(!g->lift && g->hold > 4.7f && !g->campaign_dirty);
  run_ticks(g, 0, 202);
  assert(g->mode == MODE_WIN && g->cleared == ch && g->campaign_dirty &&
         !g->save_dirty && g->best == 711);
  game_draw(g, fb);
  g->campaign_dirty = 0;
}
static void campaign(void) {
  for (int en = 0; en < 2; en++) {
    Game g;
    game_init(&g, 711);
    g.en = en;
    Mission *m = &g.mission;
    tap(&g, COLLECT);
    assert(g.mode == MODE_CHAPTERS);
    tap(&g, DOWN);
    tap(&g, COLLECT);
    assert(g.mode == MODE_CHAPTERS && !m->chapter);
    game_draw(&g, fb);
    tap(&g, UP);
    tap(&g, COLLECT);
    assert(m->chapter == SHELF);
    tap(&g, DIVE);
    run_ticks(&g, 0, 215);
    assert(sound_read(&g).radio == 1 + en && sound_read(&g).sos);
    g.heading = atan2f(-54, 102) + 2 * PI;
    run_ticks(&g, 0, 46);
    assert(m->phase == 1);
    tap(&g, SONAR);
    assert(m->phase == 1);
    tap(&g, CANCEL);
    assert(g.mode == MODE_LOG);
    float oxygen = g.oxygen;
    tap(&g, LEFT);
    assert(m->cursor == 0);
    game_draw(&g, fb);
    run_ticks(&g, 0, 180);
    assert(g.oxygen == oxygen);
    tap(&g, CANCEL);
    visit(&g, 0);
    g.ping_cd = 0;
    tap(&g, SONAR);
    assert(m->phase == 2);
    run_ticks(&g, 0, 130);
    assert(!story_complete(&g));
    tap(&g, LIGHT);
    run_ticks(&g, 0, 95);
    assert(m->count == 4 && m->log[3] == TX_WHISPER);
    recover(&g, SHELF);
    tap(&g, COLLECT);
    assert(g.menu == 1);
    tap(&g, COLLECT);
    assert(m->chapter == GRAVEYARD);
    g.launch = LOWER;
    g.z = 4;
    g.battery = 0;
    tap(&g, SONAR);
    assert(m->phase == 1);
    visit(&g, 0);
    g.lights = 0;
    run_ticks(&g, 0, 55);
    assert(!m->scanned);
    tap(&g, LIGHT);
    run_ticks(&g, 0, 50);
    assert(m->scanned == 1 && m->phase == 1 && m->selection == 71);
    visit(&g, 1);
    game_draw(&g, fb);
    run_ticks(&g, 0, 50);
    assert(m->phase == 2);
    tap(&g, COLLECT);
    assert(!story_complete(&g));
    visit(&g, 0);
    tap(&g, COLLECT);
    recover(&g, GRAVEYARD);
    tap(&g, COLLECT);
    tap(&g, COLLECT);
    assert(m->chapter == HORIZON);
    g.launch = LOWER;
    g.z = 4;
    tap(&g, COLLECT);
    assert(g.mode == MODE_PLAY);
    visit(&g, 0);
    tap(&g, COLLECT);
    assert(g.mode == MODE_RELAYS);
    game_draw(&g, fb);
    tap(&g, COLLECT);
    assert(m->switches == 1);
    tap(&g, LEFT);
    tap(&g, COLLECT);
    assert(m->phase == 1 && m->switches == 7);
    visit(&g, 1);
    tap(&g, COLLECT);
    tap(&g, COLLECT);
    assert(m->feedback > 0 && g.mode == MODE_TUNE);
    game_draw(&g, fb);
    tap(&g, LEFT);
    assert(sound_read(&g).channel == 2);
    tap(&g, COLLECT);
    assert(m->phase == 2 && !story_complete(&g));
    tap(&g, COLLECT);
    assert(g.mode == MODE_REPLY);
    game_draw(&g, fb);
    if (en)
      tap(&g, DOWN);
    tap(&g, COLLECT);
    recover(&g, HORIZON);
    assert(g.ending == (en ? SENDS_CODE : MUTES_BEACON));
    game_start(&g);
    assert(!g.mission.chapter && g.cleared == 3 && !g.mission.count &&
           g.best == 711);
  }
  puts("OK: 3 chapters, sector selection, direction, radio, log, blackout, "
       "hull ID, relay, channel, two endings, RU/EN, legacy record");
}

int main(void) {
  campaign();
  setbuf(stdout, NULL);
  for (int k = 0; k < COUNT_BEASTS; k++) {
    const int routes[][3] = {
        {-96, 156, 232}, {24, 88, 180}, {124, 200, 280}, {-8, -28, 52}};
    for (int i = 0; i < 4; i++) {
      const int *p = routes[i];
      detour(k, p[0], p[1], p[2]);
      detour(k, p[0], p[2], p[1]);
    }
  }
  assert(!nav_line(WALKER, -501, 0, 0, 0));
  assert(!sight_clear(0, 0, 1, 0, 40, 1));
  assert(sight_clear(0, 0, 6, 0, 40, 6));
  walker_views();
  combat();
  audio_test();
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
  tick(&g, DOWN);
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
  g.x = 0;
  g.y = 60;
  g.z = 40;
  g.enemy[HUNTER] = (Beast){.x = 0, .y = 68, .z = 40, .yaw = PI};
  run_ticks(&g, 0, 24);
  assert(g.mode == MODE_LOSE && g.damage_event == 1 && g.attacker == HUNTER);
  game_start(&g);
  g.launch = LOWER;
  g.x = 0;
  g.y = 58;
  g.z = 45;
  for (int i = 0; i < 128; i++) {
    float angle = i * .051f;
    g.enemy[HUNTER] = (Beast){.x = 5 * cosf(angle),
                              .y = 58 + 28 * sinf(angle),
                              .z = 43,
                              .yaw = -angle,
                              .attack = .58f * (i % 20) / 20};
    g.enemy[WALKER] = (Beast){.x = -12 * cosf(angle),
                              .y = 74,
                              .z = 70,
                              .yaw = angle,
                              .attack = 1.55f * (i % 45) / 45};
    g.gaze = i % 2 ? 145 : 5;
    game_draw(&g, fb);
  }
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
  puts("OK: 160 Walker views, pursuit, attacks, cover, stereo, 128 monster "
       "views, RU/EN, "
       "inertia, surface, 5s hold, lift, 320 waterline views,  "
       "crane, instruments, cargo, docking at 10 m, loss, 400 boundary "
       "views");
}
