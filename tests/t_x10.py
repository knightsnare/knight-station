# DELAY 10x and two-program tests
import numpy as np
from kstest import render, iso
from scipy.signal import find_peaks
sr = 48000
def peaks(y, ch, h=0.02, dist=0.2):
    e = np.abs(y[:, ch]); pk, _ = find_peaks(e, height=h, distance=int(dist * sr)); return pk
x = np.zeros(sr * 9); x[2400] = 0.5
for clock in (0, 1):
    y, _ = render(x, sr, **iso(prog=12, t1=1, fb=6, reverb=0, echo=120, x10=1, clock=clock))
    pk = (peaks(y, 0) - 2400) / sr * 1000
    assert abs(pk[0] - 1200) < 2 and abs(pk[1] - 2400) < 3, pk
    print('clock', clock, 'ECHO 10x @120 -> repeats ms', np.round(pk[:3]))
y, _ = render(x, sr, **iso(prog=15, t1=1, t2=1, t3=1, t4=1, fb=5, reverb=0, echo=200, x10=1))
pl = (peaks(y, 0) - 2400) / sr * 1000; pr = (peaks(y, 1) - 2400) / sr * 1000
print('REPEAT 4 10x @200 -> L', np.round(pl[:3]), 'R', np.round(pr[:3]))
assert abs(pl[0] - 500) < 3 and abs(pr[0] - 1000) < 3 and abs(pl[1] - 1500) < 3
# 10x off: original timing (ECHO tap at 255 ms)
y, _ = render(x, sr, **iso(prog=12, t1=1, fb=6, reverb=0, echo=120, x10=0))
pk = (peaks(y, 0, dist=0.05) - 2400) / sr * 1000; assert abs(pk[0] - 255) < 2, pk; print('10x off: first repeat', round(pk[0]))
# two programs: balanced level, other row ignored
n = np.random.default_rng(1).standard_normal(sr * 3) * 0.1
a, _ = render(n, sr, **iso(prog=2, t1=1, t2=1, t3=1, t4=1, fb=0, echo=100))
b, _ = render(n, sr, **iso(prog=2, prog2=5, t1=1, t2=1, t3=1, t4=1, fb=0, echo=100))
d = 20 * np.log10(np.sqrt(np.mean(b[sr:] ** 2)) / np.sqrt(np.mean(a[sr:] ** 2))); print('two programs vs one: %+.2f dB' % d)
assert abs(d) < 1.5
c, _ = render(n, sr, **iso(prog=2, prog2=13, t1=1, t2=1, t3=1, t4=1, fb=0, echo=100)); assert np.allclose(a, c)
# 10x at full feedback stays bounded
z = np.zeros(sr * 40); z[:sr] = 0.3 * np.random.default_rng(0).standard_normal(sr)
y, _ = render(z, sr, **iso(prog=12, t1=1, fb=10, reverb=0, echo=255, x10=1, clock=1))
assert np.isfinite(y).all() and np.abs(y).max() < 4.0; print('10x fb 10 peak %.2f' % np.abs(y).max())
print('t_x10 OK')
