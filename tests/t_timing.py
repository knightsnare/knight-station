import numpy as np
from kstest import render, iso
import sys
sys.path.insert(0,'.')
progs = open('../Source/DSP/KS282Programs.h').read()
import re
rows = re.findall(r'\{\s*"([^"]+)",\s*\{([^}]*)\}\s*\}', progs)
fail = 0
import os
OFF=float(os.environ.get('OFF','0.30'))
for sr in (44100, 48000, 96000):
    unit = 1.0  # ms (16 samples at 16 kHz)
    for pi_, (name, taps) in enumerate(rows):
        taps = [int(t) for t in taps.split(',')]
        for pair in range(4):
            x = np.zeros(int(sr*0.4)); x[100] = 1.0
            kw = iso(prog=pi_); kw[f't{pair+1}'] = 1
            y,_ = render(x, sr, **kw)
            for side in (0,1):
                tap = taps[pair*2+side]
                h = y[:,side]
                pk = (np.argmax(np.abs(h)) - 100)/sr*1000
                exp = tap*unit
                err = pk - exp - OFF
                if abs(err) > 0.06: fail += 1; print(f'FAIL {sr} {name} tap{pair*2+side+1} exp {exp:.2f} got {pk:.2f}')
    print(sr, 'timing checked')
print('timing failures:', fail)
