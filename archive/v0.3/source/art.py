# Procedural game textures, native resolution, generated once at build time
import numpy as np, math,random
from PIL import Image,ImageDraw,ImageFont
random.seed(13);R=random.randrange
Y,X=np.mgrid[:272,:480]
def surface():
 global im,d
 im=Image.new('RGBA',(480,272));d=ImageDraw.Draw(im)
def box(x,y,w,h,c):d.rectangle((x,y,x+w-1,y+h-1),c)
def line(a,b,c,w=1):d.line([a,b],c,w)
def dot(x,y,r,c):d.ellipse((x-r,y-r,x+r,y+r),c)
def plate(x,y,w,h,r,c):
 d.polygon([(x+r,y),(x+w-r,y),(x+w,y+r),(x+w,y+h-r),(x+w-r,y+h),(x+r,y+h),(x,y+h-r),(x,y+r)],c)
def save(name,im):
 a=np.asarray(im).copy();a[a[:,:,3]==0]=0
 open(name+'.bin','wb').write(a.tobytes())
surface()
for i,c in enumerate(['#080b10','#3f4749','#242b2f','#161d21','#575b59','#303638','#1a2023','#0a1012']):
 plate(i*2-5,i*2-5,489-4*i,225-4*i,37-i*2,c)
plate(11,11,457,190,20,(0,0,0,0))
for i,c in enumerate(['#080e10','#535a59','#707370','#32393a','#22282b','#191f23']):
 box(0,186+i*2,480,100,c)
for x in [9,305]:
 for i,c in enumerate(['#080e10','#41484a','#686e6c','#353c40','#252c2e','#0f1719','#495353','#081012']):
  plate(x+i,192+i,165-2*i,74-2*i,12-i,c)
for x in [7,175,303,472]:
 for y in [37,157,200,257]:
  dot(x,y,4,'#0c1012');dot(x,y-1,3,'#555b59');line((x-2,y),(x+2,y-2),'#14181b',2)
for i,c in enumerate(['#0b1014','#626767','#454e50','#282f32','#252a30','#101618','#394846','#132022','#030d0b']):
 r=54-i*2
 plate(240-r,222-r,r*2,r*2,int(r*.56),c)
a=np.array(im).astype(float);rng=np.random.default_rng(16)
D=np.hypot(X-240,Y-222)
noise=rng.normal(0,4,X.shape)+rng.normal(0,3,(136,240)).repeat(2,0).repeat(2,1)
a[:,:,:3]+=noise[:,:,None]*np.where((a[:,:,1]<22),.2,1)[:,:,None]
a[:,:,:3]+=np.exp(-abs(D-36)/14)[:,:,None]*[1,44,15]
save('panel',Image.fromarray(np.uint8(a.clip(0,255))))
surface()
l=np.exp(-np.hypot(X-357,Y-55)/32)
sky=np.stack([6+Y*.18+115*l,11+Y*.23+130*l,23+Y*.26+140*l],2)
sky+=rng.normal(0,2,X.shape)[:,:,None]
im=Image.fromarray(np.uint8(sky)).convert('RGBA');d=ImageDraw.Draw(im)
for i in range(310):
 v=R(65,205);dot(R(480),R(109),int(i%27==1),(v,v,v+22))
dot(357,55,17,'#e1ebef')
for i in range(28):
 x=R(-13,14);y=R(-13,14)
 if x*x+y*y<190:dot(357+x,55+y,R(1,4),'#c4d2dc')
for y in range(112,272):
 box(0,y,480,1,'#0a1421')
 for i in range(43):
  x=R(480);v=R(4,36)
  if abs(x-357)<R(10,30)+(y-112)*.32 and R(3):v=R(48,180)
  box(x,y,R(2,14),R(1,4),(v,v+10,v+23))
save("sea",im)
# Cyrillic 8x12 mask
f=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf',13)
with open('font.bin','wb') as out:
 for n in range(256):
  m=Image.new('L',(8,12));ImageDraw.Draw(m).text((0,-2),bytes([n if n>=32 and n!=152 else 32]).decode('cp1251','ignore'),255,font=f)
  out.write(np.packbits(np.array(m)>82,axis=1).tobytes())
y,x=np.mgrid[-512:512,-512:512]
z=80+0.14*y+0.19*abs(x)+0.00025*(x*x+y*y)+7*np.cos(x/27)*np.sin(y/20)+2*np.sin(x/6)*np.cos(y/9)
mat=rng.integers(0,5,x.shape)
for i in range(5000):
 a,b=R(5,1018),R(5,1018);r=R(1,5)
 z[a-r:a+r,b-r:b+r]-=R(1,6)
for a,b,h,ang in [(18,105,58,-.38),(-92,170,87,.24),(143,215,115,.6)]:
 u=(x-a)*math.cos(ang)+(y-b)*math.sin(ang)
 v=(y-b)*math.cos(ang)-(x-a)*math.sin(ang)-28
 w=np.clip((np.hypot(u,v*1.1)-37)/55,0,1)
 z=z*w+(h+np.floor(np.sin(x/4)+np.cos(y/5)))*(1-w)
 hull=(abs(u)<32)&(abs(v)<np.minimum(8,(33-abs(u))*.61+1))
 z[hull]=h-10;mat[hull]=6
 rail=hull&((abs(v)>6)|(abs(u)>26))
 z[rail]-=2;mat[rail]=7
 for cx,cy,s,t,k,material in [(13,0,7,5,18,8),(13,0,6,4,22,9),(20,1,2,2,25,10),(-13,0,1,1,28,8),(-12,0,5,1,13,7),(-1,0,4,4,12,8),(-22,0,3,3,13,7)]:
  mask=(abs(u-cx)<=s)&(abs(v-cy)<=t);z[mask]=h-k;mat[mask]=material
for ax,ay,bx,by,h in [(0,0,18,105,58),(18,105,-92,170,87),(-92,170,143,215,115)]:
 t=np.clip(((x-ax)*(bx-ax)+(y-ay)*(by-ay))/((bx-ax)**2+(by-ay)**2),0,1)
 r=np.hypot(x-ax-(bx-ax)*t,y-ay-(by-ay)*t)
 z=np.where((mat<6)&(r<22),np.maximum(z,h-5-29*np.maximum(0,1-t*3)-np.maximum(0,r-10)*.6),z)
np.uint16(np.clip(z,22,304).astype(int)+mat*512).tofile('floor.bin')
