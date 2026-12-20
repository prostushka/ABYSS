#include "video.h"
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspge.h>
#include <stdio.h>
#include <string.h>
#ifndef LCD16
#include <pspgu.h>
static unsigned int list[8192] __attribute__((aligned(64)));
static uintptr_t drawOffset;
#define DRIVER "GU32"
#else
#define DRIVER "LCD16"
#endif
uint32_t pixels[STRIDE*H] __attribute__((aligned(64)));
static uintptr_t vram;
static unsigned lastBlank;
static int lcdMode, initStatus, transfer, first=1;
static void record(const char *event,int reset) {
  void *addr=NULL;
  int pitch=0,format=-1;
  int result=sceDisplayGetFrameBuf(&addr,&pitch,&format,PSP_DISPLAY_SETBUF_IMMEDIATE);
  FILE *fp=fopen("VIDEO.TXT",reset?"w":"a");
  if(!fp) return;
  fprintf(fp,"ABYSS 0.2.1 %s %s\nLCD=%08X init=%08X transfer=%08X get=%08X\nVRAM=%08X LCDaddr=%08X pitch=%d fmt=%d vblank=%u\n",
    DRIVER,event,(unsigned)lcdMode,(unsigned)initStatus,(unsigned)transfer,(unsigned)result,
    (unsigned)vram,(unsigned)(uintptr_t)addr,pitch,format,(unsigned)sceDisplayGetVcount());
  if(!reset && result>=0 && addr &&
    (((uintptr_t)addr&0x1fffffff)==vram || ((uintptr_t)addr&0x1fffffff)==vram+sizeof(pixels)) && pitch==STRIDE){
    volatile uint32_t *p=(volatile uint32_t *)((uintptr_t)addr|0x40000000u);
    fprintf(fp,"sample=%08X %08X %08X\n",(unsigned)p[100],(unsigned)p[6400],(unsigned)p[12700]);
  }
  fclose(fp);
}
static void wait_frame(void){
  if((unsigned)sceDisplayGetVcount()==lastBlank)sceDisplayWaitVblankStart();
  sceDisplayWaitVblankStart();
  lastBlank=sceDisplayGetVcount();
}
void video_init(void) {
  vram=(uintptr_t)sceGeEdramGetAddr();
  lcdMode=sceDisplaySetMode(PSP_DISPLAY_MODE_LCD,W,H);
  record("boot",1);
#ifdef LCD16
  // Fixed LCD address. No GE render list, VRAM readback or buffer swaps required.
  sceDisplayWaitVblankStart();
  initStatus=sceDisplaySetFrameBuf((void*)vram,STRIDE,PSP_DISPLAY_PIXEL_FORMAT_565,PSP_DISPLAY_SETBUF_NEXTVSYNC);
  sceDisplayWaitVblankStart();
#else
  initStatus=sceGuInit();
  if(initStatus<0){record("GU_INIT_FAILED",0);return;}
  sceGuStart(GU_DIRECT,list);
  sceGuDrawBuffer(GU_PSM_8888,(void*)0,STRIDE);
  sceGuDispBuffer(W,H,(void*)sizeof(pixels),STRIDE);
  sceGuDepthBuffer((void*)(2*sizeof(pixels)),STRIDE);
  sceGuOffset(2048-W/2,2048-H/2);
  sceGuViewport(2048,2048,W,H);
  sceGuScissor(0,0,W,H);
  sceGuEnable(GU_SCISSOR_TEST);
  sceGuClearColor(0xff171517);
  sceGuClear(GU_COLOR_BUFFER_BIT);
  sceGuFinish();
  sceGuSync(GU_SYNC_FINISH,GU_SYNC_WHAT_DONE);
  sceDisplayWaitVblankStart();
  sceGuDisplay(GU_DISPLAY_ON);
  sceDisplayWaitVblankStart();
#endif
  lastBlank=sceDisplayGetVcount();
  record("ready",0);
}
#ifdef LCD16
static inline unsigned pack565(unsigned c){
  return ((c>>3)&31u)|((c>>5)&0x7e0u)|((c>>8)&0xf800u);
}
#endif
void video_show(void) {
#ifdef LCD16
  wait_frame();
  volatile uint32_t *dst=(volatile uint32_t *)(vram|0x40000000u);
  for(unsigned y=0;y<H;++y){
    const uint32_t *src=pixels+y*STRIDE;
    for(unsigned x=0;x<W;x+=2)
      dst[x/2]=pack565(src[x])|(pack565(src[x+1])<<16);
    dst+=STRIDE/2;
  }
  __asm__ volatile ("sync" ::: "memory");
#else
  if(initStatus<0){wait_frame();return;}
  sceKernelDcacheWritebackRange(pixels,sizeof(pixels));
  transfer=sceGuStart(GU_DIRECT,list);
  if(transfer<0){wait_frame();return;}
  sceGuCopyImage(GU_PSM_8888,0,0,W,H,STRIDE,pixels,0,0,STRIDE,(void*)(vram+drawOffset));
  sceGuTexSync();
  sceGuFinish();
  transfer=sceGuSync(GU_SYNC_FINISH,GU_SYNC_WHAT_DONE);
  wait_frame();
  drawOffset=(uintptr_t)sceGuSwapBuffers();
#endif
  if(first){first=0;sceDisplayWaitVblankStart();record("test",0);}
}
void video_shutdown(void){
#ifndef LCD16
  if(initStatus>=0)sceGuTerm();
#endif
}
void video_log_menu(void){record("menu",0);}
