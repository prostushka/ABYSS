#include "game.h"
#include "sound.h"
#include "video.h"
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
PSP_MODULE_INFO("ABYSS05", PSP_MODULE_USER, 0, 5);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU);
static volatile int running = 1;
// The higher-priority audio thread snapshots only a completed buffer.
static volatile Sound mixstate[2];
static volatile unsigned front;
static short samples[1024 * 2] __attribute__((aligned(64)));
static int audio_thread(SceSize size, void *arg) {
  (void)size;
  (void)arg;
  int channel =
      sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, 1024, PSP_AUDIO_FORMAT_STEREO);
  if (channel < 0)
    return 0;
  sound_init();
  while (running) {
    Sound s = mixstate[front];
    sound_mix(s, samples, 1024);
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
  video_init();
  int best = 0;
  FILE *f = fopen("abyss.sav", "rb");
  if (f) {
    if (fscanf(f, "%d", &best) != 1 || best < 0 || best > 1000)
      best = 0;
    fclose(f);
  }
  Game g;
  game_init(&g, best);
  f = fopen("language.cfg", "rb");
  if (f) {
    g.en = fgetc(f) == '1';
    fclose(f);
  }
  f = fopen("watch.sav", "rb");
  if (f) {
    unsigned cleared, ending;
    if (fscanf(f, "AB05 %u %u", &cleared, &ending) == 2 && cleared <= 3 &&
        ending <= 2) {
      g.cleared = (int)cleared;
      g.ending = (int)ending;
    }
    fclose(f);
  }
  int logged = 0;
  uint64_t prev, now;
  sceRtcGetCurrentTick(&prev);
  unsigned res = sceRtcGetTickResolution();

  while (running) {
    SceCtrlData k = {0};
    k.Lx = k.Ly = 128;
    sceCtrlPeekBufferPositive(&k, 1);
    sceRtcGetCurrentTick(&now);
    float dt = (float)(now - prev) / res;
    prev = now;
    game_step(&g, input(k.Buttons), analog(k.Lx), analog(k.Ly), dt);
    if (g.quit)
      break;
    if (g.config_dirty) {
      f = fopen("language.cfg", "wb");
      if (f) {
        fputc(g.en ? '1' : '0', f);
        fclose(f);
      }
      g.config_dirty = 0;
    }
    mixstate[front ^ 1] = sound_read(&g);
    front ^= 1;
    if (g.campaign_dirty) {
      f = fopen("watch.sav", "wb");
      g.io_error = 1;
      if (f) {
        int n = fprintf(f, "AB05 %d %d\n", g.cleared, g.ending);
        if (!fclose(f) && n > 0)
          g.io_error = 0;
      }
      g.campaign_dirty = 0;
    }
    if (g.save_dirty) {
      f = fopen("abyss.sav", "wb");
      if (f) {
        fprintf(f, "%d\n", g.best);
        fclose(f);
        g.save_dirty = 0;
      }
    }
    game_draw(&g, pixels);
    video_show();
    if (++logged == 8)
      video_log_menu();
  }
  video_shutdown();
  sceKernelExitGame();
  return 0;
}
