import numpy as np, subprocess
from kstest import render, iso
sr=48000; t=np.arange(sr*2)/sr
ok=lambda c: 'PASS' if c else 'FAIL'
# POWER off = bit-exact bypass
x=np.c_[0.3*np.sin(2*np.pi*440*t), 0.2*np.sin(2*np.pi*330*t)].astype(np.float32)
y,_=render(x,sr,power=0); print('power off bit-exact bypass:', ok(np.array_equal(y,x)))
# DIRECT at 0 dB, taps off, input unity -> output == input (stereo kept, zero latency)
y,_=render(x,sr,**iso(direct=1)); err=np.max(np.abs(y-x)); print('direct path unity/zero-latency, max err %.1e:'%err, ok(err<2e-4))
# MIXED/DRY: dry mutes taps
y,_=render(x[:,0],sr,**iso(t1=1,t2=1,mixed=0)); print('DRY mutes taps (out %.1f dBFS):'%(20*np.log10(np.abs(y[sr//2:]).max()+1e-12)), ok(np.abs(y[sr//2:]).max()<1e-3))
# INPUT LEVEL keeps the direct/tap ratio
r=[]
for lv in (3,5,8):
    y,_=render(x[:,0]*0.1,sr,**iso(in_=0) if False else dict(direct=1,t1=1,t2=0,t3=0,t4=0,fb=0,**{'in':lv}))
    r.append(20*np.log10(np.std(y[sr:,0])))
print('input level changes output level (dB):', np.round(r,1))
# Meter: sine at known level -> LEDs
def led(db_in):
    a=10**(db_in/20); s=a*np.sin(2*np.pi*1000*t)
    _,res=render(s,sr,meter=1,**iso(t1=1)); v=[float(l.split()[1]) for l in res.stdout.split('\n') if l][-1]
    return v
for d in (-33,-20,-10,-3,0,3):
    v=led(d); lit=[th for th in (-30,-15,-6,0) if v>=th]
    print(f'sine peak {d:+} dBFS -> meter {v:+.1f} dB, LEDs lit {lit}')
# Program change crossfade: no click (compare largest sample-to-sample jump)
s=0.3*np.sin(2*np.pi*220*np.arange(sr*3)/sr)
y,_=render(s,sr,**iso(t1=1,t2=1,t3=1,t4=1,prog=0,prog2=12,prog_at=sr*3//2))
jump=np.max(np.abs(np.diff(y[sr:,0]))); base=np.max(np.abs(np.diff(y[sr//2:sr,0])))
print('program switch: max step %.3f vs steady %.3f:'%(jump,base), ok(jump<2.5*base))
# Speed
x=np.random.default_rng(0).standard_normal((sr*60,2)).astype(np.float32)*0.1
for srr in (48000,96000):
    _,res=render(x,srr,**iso(t1=1,t2=1,t3=1,t4=1,fb=7,bench=1)); print(srr, res.stderr.strip())
