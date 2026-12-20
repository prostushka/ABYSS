#include "game.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
static uint32_t fb[STRIDE*H];
static void image(char*name){FILE*f=fopen(name,"wb");assert(f);fprintf(f,"P6\n%d %d\n255\n",W,H);for(int y=0;y<H;y++)for(int x=0;x<W;x++){uint32_t c=fb[y*STRIDE+x];unsigned char p[3]={c&255,(c>>8)&255,(c>>16)&255};fwrite(p,1,3,f);}fclose(f);}
int main(void){Game g;game_init(&g,0);assert(g.mode==MODE_TITLE);game_draw(&g,fb);image("title.ppm");game_step(&g,START,0,0,.033f);assert(g.mode==MODE_PLAY);game_step(&g,0,0,0,.033f);game_step(&g,UP,0,0,.1f);assert(g.y>0);game_step(&g,SONAR,0,0,.033f);assert(g.ping>0&&g.battery<100);game_step(&g,0,0,0,.033f);game_step(&g,LIGHT,0,0,.033f);assert(!g.lights);game_step(&g,0,0,0,.033f);game_step(&g,START,0,0,.033f);assert(g.mode==MODE_PAUSE);game_step(&g,0,0,0,.033f);game_step(&g,START,0,0,.033f);assert(g.mode==MODE_PLAY);for(int i=0;i<ART;i++){g.x=g.obj[i].x;g.y=g.obj[i].y;g.z=g.obj[i].z;game_step(&g,0,0,0,.01f);game_step(&g,COLLECT,0,0,.01f);assert(g.obj[i].taken);}
 g.x=g.obj[3].x;g.y=g.obj[3].y;g.z=g.obj[3].z;game_step(&g,0,0,0,.01f);game_step(&g,COLLECT,0,0,.01f);assert(g.mode==MODE_WIN&&g.best>0&&g.save_dirty);game_start(&g);g.oxygen=.001;game_step(&g,0,0,0,.1);assert(g.mode==MODE_LOSE);game_start(&g);g.x=5;g.y=72;g.z=43;g.heading=.12f;g.elapsed=30;g.mx=30;g.my=124;g.mz=41;game_draw(&g,fb);image("dive.ppm");for(int i=0;i<3000&&g.mode==MODE_PLAY;i++){game_step(&g,(i%100<50)?UP:RIGHT,0,0,.033f);if(i%25==0)game_draw(&g,fb);}puts("PASS: controls, movement, sonar, lighting, pause, salvage, victory, score and oxygen loss; framebuffer rendered.");return 0;}
