#include "video.h"
#include <pspdisplay.h>
#include <pspge.h>
#include <pspgu.h>
#include <pspkernel.h>
#include <stdio.h>
#include <string.h>
static unsigned int list[8192] __attribute__((aligned(64)));
static uintptr_t drawOffset;
#define DRIVER "GU32"

uint32_t pixels[STRIDE * H] __attribute__((aligned(64)));
static uintptr_t vram;
static unsigned lastBlank;
static int lcdMode, initStatus, transfer, first = 1;
static void record(const char *event, int reset) {
  void *addr = NULL;
  int pitch = 0, format = -1;
  int result = sceDisplayGetFrameBuf(&addr, &pitch, &format,
                                     PSP_DISPLAY_SETBUF_IMMEDIATE);
  FILE *fp = fopen("VIDEO.TXT", reset ? "w" : "a");
  if (!fp)
    return;
  fprintf(fp,
          "ABYSS 0.4.1 %s %s\nLCD=%08X init=%08X transfer=%08X "
          "get=%08X\nVRAM=%08X LCDaddr=%08X pitch=%d fmt=%d vblank=%u\n",
          DRIVER, event, (unsigned)lcdMode, (unsigned)initStatus,
          (unsigned)transfer, (unsigned)result, (unsigned)vram,
          (unsigned)(uintptr_t)addr, pitch, format,
          (unsigned)sceDisplayGetVcount());
  if (!reset && result >= 0 && addr &&
      (((uintptr_t)addr & 0x1fffffff) == vram ||
       ((uintptr_t)addr & 0x1fffffff) == vram + sizeof(pixels)) &&
      pitch == STRIDE) {
    volatile uint32_t *p = (volatile uint32_t *)((uintptr_t)addr | 0x40000000u);
    fprintf(fp, "sample=%08X %08X %08X\n", (unsigned)p[100], (unsigned)p[6400],
            (unsigned)p[12700]);
  }
  fclose(fp);
}
static void wait_frame(void) {
  if ((unsigned)sceDisplayGetVcount() == lastBlank)
    sceDisplayWaitVblankStart();
  sceDisplayWaitVblankStart();
  lastBlank = sceDisplayGetVcount();
}
void video_init(void) {
  vram = (uintptr_t)sceGeEdramGetAddr();
  lcdMode = sceDisplaySetMode(PSP_DISPLAY_MODE_LCD, W, H);
  record("boot", 1);
  initStatus = sceGuInit();
  if (initStatus < 0) {
    record("GU_INIT_FAILED", 0);
    return;
  }
  sceGuStart(GU_DIRECT, list);
  sceGuDrawBuffer(GU_PSM_8888, (void *)0, STRIDE);
  sceGuDispBuffer(W, H, (void *)sizeof(pixels), STRIDE);
  sceGuDepthBuffer((void *)(2 * sizeof(pixels)), STRIDE);
  sceGuOffset(2048 - W / 2, 2048 - H / 2);
  sceGuViewport(2048, 2048, W, H);
  sceGuScissor(0, 0, W, H);
  sceGuEnable(GU_SCISSOR_TEST);
  sceGuClearColor(0xff171517);
  sceGuClear(GU_COLOR_BUFFER_BIT);
  sceGuFinish();
  sceGuSync(GU_SYNC_FINISH, GU_SYNC_WHAT_DONE);
  sceDisplayWaitVblankStart();
  sceGuDisplay(GU_DISPLAY_ON);
  sceDisplayWaitVblankStart();

  lastBlank = sceDisplayGetVcount();
  record("ready", 0);
}

void video_show(void) {
  if (initStatus < 0) {
    wait_frame();
    return;
  }
  sceKernelDcacheWritebackRange(pixels, sizeof(pixels));
  transfer = sceGuStart(GU_DIRECT, list);
  if (transfer < 0) {
    wait_frame();
    return;
  }
  sceGuCopyImage(GU_PSM_8888, 0, 0, W, H, STRIDE, pixels, 0, 0, STRIDE,
                 (void *)(vram + drawOffset));
  sceGuTexSync();
  sceGuFinish();
  transfer = sceGuSync(GU_SYNC_FINISH, GU_SYNC_WHAT_DONE);
  wait_frame();
  drawOffset = (uintptr_t)sceGuSwapBuffers();

  if (first) {
    first = 0;
    sceDisplayWaitVblankStart();
    record("first frame", 0);
  }
}
void video_shutdown(void) {

  if (initStatus >= 0)
    sceGuTerm();
}
void video_log_menu(void) { record("menu", 0); }
