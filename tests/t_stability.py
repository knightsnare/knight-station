import numpy as np
from kstest import render, iso
sr=48000; rng=np.random.default_rng(3)
def pink(n):
    w=rng.standard_normal(n); f=np.fft.rfft(w); k=np.arange(len(f)); k[0]=1; return np.fft.irfft(f/np.sqrt(k),n)
worst=-200; bad=0
cases=[]
for long in (1,0):
  for lf in (0,10):
    for hf in (0,10):
      cases.append(('pink',dict(long=long,lf=lf,hf=hf)))
for fr in (31,47,63,82,100,125,160,200,250,315,400):
  for long in (1,0): cases.append((fr,dict(long=long)))
for src,kw in cases:
    n=sr*40; x=np.zeros(n)
    if src=='pink': s=pink(sr*15); s=0.3*s/np.max(np.abs(s)); x[:len(s)]=s
    else: t=np.arange(sr*10)/sr; x[:sr*10]=0.5*np.sin(2*np.pi*src*t)
    y,_=render(x,sr,**iso(prog=3,t1=1,t2=1,t3=1,t4=1,fb=10,in_=5) if False else iso(prog=3,t1=1,t2=1,t3=1,t4=1,fb=10,**kw))
    if not np.all(np.isfinite(y)): print('NaN!',src,kw); bad+=1; continue
    tail=y[-sr*3:]; lvl=20*np.log10(np.sqrt(np.mean(tail**2))+1e-12); pk=np.max(np.abs(y))
    worst=max(worst,lvl)
    flag = 'FAIL' if lvl>-70 else 'ok'
    if lvl>-70: bad+=1
    print(f'{str(src):5} {kw}  peak {20*np.log10(pk):+.1f} dBFS  tail(37-40s) {lvl:.1f} dBFS {flag}')
print('worst tail', round(worst,1), 'failures', bad)
