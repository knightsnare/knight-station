# Nodal analysis of the SST-282 LPF-1 (Bruton-transformed elliptic ladder, GIC FDNRs), values from ANA-1 schematic
import numpy as np
R101,R103,R111,R112 = 24.5e3,23.2e3,24.3e3,12.4e3
R102,R107,R113 = 11.3e3,20.0e3,4.32e3
def D(Ca,Ra,Rb,Rc,Cb): return Ca*Cb*Ra*Rc/Rb          # GIC FDNR: Z = 1/(s^2 D)
D1 = D(1000e-12,10e3,4.22e3,10e3,1000e-12)
D2 = D(1000e-12,10e3,5.90e3,10e3,1000e-12)
D3 = D(1000e-12,10e3,4.02e3,10e3,1000e-12)
C107 = 1000e-12
def H(f):
    s=2j*np.pi*f
    Y=lambda Z: 1/Z
    ysh1=Y(R102+1/(s*s*D1)); ysh2=Y(R107+1/(s*s*D2)); ysh3=Y(R113+1/(s*s*D3)); yout=s*C107
    g1,g3,g5,g7=1/R101,1/R103,1/R111,1/R112
    # nodes 1,2,3,4(out); source Vin=1 through g1
    A=np.array([[g1+g3+ysh1,-g3,0,0],[-g3,g3+g5+ysh2,-g5,0],[0,-g5,g5+g7+ysh3,-g7],[0,0,-g7,g7+yout]],complex)
    b=np.array([g1,0,0,0],complex)
    return np.linalg.solve(A,b)[3]
fs=np.array([100,1000,3000,5000,6000,6500,7000,7200,7500,7800,8000,8500,9000,10000,12000,15000,20000])
for f in fs: print(f'{f:6d} Hz {20*np.log10(abs(H(f))):+7.2f} dB')
# find notches
ff=np.linspace(5000,40000,35001); m=np.array([abs(H(f)) for f in ff])
from scipy.signal import argrelmin
print('notches at', [round(ff[i]) for i in argrelmin(m)[0]])
print('passband max/min 20-6k:', max(20*np.log10(abs(H(f))) for f in np.linspace(20,6000,600)), min(20*np.log10(abs(H(f))) for f in np.linspace(20,6000,600)))
for nm,(r,d) in {'1':(R102,D1),'2':(R107,D2),'3':(R113,D3)}.items(): print('branch',nm,'zero at %.0f Hz'%(1/(2*np.pi*np.sqrt(r*d))))
