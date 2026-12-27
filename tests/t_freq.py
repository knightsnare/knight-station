import numpy as np
from kstest import render, iso
for sr in (44100, 48000, 96000):
    x = np.zeros(int(sr*0.5)); x[1000] = 0.25
    y,_ = render(x, sr, **iso(prog=0, t1=1))   # tap 1 (L) only, Room 1 = 20 ms
    h = y[:,0]; n = len(h)
    H = np.fft.rfft(h*4, n); f = np.fft.rfftfreq(n, 1/sr)
    mag = 20*np.log10(np.abs(H)+1e-12)
    ref = np.interp(1000, f, mag)
    pts = [20,50,100,1000,3000,5000,6000,6500,7000,7500,8000,9000,10000,12000]
    print(sr, ' '.join(f'{p}:{np.interp(p,f,mag)-ref:+.2f}' for p in pts))
    band = (f>=20)&(f<=6000)
    print('   20-6k range: %+.2f .. %+.2f dB' % ((mag[band]-ref).min(), (mag[band]-ref).max()))
