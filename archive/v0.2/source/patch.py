s=open('../../v0.1/source/game.c').read()
s=s[:s.index('static const char*glyphs')]+s[s.index('static uint32_t fog'):s.index('static void environment')]+s[s.index('static void monster'):s.index('static void gauge')]
s=s.replace('void game_init','''extern const unsigned short terrain[];
extern const uint32_t dashboard[],port[];
extern const unsigned char glyph[];
static int bottom(float x,float y){return terrain[((int)(y+512))*1024+(int)(x+512)]&511;}
void game_init''').replace('g->z=32','g->z=-4').replace('0,0,32,0','0,0,0,0')
s=s.replace('g->mode==MODE_TITLE){','g->mode==MODE_TITLE){g->clock+=dt;').replace('else if(p&SONAR)','else if(p&SONAR)')
s=s.replace('g->elapsed+=dt;', '''g->clock+=dt;
 if(g->launch<3){
 if(g->launch==0&&!(p&(DIVE|COLLECT)))return;
 g->launch+=dt;g->z=-4+g->launch*2;return;}
 if(p&LOOK)g->pitch=g->pitch==0?52:g->pitch>0?-45:0;
 g->elapsed+=dt;''')
a=s.index('g->x=clamp');b=s.index(' // A light')
s=s[:a]+'''float nx=clamp(g->x+sinf(g->heading)*vel*dt,-500,500),ny=clamp(g->y+cosf(g->heading)*vel*dt,-500,500);
 if(bottom(nx,ny)>=g->z+2){g->x=nx;g->y=ny;}
 g->z=clamp(g->z+vert*dt*9,0,minf(300,bottom(g->x,g->y)-2));
 if(p&COLLECT)for(int i=0;i<ART;i++)if(!g->obj[i].taken&&dist(g,&g->obj[i])<16){g->obj[i].taken=1;g->cargo++;g->notice=2;break;}
 if(g->cargo==ART&&g->z==0&&g->x*g->x+g->y*g->y<=100){g->mode=MODE_WIN;g->score=(int)(g->oxygen*5+g->hull*3+g->battery*2);if(g->score>g->best){g->best=g->score;g->save_dirty=1;}return;}
 '''+s[b:]
s=s.replace('if(md<10','g->mz=clamp(g->mz,4,bottom(g->mx,g->my)-2);if(md<10').replace('g->mx-=dx','g->mx-=dx').replace('g->mz-=dz/(md+.01f)*8;', 'g->mz-=dz/(md+.01f)*8;g->mx=clamp(g->mx,-500,500);g->my=clamp(g->my,-500,500);')
s=s.replace('static int project','static int horizon;static int project').replace('d>220','d3(dx,dy,z-g->z)>=100').replace('96+(z','horizon+(z').replace('126:35','100:35')
open('game.c','w').write(s)
