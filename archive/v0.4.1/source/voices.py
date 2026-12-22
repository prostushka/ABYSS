"""Synthesise all monster sounds from scratch, mono at half PSP sample rate."""
import numpy as np
from numpy import sin,cos,pi,exp
import struct
rng=np.random.default_rng(42)
rate=22050
bank=[]

def timeline(seconds):return np.arange(int(rate*seconds))/rate
def band(t,hz,width):
    f=np.fft.rfftfreq(len(t),1/rate)
    y=np.fft.irfft(np.fft.rfft(rng.standard_normal(len(t)))*exp(-((f-hz)/width)**2),len(t))
    return y/y.std()
def wave(f):return np.cumsum(f)*2*pi/rate
def swell(t,start,end):
    return sin(pi*np.clip((t-start)/(end-start),0,1))**2
def pulse(t,when,length):
    v=np.maximum(t-when,0)
    return (1-exp(-v/.003))*exp(-v/length)
def store(y,peak,loop=False):
    if loop:
        n=int(.35*rate)
        a=np.linspace(0,1,n)
        y[:n]=a*y[:n]+(1-a)*y[-n:]
        y=y[:-n]
    else:
        for i in (.055,.133,.237):
            j=int(i*rate)
            y[j:]+=y[:-j]*(.32-i*.68)
        y[:90]*=np.linspace(0,1,90)
        y[-900:]*=np.linspace(1,0,900)
    y=y-np.mean(y)
    y=np.tanh(y/(y.std()*3.1))*peak
    bank.append(np.asarray(y,dtype='<i2'))

# Hunter. An uneasy pair of close pitches beneath an intermittent whale call.
t=timeline(7.7)
v=wave(93+2.6*sin(2*t)+1.2*sin(17*t))
m=wave(415-155*t/8+48*sin(1.7*t)+2.8*sin(33*t))
y=.34*sin(v)+.23*sin(1.032*v)+.14*sin(v*2)+.09*band(t,145,51)
y+=(swell(t,.1,3.8)+.68*swell(t,4.7,7.45))*(.66*sin(m)+.21*sin(m*2.013)+.11*band(t,480,100))
for t0 in [.45,3.84,5.6]:
    for j in range(7):
        y+=pulse(t,t0+j*.068+.006*j*j,.021)*(.6*band(t,1400,540)+.76*sin(2.1*m))
store(y,4750,True)

# Wanderer. Ragged breathing through gills, two beating fundamentals,
# and a low groan with changing vocal formants.
t=timeline(8.15)
p=wave(48+3*sin(1.3*t)+1.3*sin(9*t)+1.2*band(t,7,5))
air=swell(t,.08,3.2)+swell(t,3.28,7.86)
y=.4*sin(p)+.37*sin(2.017*p)+.24*sin(2*pi*102*t)
y+=air*(.45*band(t,190,88)+.18*band(t,520,260)+.068*band(t,1220,605))
y+=swell(t,2.52,6.9)*(.65*sin(p*3)+.44*sin(4*p)+.24*sin(7*p)+.18*sin(11*p))
store(y,5350,True)

# Each physical footfall has a delayed second thud and a gravel wash.
t=timeline(1.35)
p=wave(49+108*exp(-19*t))
y=pulse(t,.02,.31)*(1.5*sin(p)+.9*sin(2*p)+.5*band(t,110,55))
y+=pulse(t,.155,.38)*(.57*band(t,202,130)+.12*band(t,1250,440))
store(y,7100)

# Attack cues. Teeth opening and air being drawn through the titan's throat.
t=timeline(.68)
p=wave(184+690*t+28*sin(62*t))
y=swell(t,0,.62)*(.72*sin(p)+.49*sin(1.35*p)+.45*band(t,730,490))
for j in range(4):y+=pulse(t,.012+j*.046,.035)*band(t,1660,600)
store(y,6250)
t=timeline(1.63)
p=wave(54+29*t+4*sin(23*t)+band(t,18,8))
y=swell(t,0,1.56)*(sin(2*p)+.74*sin(3*p)+.57*sin(6*p)+.22*band(t,580,314))
y+=swell(t,.84,1.59)*band(t,215,95)
store(y,7900)

# Two different hull damage events. Scraping enamel vs a massive blow.
for giant in [False,True]:
    t=timeline(2.14 if giant else 1.52)
    p=wave((54 if giant else 91)+145*exp(-24*t))
    y=pulse(t,0,.4)*(1.9*sin(p)+1.24*sin(p*2)+.79*band(t,132,90))
    y+=pulse(t,0,.063)*band(t,1210,950)*2
    for f in ([157,229,364,539,1180] if giant else [284,391,721,973]):
        y+=pulse(t,.005,.54)*sin(t*pi*2*f+.6*sin(16*t))*.4
    if giant:
        y+=pulse(t,.26,.56)*(.92*band(t,82,43)+.42*band(t,193,85))
    else:
        for j in range(4):y+=pulse(t,.078*j+.075,.09)*band(t,1630-225*j,680)
        y+=swell(t,.09,1.03)*(.6*sin(wave(1020-680*t+40*sin(70*t)))+.35*band(t,923,280))
    store(y,15400)
with open('sound.bin','wb') as out:
    out.write(struct.pack('<7I',*(len(y) for y in bank)))
    for y in bank:out.write(y.tobytes())
