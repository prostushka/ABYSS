"""Original voxel sculptures. Merge coplanar faces on each articulated part.
Local axes: right, forward, up. The GPU image uses only the visible surface.
"""
import math
import struct
from collections import defaultdict

vox = {}
parts = []
def box(x,y,z,X,Y,Z,c):
    for i in range(x,X):
        for j in range(y,Y):
            for k in range(z,Z):
                if c: vox[i,j,k]=c
                else: vox.pop((i,j,k),None)
def ball(x,y,z,rx,ry,rz,c):
    for i in range(math.floor(x-rx),math.ceil(x+rx)):
        for j in range(math.floor(y-ry),math.ceil(y+ry)):
            for k in range(math.floor(z-rz),math.ceil(z+rz)):
                if ((i+.5-x)/rx)**2+((j+.5-y)/ry)**2+((k+.5-z)/rz)**2<=1:
                    vox[i,j,k]=c
def stem(a,b,c):
    count=1+int(2*math.dist(a[:3],b[:3]))
    for i in range(count+1):
        x,y,z,r=[u+(v-u)*i/count for u,v in zip(a,b)]
        ball(x,y,z,r,r,r,c)
def finish(bone):
    faces=[]
    for axis in range(3):
        u,v=(axis+1)%3,(axis+2)%3
        for sign in (-1,1):
            planes=defaultdict(dict)
            for p,col in vox.items():
                q=list(p);q[axis]+=sign
                if tuple(q) not in vox:
                    planes[p[axis]+int(sign>0)][p[u],p[v]]=col
            for plane,cells in planes.items():
                for x,y in sorted(cells):
                    if (x,y) not in cells:continue
                    c=cells[x,y]
                    w=h=1
                    while cells.get((x+w,y))==c:w+=1
                    while all(cells.get((x+i,y+h))==c for i in range(w)):h+=1
                    for i in range(w):
                        for j in range(h): del cells[x+i,y+j]
                    pos=[0]*3
                    pos[axis]=plane;pos[u]=x;pos[v]=y
                    faces.append(struct.pack('bbbBBBBB',*pos,w,h,axis*2+int(sign>0),c,bone))
    vox.clear()
    parts.extend(faces)

# Hunter. Back, belly, dorsal blade, pectoral fins and gill slits.
ball(0,4,0,6.6,16.3,6.1,1)
ball(0,13,.4,5.6,7.6,4.7,1)
for (x,y,z) in vox:
    if z< -2:vox[x,y,z]=3 if z<-4 else 2
    if z>=4:vox[x,y,z]=4
