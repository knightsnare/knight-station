import numpy as np, subprocess, os, tempfile
from scipy import signal
HERE = os.path.dirname(os.path.abspath(__file__))
def render(x, sr=48000, **kw):
    x = np.asarray(x, np.float32)
    ch = 1 if x.ndim == 1 else 2
    d = tempfile.mkdtemp()
    fi, fo = os.path.join(d,'i.f32'), os.path.join(d,'o.f32')
    x.tofile(fi)
    args = [os.path.join(HERE,'ksrender'), fi, fo, str(sr), str(ch)] + [f'{k}={v}' for k,v in kw.items()]
    r = subprocess.run(args, capture_output=True, text=True)
    y = np.fromfile(fo, np.float32).reshape(-1,2)
    import shutil; shutil.rmtree(d, ignore_errors=True)
    return y, r
# defaults for isolating the wet path: direct off, only taps given
def iso(**kw):
    base = dict(direct=0, t1=0, t2=0, t3=0, t4=0, fb=0)
    base.update(kw); return base
