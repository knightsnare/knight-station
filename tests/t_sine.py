import numpy as np
from kstest import render, iso
sr=48000
def lvl(fr, amp=0.25, **kw):
    t=np.arange(int(sr*1.5))/sr; x=amp*np.sin(2*np.pi*fr*t)
    y,_=render(x,sr,**iso(prog=0,t1=1,**kw)); s=y[int(sr*0.5):,0]
    return 20*np.log10(np.sqrt(np.mean(s**2))/(amp/np.sqrt(2)))
ref=lvl(1000)
for fr in [20,30,50,100,200,500,2000,4000,5000,6000,6500,7000,7500,8000]: print(fr, round(lvl(fr)-ref,2))
print('abs 1k gain dB', round(ref,2))