for z in range(4,11):
    box(-1,-6, z,1,6-(z-4)*5//3,z+1,4 if z<7 else 1)
for s in (-1,1):
    for i in range(9):
        x=s*(5+i)-(s==1)
        box(x,1-i, -2-i//3,x+1,9-2*i,-1-i//3,2 if i<4 else 1)
    for i in (0,2,4): box(5 if s>0 else -7,5+i,-2,7 if s>0 else -5,6+i,2,5)
# Massive blunt head, orange lamps in dark sockets.
box(-6,13,-5,6,23,-1,0)
box(-5,17,-2,5,20,0,5)
for s in (-1,1):
    a=3 if s>0 else -6
    box(a,15,0,a+3,18,3,5)
    box(a+int(s<0),16,1,a+2+int(s<0),18,2,6)
    box(a+int(s<0),17,1,a+2+int(s<0),19,2,7)
    box(a,14,2,a+3,18,3,4)
for x in (-4,-2,1,3):
    y=19-int(abs(x+.5)>3)
    box(x,y,-2 if abs(x+.5)>3 else -1,x+1,y+1,1,8)
finish(0)
ball(0,14,-3,4.9,6.3,1.8,3)
box(-4,14,-3,4,19,-2,5)
for x in (-3,2):box(x,18,-3,x+1,19,-1,8)
finish(1)
stem((0,-7,0,4.3),(0,-18,0,1.6),1)
for z in range(9):
    for side in (-1,1):
        h=z if side>0 else -z-1
        box(-1,-20-z*3//4,h,1,-14-z,h+1,4 if z<3 else 1)
finish(2)
for i in range(5):
    x=2*i-4
    for j in range(9-(i%2)):
        y=8-j//3-int(math.sin(j*.8+i)*1.3)
        box(x,y,-5-j,x+1,y+2,-4-j,2)
    finish(3+i)
hunter=len(parts)
# Wanderer. Emaciated torso, ribs, neck, hanging seaweed.
ball(0,0,29,6,4.4,5,10)
stem((0,0,30,4),(0,0,42,5),10)
ball(0,0,43,9.3,5.3,8.5,10)
stem((-9,0,46,3.8),(9,0,46,3.8),10)
stem((0,1,47,4),(0,4,56,4.2),10)
for s in (-1,1):
    for j in range(4):
        z=39+2*j
        stem((s,5,z,.98),(s*(5+j*.7),3.7,z+1.6,1),11)
    stem((s*1.3,5,46,.86),(s*8,3.1,48,1),11)
    for z in (50,52,54):
        box(2 if s>0 else -4,3,z,4 if s>0 else -2,6,z+1,12)
for i in range(16):
    x=math.sin(i*math.pi/8)*5.5;y=math.cos(i*math.pi/8)*4
    stem((x,y,31,1.7),(x*1.35,y*1.32,25-i%4,1.4),14+i%2)
for i in range(6):
    stem((-9+i,2,49,1.1),(-10+i,4,44-i%4*2,.87),14+i%2)
finish(0)
# Single sunken eye, angular brow, hooked nose, downturned mouth and ears.
ball(0,4,58.5,6.1,5.5,7.6,10)
ball(0,6,55,4.8,4,4.6,10)
ball(0,3,53,4,3.6,3.9,10)
box(-4,8,57,4,10,62,12)
box(-3,9,58,3,10,61,6)
box(-2,9,58,2,11,61,7)
box(-1,11,58,1,12,61,5)
box(-1,12,60,0,13,61,16)
for s in (-1,1):
    stem((s*.8,10,61.3,1),(s*4,8,62.4,1.3),11)
    ball(5.5*s,4,57.5,1.35,1.35,2.4,13)
    stem((s*2.7,9,56.5,1),(s*4,7,57,1.3),11)
    stem((s*1.4,10,53.7,.84),(s*3.4,9,52.4,.85),12)
box(-2,9,53,2,11,54,12)
box(-1,9,55,1,12,58,11)
box(-2,9,55,2,11,56,13)
finish(1)
for side,s in enumerate((-1,1)):
    # Hand and forearm as a swinging, tapered limb with bent elbow.
    stem((9*s,0,46,3.7),(12*s,-1,30,2.15),10)
    stem((12*s,-1,30,2.55),(12*s,3,17,1.6),10)
    ball(12*s,3,15,3.4,2.1,4.4,10)
    for i in range(4):
        a=(10+i*1.55)*s
        stem((a,3,13,1.05),(a,4,7+(i-1)**2*.52,.84),11)
    stem((10*s,4,16,1.35),(8*s,6,12,.91),11)
    for i in range(3):
        stem(((9+i)*s,1,35+i*2,1),((10+i)*s,2,30+i*2,.86),14+i%2)
    finish(2+side)
    stem((s*3,0,28,3.7),(s*4,2,15,2.4),10)
    stem((s*4,2,15,2.5),(s*5,0,3,1.9),10)
    ball(5*s,1.5,2,3.4,5.3,2.3,13)
    box(2 if s>0 else -8,-1,0,8 if s>0 else -2,7,2,13)
    for i in range(3):
        x=(3+i*2)*s
        box(x-1,5,0,x+1,9-i,2,11)
    finish(4+side)
print('Merged quads', hunter,len(parts)-hunter)
with open('creatures.bin','wb') as f:
    f.write(struct.pack('<II',hunter,len(parts)-hunter))
    f.writelines(parts)
