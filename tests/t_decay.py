import numpy as np, sys
from kstest import render, iso
from scipy import signal
sr=48000
rng=np.random.default_rng(1)
def band(x, fc):
    sos=signal.butter(4,[fc/2**(1/6),fc*2**(1/6)],'bandpass',fs=sr,output='sos'); return signal.sosfilt(sos,x)
def t60(fb, fc=500, long=1, prog=3, lf=0, hf=0, reverb=1, echo=120, dur=14):
    n=int(sr*dur); x=np.zeros(n); b=band(rng.standard_normal(int(sr*2)),fc); x[:len(b)]=0.1*b/np.std(b)
    y,_=render(x,sr,**iso(prog=prog,t1=1,t2=1,t3=1,t4=1,fb=fb,long=long,lf=lf,hf=hf,reverb=reverb,echo=echo))
    s=band(y[:,0]+y[:,1],fc)
    # energy envelope in 20 ms windows after source stops
    st=int(sr*2.0)+int(0.3*sr); w=int(0.02*sr)
    e=np.array([np.mean(s[i:i+w]**2) for i in range(st,n-w,w)])
    edb=10*np.log10(e+1e-20); edb-=edb[0]
    tt=np.arange(len(edb))*0.02
    # fit -5..-25 dB region (T20 extrapolated), stop before noise floor
    m=(edb<-3)&(edb>-25)
    if m.sum()<3: return float('nan'), edb
    first=np.argmax(edb<-3); last=np.argmax(edb<-25) if (edb<-25).any() else len(edb)
    sl=np.polyfit(tt[first:last],edb[first:last],1)[0]
    return -60/sl, edb
if __name__=='__main__':
    for fb in [float(a) for a in sys.argv[1:]]:
        T,_=t60(fb); print(f'fb {fb:4.1f}  T60@500Hz {T:.2f} s')
