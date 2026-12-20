p='game.c'
s=open(p).read().replace('if(g->mode==MODE_WIN||g->mode==MODE_LOSE){if(p','if(g->mode==MODE_WIN||g->mode==MODE_LOSE){if(g->mode==MODE_WIN&&g->launch>0){g->clock+=dt;g->launch=maxf(0,g->launch-dt*1.5f);return;}if(p')
s=s.replace('if(g->launch<3&&g->z>-1)','if(g->mode==MODE_PLAY&&g->launch<3&&g->z>-1)').replace('if(g->mode==MODE_PLAY){hud','if(g->mode==MODE_WIN&&g->launch>0){msg(147,"ПОДЪЕМ НА БОРТ",GREEN);return;}if(g->mode==MODE_PLAY){hud')
s=s.replace('horizon=89-(int)g->pitch','horizon=72-(int)g->pitch').replace('g->pitch==0?52:g->pitch>0?-45','g->pitch==0?48:g->pitch>0?-60')
s=s.replace('if(y>113&&(!crane||y>179))','if(y>113)').replace('src+dx,(480-dx)*4);if(dx)memcpy(p+480-dx,src,dx*4);','src+dx,(480-dx)*4);if(dx)memcpy(p+480-dx,src,dx*4);if(crane&&y>113){memcpy(p,src,225*4);memcpy(p+434,src+434,46*4);}')
s=s.replace('if(g->mode==MODE_TITLE){rect(112,55,216,42,BLACK);mid(57,"A B Y S S",3,GREEN);','if(g->mode==MODE_TITLE){rect(120,51,202,45,BLACK);rect(120,51,2,45,GREEN);label(133,55,"A B Y S S",2,GREEN);label(134,81,"НОЧНАЯ ВАХТА   0.2",1,DIM);')
s=s.replace('if((j-cap)%17==1)b+=base/9;', '''int sub=(int)((j-y)*t*.014f);
 int rust=((unsigned)(xx*53+yy*101+sub*7717)*2654435761u)>>27;
 if(rust<6)mat=6;
 b=b*(88+rust)/105;
 if((j-cap)%17==1)b+=base/9;''')
s=s.replace('int r=clamp(135/d,2,18);','int r=clamp(103/d,2,16);')
s=s.replace('if(g->flash>0){rect(12','if(g->hull<30&&((int)(g->clock*2)&1))label(335,181,"! КОРПУС !",1,RED);if(g->flash>0){rect(12')
s=s.replace('float beam=(g->lights?1.f/(1+2.7f*k*k):.09f);','float beam=(g->lights?1.f/(1+2.1f*k*k):.09f);')
s=s.replace('int range=(int)sqrtf(dx*dx+dy*dy);','int range=(int)ceilf(sqrtf(dx*dx+dy*dy));')
s=s.replace('if(g->launch<3)return;','if(g->launch<3)return;')
s=s.replace('float range=g->ping>0?300:105;', 'float range=g->ping>0?300:105;')
# avoid red contact and gold lights behind the terrain
s=s.replace('static void monster(Game*g)', '''static int blocked(Game*g,float x,float y,float z,float d){
 int n=(int)d3(x-g->x,y-g->y,z-g->z);
 for(int j=1;j<n-1;j++){float f=(float)j/n;if(bottom(g->x+(x-g->x)*f,g->y+(y-g->y)*f)<g->z+(z-g->z)*f)return 1;}return d<0;}
static void monster(Game*g)''').replace('if(d>(g->lights?100:35))','if(blocked(g,g->mx,g->my,g->mz,d)||d>(g->lights?100:35))').replace('int r=clamp(103/d','if(blocked(g,o->x,o->y,o->z,d))continue;int r=clamp(103/d')
s=s.replace('if(g->mode==MODE_TITLE){g->clock','if(g->mode==MODE_TITLE){g->clock')
open(p,'w').write(s)
p='main.c';s=open(p).read().replace('audio_mode=0','at_sea=0,audio_mode=0').replace('int ping=audio_ping','int wind=at_sea;int ping=audio_ping').replace('if(active&&threat)','if(wind&&active)a=low*(2300+1100*sine[(phase1>>24)/8])+white*75;if(active&&threat)').replace('audio_mode=g.mode;', 'at_sea=g.z<=0;audio_mode=g.mode;')
s=s.replace('unsigned res=sceRtcGetTickResolution();','unsigned res=sceRtcGetTickResolution();unsigned last=sceDisplayGetVcount();').replace('idx^=1;sceDisplayWaitVblankStart();','idx^=1;unsigned frame=sceDisplayGetVcount();if(frame-last<2)sceDisplayWaitVblankStart();last=frame;')
# pace to a fixed two vblanks measured from previous presentation
s=s.replace('sceDisplayWaitVblankStart();sceDisplaySetFrameBuf','if(sceDisplayGetVcount()==last)sceDisplayWaitVblankStart();sceDisplayWaitVblankStart();sceDisplaySetFrameBuf').replace('unsigned frame=sceDisplayGetVcount();if(frame-last<2)sceDisplayWaitVblankStart();last=frame;', 'last=sceDisplayGetVcount();')
open(p,'w').write(s)
