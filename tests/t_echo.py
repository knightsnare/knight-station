import numpy as np
from kstest import render, iso
from scipy.signal import find_peaks
sr=48000; unit=1/1000
# 1) repeat spacing: Room... use FATTY? use COMB 6 tap1 only (~5.9 ms) to listen
x=np.zeros(sr*2); x[1000]=0.5
y,_=render(x,sr,**iso(prog=0,t1=1,fb=6,reverb=0,echo=100))
e=np.abs(y[:,0]); pk,_=find_peaks(e,height=0.01,distance=int(0.05*sr))
d=np.diff(pk)/sr*1000; print('echo 100 -> repeat spacing ms', np.round(d[:6],2), 'expected ~', round(100*unit*1000,2),'(+ loop filter delay)')
print('successive repeat ratio dB', np.round(20*np.log10(e[pk[1:]]/e[pk[:-1]]),2))
# 2) knob turned to 200 without PUSH: spacing must stay at 100
y,_=render(x,sr,**iso(prog=0,t1=1,fb=6,reverb=0,echo=100,knob_at=0,knob2=200))
e=np.abs(y[:,0]); pk,_=find_peaks(e,height=0.01,distance=int(0.05*sr))
print('knob turned to 200, NOT pushed -> still', np.round(np.diff(pk)[:3]/sr*1000,1))
# 3) push to set mid-way
y,_=render(np.r_[x, x],sr,**iso(prog=0,t1=1,fb=6,reverb=0,echo=100, push_at=sr*2, echo2=50))
e=np.abs(y[sr*2:,0]); pk,_=find_peaks(e,height=0.003,distance=int(0.03*sr))
print('after PUSH TO SET to 50:', np.round(np.diff(pk)[:6]/sr*1000,1))
# 4) full feedback bounded
x=np.zeros(sr*30); x[:sr]=0.3*np.random.default_rng(0).standard_normal(sr)
for ms in (1,5,40,255):
    y,_=render(x,sr,**iso(prog=0,t1=1,t2=1,fb=10,reverb=0,echo=ms))
    print(f'echo {ms:3} fb 10: peak {20*np.log10(np.abs(y).max()):+.1f} dBFS, level 25-30 s {20*np.log10(np.sqrt(np.mean(y[-5*sr:]**2))+1e-12):.1f} dBFS, finite {np.isfinite(y).all()}')
