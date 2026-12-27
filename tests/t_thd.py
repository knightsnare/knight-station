import numpy as np
import os
FREQ=float(os.environ.get("FREQ","400"))
from kstest import render, iso
from scipy import signal
sr=48000
def thdn(amp_dbfs):
    amp=10**(amp_dbfs/20); t=np.arange(int(sr*2))/sr; x=amp*np.sin(2*np.pi*FREQ*t)
    y,_=render(x,sr,**iso(prog=0,t1=1)); s=y[sr//2:,0].astype(np.float64)
    # notch 1 kHz, band-limit 20-20k
    b,a=signal.iirnotch(FREQ, 2, sr); r=signal.filtfilt(b,a,s)
    # fit-and-subtract for accuracy
    tt=np.arange(len(s))/sr; M=np.c_[np.sin(2*np.pi*FREQ*tt),np.cos(2*np.pi*FREQ*tt)]
    c,*_=np.linalg.lstsq(M,s,rcond=None); res=s-M@c
    return 100*np.sqrt(np.mean(res**2))/np.sqrt(np.mean((M@c)**2))
for d in (-0.5,-1,-3,-6,-12,-20,-30,-40):
    print(f'{d:6} dBFS  THD+N {thdn(d):.3f}%')
# idle noise
x=np.zeros(sr*3); y,_=render(x,sr,**iso(prog=0,t1=1,t2=1,t3=1,t4=1))
n=y[sr:,0]; print('idle noise, all taps up: %.1f dBFS rms' % (20*np.log10(np.sqrt(np.mean(n**2)))))
print('dynamic range vs full-scale sine: %.1f dB' % (-3.01 - 20*np.log10(np.sqrt(np.mean(n**2)))))
