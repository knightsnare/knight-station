import numpy as np, sys
from kstest import render, iso
from scipy import signal
sr=48000
def band(x, fc):
    sos=signal.butter(4,[fc/2**(1/6),fc*2**(1/6)],'bandpass',fs=sr,output='sos'); return signal.sosfilt(sos,x)
def t60(fb, fc=500, seeds=(1,2,3,4), dur=16, **kw):
    acc=None
    for sd in seeds:
        rng=np.random.default_rng(sd); n=int(sr*dur); x=np.zeros(n)
        b=band(rng.standard_normal(int(sr*2)),fc); x[:len(b)]=0.1*b/np.std(b)
        base=dict(prog=3,t1=1,t2=1,t3=1,t4=1,fb=fb,long=1); base.update(kw)
        y,_=render(x,sr,**iso(**base)); s=band(y[:,0]+y[:,1],fc)
        st=int(sr*2.05); e=s[st:]**2
        acc=e if acc is None else acc+e
    sch=np.cumsum(acc[::-1])[::-1]; sdb=10*np.log10(sch/sch[0]+1e-30)
    tt=np.arange(len(sdb))/sr
    i0=np.argmax(sdb<-5); i1=np.argmax(sdb<-25)
    if i1<=i0: return float('nan')
    sl=np.polyfit(tt[i0:i1:50],sdb[i0:i1:50],1)[0]; return -60/sl
if __name__=='__main__':
    fb=float(sys.argv[1]) if len(sys.argv)>1 else 10
    for long in (1,0):
        print('LONG' if long else 'MEDIUM', 'fb',fb, ' '.join(f'{fc}:{t60(fb,fc=fc,long=long):.2f}' for fc in (63,125,250,500,1000,2000,4000,6000)))
