#include "sound.h"
#include <math.h>
#include <string.h>
// Two continuous voices, footfalls, two windups, two damage samples.
enum { CALL, BREATH, STEP, JAWS, ROAR, BITE, SLAM, TRACKS };
typedef struct {
  uint32_t length[TRACKS];
  int16_t pcm[];
} Bank;
extern const Bank soundbank;
typedef struct {
  const int16_t *src;
  unsigned n, pos;
  float l, r;
} Track;
static Track tracks[TRACKS];
static Sound last;
static float sine[256], low, echo, master, left, right;
static uint32_t noise, phase1, phase2, phase3;
Sound sound_read(const Game *g) {
  Sound s = {0};
  s.active = g->mode == MODE_PLAY;
  s.loss = g->mode == MODE_LOSE;
  s.wind = fminf(1, fmaxf(0, 1.5f - g->z));
  s.ping = g->ping > 0;
  s.hit = g->damage_event;
  s.step = g->foot_event;
  s.attacker = g->attacker;
  for (int i = 0; i < 2; i++) {
    s.near[i] = g->lift > 0 ? 0 : g->enemy[i].noise;
    s.pan[i] = g->enemy[i].pan;
    s.warning[i] = g->enemy[i].attack > 0;
  }
  return s;
}
void sound_init(void) {
  unsigned at = 0;
  for (int i = 0; i < TRACKS; i++) {
    unsigned n = soundbank.length[i];
    tracks[i] =
        (Track){.src = soundbank.pcm + at, .n = n, .pos = i < 2 ? 0 : n};
    at += n;
  }
  for (int i = 0; i < 256; i++)
    sine[i] = sinf(i * 2 * PI / 256);
  last = (Sound){0};
  noise = 4117;
  phase1 = phase2 = phase3 = 0;
  master = low = echo = left = right = 0;
}
static short clip(float v) {
  if (v > 30000)
    return 30000;
  if (v < -30000)
    return -30000;
  return (short)v;
}
void sound_mix(Sound s, short *out, int frames) {
  // A monotonically increasing counter prevents duplicate impact sounds.
  if (s.hit && s.hit != last.hit)
    tracks[BITE + s.attacker].pos = 0;
  if (s.step && s.step != last.step)
    tracks[STEP].pos = 0;
  for (int i = 0; i < 2; i++)
    if (s.warning[i] && !last.warning[i])
      tracks[JAWS + i].pos = 0;
  if (s.ping && !last.ping)
    echo = 1;
  if (!s.active && !s.loss) {
    echo = 0;
    for (int i = STEP; i < TRACKS; i++)
      tracks[i].pos = tracks[i].n;
  }
  last = s;
  float dl[TRACKS], dr[TRACKS];
  unsigned live[TRACKS], n = 0;
  for (int i = 0; i < TRACKS; i++) {
    Track *t = &tracks[i];
    if (t->pos >= t->n)
      continue;
    int k = i == BREATH || i == STEP || i == ROAR || i == SLAM;
    float gain = i >= BITE ? 1 : s.active ? (i >= JAWS ? .88f : s.near[k]) : 0;
    float pan = s.pan[k] * (i >= BITE ? .20f : .54f);
    float l = gain * (1 - fmaxf(0, pan)), r = gain * (1 + fminf(0, pan));
    if (i < 2 && gain == 0 && fabsf(t->l) < .00001f && fabsf(t->r) < .00001f) {
      t->pos = (t->pos + frames / 2) % t->n;
      continue;
    }
    dl[i] = (l - t->l) * 2 / frames;
    dr[i] = (r - t->r) * 2 / frames;
    live[n++] = i;
  }
  // Bank is mono at 22050 Hz. Interpolate up to PSP stereo at 44100 Hz.

  for (int j = 0; j < frames; j++) {
    float l = 0, r = 0;
    if (!(j & 1)) {
      for (unsigned a = 0; a < n; a++) {
        int i = live[a];
        Track *t = &tracks[i];
        if (t->pos == t->n)
          continue;
        float v = t->src[t->pos++];
        if (i < 2 && t->pos == t->n)
          t->pos = 0;
        t->l += dl[i];
        t->r += dr[i];
        l += v * t->l;
        r += v * t->r;
      }
    } else {
      l = left;
      r = right;
    }
    phase1 += 3272380u;
    phase2 += 5639977u;
    phase3 += 72142050u;
    noise = noise * 1664525u + 1013904223u;
    float white = ((int)(noise >> 16) - 32768) / 32768.f;
    low = low * .97f + white * .03f;
    float env =
        sine[phase1 >> 24] * 220 + sine[phase2 >> 24] * 160 + low * 1300;
    env +=
        s.wind * (low * (2300 + 1100 * sine[phase2 >> 24]) + white * 75 - env);
    env += sine[phase3 >> 24] * echo * 2400;
    echo *= .99978f;
    master += ((float)s.active - master) * .003f;
    out[2 * j] = clip(master * env + (l + left) * .5f);
    out[2 * j + 1] = clip(master * env + (r + right) * .5f);
    left = l;
    right = r;
  }
}
