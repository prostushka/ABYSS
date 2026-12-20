#include "game.h"
#include <math.h>
#include <pspaudio.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspge.h>
#include <pspkernel.h>
#include <psppower.h>
#include <psprtc.h>
#include <stdio.h>
#include <string.h>
PSP_MODULE_INFO("ABYSS02", PSP_MODULE_USER, 0, 2);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU);
static volatile int running = 1;
static volatile int at_sea = 0, audio_mode = 0, audio_ping = 0,
                    audio_impact = 0, audio_threat = 0;
static short samples[1024 * 2] __attribute__((aligned(64)));
static int audio_thread(SceSize size, void *arg) {
  (void)size;
  (void)arg;
  int channel =
      sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, 1024, PSP_AUDIO_FORMAT_STEREO);
  if (channel < 0)
    return 0;
  float sine[256];
  for (int i = 0; i < 256; i++)
    sine[i] = sinf(i * 2 * PI / 256);
  uint32_t phase1 = 0, phase2 = 0, phase3 = 0, noise = 4117;
  float low = 0, pe = 0, ie = 0;
  int lastp = 0, lasti = 0;
  while (running) {
    int wind = at_sea;
    int ping = audio_ping, impact = audio_impact,
        active = audio_mode == MODE_PLAY, threat = audio_threat;
    if (ping && !lastp)
      pe = 1;
    if (impact && !lasti)
      ie = 1;
    lastp = ping;
    lasti = impact;
    for (int i = 0; i < 1024; i++) {
      phase1 += 3272380u;
      phase2 += 5639977u;
      phase3 += 72142050u;
      noise = noise * 1664525u + 1013904223u;
      float white = ((int)((noise >> 16) & 65535) - 32768) / 32768.f;
      low = low * .97f + white * .03f;
      float a = active ? (sine[phase1 >> 24] * 220 + sine[phase2 >> 24] * 160 +
                          low * 1300)
                       : 0;
      if (wind && active)
        a = low * (2300 + 1100 * sine[(phase1 >> 24) / 8]) + white * 75;
      if (active && threat)
        a += sine[phase2 >> 24] * 430;
      if (active) {
        a += sine[phase3 >> 24] * pe * 2400 + low * ie * 7200;
        pe *= .99978f;
        ie *= .9996f;
      } else {
        pe = ie = 0;
      }
      short v = (short)a;
      samples[i * 2] = v;
      samples[i * 2 + 1] = v;
    }
    sceKernelDcacheWritebackRange(samples, sizeof samples);
    if (sceAudioOutputBlocking(channel, PSP_AUDIO_VOLUME_MAX, samples) < 0)
      break;
  }
  sceAudioChRelease(channel);
  return 0;
}
static void start_audio(void) {
  int t = sceKernelCreateThread("abyss_audio", audio_thread, 0x18, 0x4000,
                                PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU, 0);
  if (t >= 0)
    sceKernelStartThread(t, 0, 0);
}

static int exit_cb(int a, int b, void *c) {
  (void)a;
  (void)b;
  (void)c;
  running = 0;
  return 0;
}
static int cb_thread(SceSize a, void *b) {
  (void)a;
  (void)b;
  int cb = sceKernelCreateCallback("exit_callback", exit_cb, 0);
  sceKernelRegisterExitCallback(cb);
  sceKernelSleepThreadCB();
  return 0;
}
static void callbacks(void) {
  int t = sceKernelCreateThread("callbacks", cb_thread, 0x11, 0x1000, 0, 0);
  if (t >= 0)
    sceKernelStartThread(t, 0, 0);
}
static unsigned input(unsigned k) {
  return ((k & PSP_CTRL_SELECT) ? LOOK : 0) | ((k & PSP_CTRL_UP) ? UP : 0) |
         ((k & PSP_CTRL_DOWN) ? DOWN : 0) | ((k & PSP_CTRL_LEFT) ? LEFT : 0) |
         ((k & PSP_CTRL_RIGHT) ? RIGHT : 0) |
         ((k & PSP_CTRL_LTRIGGER) ? DIVE : 0) |
         ((k & PSP_CTRL_RTRIGGER) ? RISE : 0) |
         ((k & PSP_CTRL_CROSS) ? COLLECT : 0) |
         ((k & PSP_CTRL_SQUARE) ? LIGHT : 0) |
         ((k & PSP_CTRL_TRIANGLE) ? SONAR : 0) |
         ((k & PSP_CTRL_START) ? START : 0) |
         ((k & PSP_CTRL_CIRCLE) ? CANCEL : 0);
}
static float analog(int n) {
  float f = (n - 128) / 128.f;
  if (f > -.17f && f < .17f)
    return 0;
  return f;
}
int main(void) {
  callbacks();
  start_audio();
  scePowerSetClockFrequency(333, 333, 166);
  sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
  sceDisplaySetMode(0, W, H);
  unsigned char *vram = (unsigned char *)sceGeEdramGetAddr();
  uint32_t *fb[2] = {(uint32_t *)vram, (uint32_t *)(vram + STRIDE * H * 4)};
  int best = 0;
  FILE *f = fopen("abyss.sav", "rb");
  if (f) {
    if (fscanf(f, "%d", &best) != 1 || best < 0 || best > 1000)
      best = 0;
    fclose(f);
  }
  Game g;
  game_init(&g, best);
  int idx = 0;
  uint64_t prev, now;
  sceRtcGetCurrentTick(&prev);
  unsigned res = sceRtcGetTickResolution();
  unsigned last = sceDisplayGetVcount();
  while (running) {
    SceCtrlData k = {0};
    k.Lx = k.Ly = 128;
    sceCtrlPeekBufferPositive(&k, 1);
    sceRtcGetCurrentTick(&now);
    float dt = (float)(now - prev) / res;
    prev = now;
    game_step(&g, input(k.Buttons), analog(k.Lx), analog(k.Ly), dt);
    at_sea = g.z <= 0;
    audio_mode = g.mode;
    audio_ping = g.ping > 0;
    audio_impact = g.flash > 0;
    audio_threat = g.alert > 0 && g.z > 2;
    if (g.save_dirty) {
      f = fopen("abyss.sav", "wb");
      if (f) {
        fprintf(f, "%d\n", g.best);
        fclose(f);
        g.save_dirty = 0;
      }
    }
    game_draw(&g, fb[idx]);
    sceKernelDcacheWritebackRange(fb[idx], STRIDE * H * 4);
    if (sceDisplayGetVcount() == last)
      sceDisplayWaitVblankStart();
    sceDisplayWaitVblankStart();
    sceDisplaySetFrameBuf(fb[idx], STRIDE, PSP_DISPLAY_PIXEL_FORMAT_8888,
                          PSP_DISPLAY_SETBUF_IMMEDIATE);
    idx ^= 1;
    last = sceDisplayGetVcount();
  }
  sceKernelExitGame();
  return 0;
}
