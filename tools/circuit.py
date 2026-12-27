# SST-282 ANA-1 analogue path -> filter coefficients for the Knight Station engine (all values from schematic 0029/3)
import numpy as np, sympy as sp
from scipy import signal
s = sp.symbols('s')
# ---------- LPF-1 (= LPF-2 = LPF-3) ----------
R101,R103,R111,R112 = 24.5e3,23.2e3,24.3e3,12.4e3
R102,R107,R113 = 11.3e3,20.0e3,4.32e3
D = lambda Rb: 1e-9*1e-9*10e3*10e3/Rb
D1,D2,D3 = D(4.22e3),D(5.90e3),D(4.02e3); C107=1000e-12
V1,V2,V3,V4 = sp.symbols('V1 V2 V3 V4')
y = lambda Z: 1/Z
eqs = [ (V1-1)/R101 + (V1-V2)/R103 + V1*y(R102+1/(s**2*D1)),
        (V2-V1)/R103 + (V2-V3)/R111 + V2*y(R107+1/(s**2*D2)),
        (V3-V2)/R111 + (V3-V4)/R112 + V3*y(R113+1/(s**2*D3)),
        (V4-V3)/R112 + V4*s*C107 ]
sol = sp.solve(eqs,[V1,V2,V3,V4],dict=True)[0]
H = sp.simplify(sp.together(sol[V4]))
num,den = sp.fraction(sp.together(H))
num = sp.Poly(sp.expand(num),s); den = sp.Poly(sp.expand(den),s)
b = np.array([float(c) for c in num.all_coeffs()]); a = np.array([float(c) for c in den.all_coeffs()])
b,a = b/a[0], a/a[0]
z,p,k = signal.tf2zpk(b,a)
z = z[np.abs(z)<1e8]   # drop numerically infinite zeros
print('LPF1 order num/den', len(z), len(p))
print('zeros Hz', np.round(np.abs(z)/2/np.pi), ' poles Hz', np.round(np.abs(p)/2/np.pi))
k = k  # keep
w=2*np.pi*np.array([100,1000,6000,7000,7500,8000,8500]); _,h=signal.freqs_zpk(z,p,k,w)
print('check dB', np.round(20*np.log10(np.abs(h)),2))
gd_w=2*np.pi*np.array([500,1000,2000,3000]); 
ww=np.linspace(2*np.pi*10,2*np.pi*9000,20000); _,hh=signal.freqs_zpk(z,p,k,ww); ph=np.unwrap(np.angle(hh)); gd=-np.gradient(ph,ww)
print('LPF1 group delay ms @500/1k/2k/3k/5k:', [round(np.interp(2*np.pi*f,ww,gd)*1000,3) for f in (500,1000,2000,3000,5000)])
np.savez('lpf1_zpk.npz',z=z,p=p,k=k)
