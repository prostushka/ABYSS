import math
p=['1:0x4000:0.2','2:0x100:0.3']
a=x=y=0;z=2;t=5.3
for X,Y,Z in [(18,105,48),(-92,170,77),(143,215,105),(0,0,0)]:
 n=math.atan2(X-x,Y-y);d=(n-a+math.pi)%(2*math.pi)-math.pi
 r=abs(d)/1.45
 p.append(f'{t:.4f}:{32 if d>0 else 128}:{r:.4f}');t+=r+.22
 m=math.hypot(X-x,Y-y)/13;v=abs(Z-z)/9
 p += [f'{t:.4f}:16:{m:.4f}',f'{t:.4f}:{256 if Z>z else 512}:{v+(1 if not Z else 0):.4f}'];t+=m+.25
 if Z:p.append(f'{t:.4f}:16384:0.2')
 print(t);t+=.45;x,y,z,a=X,Y,Z,n
open('press','w').write(','.join(p))
