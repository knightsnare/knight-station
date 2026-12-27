# Render every factory preset through the engine, level-match it, check it, and
# write the factory bank (C++ header + JSON). usage: python3 validate_presets.py
import json, os, sys, subprocess, tempfile, math
import numpy as np
import pyloudnorm as pyln
from multiprocessing import Pool

HERE = os.path.dirname(os.path.abspath(__file__))
RENDER = os.path.join(HERE, '..', '..', 'tests', 'ksrender')
SR = 48000
PROGS = ['ROOM 1', 'ROOM 2', 'ROOM 3', 'ROOM 4', 'COMB 6', 'COMB 10', 'COMB 22', 'COMB 38',
         'FATTY', 'CLOUD', 'SLAP 1', 'SLAP 2', 'ECHO', 'REPEAT 2', 'REPEAT 3', 'REPEAT 4']

from design_presets import loaded, inv_loaded
def db_to_dial(db, rl=47e3):
    # inverse of the real mixer pot law (50k linear, wiper loaded by 47k; DIRECT by 23.5k)
    if db is None: return 0.0
    if db >= 0: return 1.0
    return inv_loaded(10 ** (db / 20), rl)
def direct_dial(db): return db_to_dial(db, 23.5e3)

# ---------------- test material ----------------
def material():
    rng = np.random.default_rng(11); sr = SR
    env = lambda n, tau: np.exp(-np.arange(n) / (tau * sr))
    seg = []
    # drums
    beat = 60 / 100; n = int(sr * 8 * beat); x = np.zeros(n); m = int(0.5 * sr); tt = np.arange(m) / sr
    kick = np.sin(2 * np.pi * (48 * tt + 3 * (1 - np.exp(-tt * 30)))) * env(m, 0.2)
    sn = 0.6 * rng.standard_normal(m) * env(m, 0.09) + 0.4 * np.sin(2 * np.pi * 190 * tt) * env(m, 0.05)
    hat = np.diff(np.r_[0, rng.standard_normal(m)]) * env(m, 0.02) * 0.25
    def add(s, t):
        i = int(t * sr); x[i:i + len(s)] += s[:max(0, n - i)]
    for k in range(8):
        add(kick, k * beat * 1.0 if k % 2 == 0 else (k - 0.5) * beat)
        if k % 2: add(sn, k * beat)
        add(hat, k * beat); add(hat * 0.6, (k + 0.5) * beat)
    seg.append(x / np.max(np.abs(x)))
    # plucks
    n = int(sr * 3.2); x = np.zeros(n)
    for i, nn in enumerate([57, 64, 69, 72, 76, 72, 69, 64, 60, 67]):
        f = 440 * 2 ** ((nn - 69) / 12); N = int(sr / f); buf = rng.uniform(-1, 1, N); out = np.zeros(int(sr * 0.9))
        for j in range(len(out)):
            out[j] = buf[j % N]; buf[j % N] = 0.996 * 0.5 * (buf[j % N] + buf[(j + 1) % N])
        i0 = int(i * 0.3 * sr); x[i0:i0 + len(out)] += out[:n - i0]
    seg.append(x / np.max(np.abs(x)))
    # sung vowel: saw with vibrato through formants, two phrases
    from scipy import signal
    n = int(sr * 3.0); t = np.arange(n) / sr
    f0 = 220 * (1 + 0.012 * np.sin(2 * np.pi * 5.5 * t)) * np.where(t < 1.5, 1.0, 1.26)
    ph = np.cumsum(f0 / sr); saw = 2 * (ph % 1) - 1
    v = np.zeros(n)
    for fc, bw, g in [(700, 110, 1.0), (1220, 120, 0.5), (2600, 160, 0.25)]:
        b, a = signal.iirpeak(fc, fc / bw, sr); v += g * signal.lfilter(b, a, saw)
    gate = ((t > 0.05) & (t < 1.35)) | ((t > 1.55) & (t < 2.9))
    v *= signal.lfilter([1 - 0.995], [1, -0.995], gate.astype(float))
    seg.append(v / np.max(np.abs(v)))
    gap = np.zeros(int(sr * 0.6))
    src = np.concatenate([seg[0], gap, seg[1], gap, seg[2]]) * 0.5     # peaks at -6 dBFS
    return np.concatenate([src, np.zeros(int(sr * 6.0))]), len(src)

MAT, MATLEN = material()
METER = pyln.Meter(SR)
L_DRY = METER.integrated_loudness(np.c_[MAT, MAT][:MATLEN + SR * 2])

def args_for(p, out_db=0.0):
    kw = {'in': p['inp'], 'lf': p['lf'], 'hf': p['hf'], 'direct': direct_dial(p['direct']),
          't1': db_to_dial(p['taps'][0]), 't2': db_to_dial(p['taps'][1]), 't3': db_to_dial(p['taps'][2]),
          't4': db_to_dial(p['taps'][3]), 'fb': p['fb'], 'mixed': int(p['mixed']),
          'reverb': int(p['echo'] is None), 'long': int(p['long']), 'prog': p['prog'],
          'echo': p['echo'] if p['echo'] is not None else 120, 'modoff': int(p['modoff']), 'out': out_db,
          'clock': int(p.get('clock', 0)), 'x10': int(p.get('x10', 0)),
          'prog2': p.get('prog2') if p.get('prog2') is not None else -1,
          'meter': 1}
    return kw

def render(p, out_db=0.0):
    d = tempfile.mkdtemp(); fi, fo = os.path.join(d, 'i.f32'), os.path.join(d, 'o.f32')
    MAT.astype(np.float32).tofile(fi)
    kw = args_for(p, out_db)
    r = subprocess.run([RENDER, fi, fo, str(SR), '1'] + [f'{k}={v}' for k, v in kw.items()], capture_output=True, text=True)
    y = np.fromfile(fo, np.float32).reshape(-1, 2)
    import shutil; shutil.rmtree(d, ignore_errors=True)        # don't leave renders behind
    meter = [float(l.split()[1]) for l in r.stdout.strip().split('\n') if l]
    return y, np.array(meter)

GRIT = {'Full Throttle', 'Alien Transmission', 'Spaceship Engine', 'Garage Grunge'}

def check(p):
    # gain-stage like an engineer at the real unit: lower INPUT LEVEL until the
    # converter isn't clipping (unless the preset is meant to be driven)
    while True:
        y, meter = render(p)
        clip = float(np.mean(meter >= -0.15))
        if clip <= 0.005 or p['inp'] >= 6.3 or p['name'] in GRIT or p['inp'] <= 2.6: break
        p = dict(p); p['inp'] = round(p['inp'] - 0.3, 2)
    res = {'name': p['name'], 'inp': p['inp']}
    res['finite'] = bool(np.isfinite(y).all())
    L = METER.integrated_loudness(y[:MATLEN + SR * 2].astype(np.float64))
    trim = float(np.clip(np.round((L_DRY - L) * 2) / 2, -18, 12))
    peak = 20 * np.log10(np.abs(y).max() + 1e-12) + trim
    if peak > -1.0: trim -= math.ceil((peak + 1.0) * 2) / 2; peak = 20 * np.log10(np.abs(y).max() + 1e-12) + trim
    res['trim'] = trim; res['peak'] = round(float(peak), 1); res['loud'] = round(float(L), 1)
    res['adc_clip_pct'] = round(100 * float(np.mean(meter >= -0.15)), 1)
    res['adc_peak'] = round(float(meter.max()), 1)
    # how much the preset changes the sound: residual vs the dry (direct) path
    g_dir = 0 if p['direct'] is None else 10 ** (p['direct'] / 20) * loaded(p['inp'] / 10, 37e3) / loaded(0.5, 37e3)
    resid = y[:MATLEN, 0] - g_dir * MAT[:MATLEN]
    res['effect_db'] = round(float(10 * np.log10(np.mean(resid ** 2) / np.mean(MAT[:MATLEN] ** 2) + 1e-20)), 1)
    # tail: level in the last 1.5 s of the 6 s after the material ends
    tail = y[-int(SR * 1.5):]; res['tail_db'] = round(20 * np.log10(np.sqrt(np.mean(tail ** 2)) + 1e-12) + trim, 1)
    return res

if __name__ == '__main__':
    design = json.load(open(os.path.join(HERE, 'presets_design.json')))
    with Pool(2) as pool: results = pool.map(check, design)
    bad = []
    for p, r in zip(design, results):
        p['outputDb'] = r['trim']; p['inp'] = r['inp']; p['check'] = r
        flags = []
        if not r['finite']: flags.append('NaN')
        if r['peak'] > -0.9: flags.append('peak')
        if r['effect_db'] < -30: flags.append('too subtle')
        if r['tail_db'] > -45 and not (p['fb'] >= 9.5 or p['category'] in ('Sci-Fi & FX', 'Dub & Lo-Fi')): flags.append('long tail')
        lofi = p['inp'] >= 6.3
        if r['adc_clip_pct'] > 3 and not lofi: flags.append('ADC clipping')
        r['flags'] = flags
        if flags: bad.append((p['category'], p['name'], flags, r))
    json.dump(design, open(os.path.join(HERE, 'presets_validated.json'), 'w'), indent=1, default=lambda o: o.item() if hasattr(o, 'item') else str(o))
    trims = [p['outputDb'] for p in design]
    print(f'dry loudness {L_DRY:.1f} LUFS | trims {min(trims)} .. {max(trims)} dB')
    print('flagged:', len(bad))
    import collections
    eff = collections.defaultdict(list); inp_changed = [(p['name'], p['inp']) for p in design if p['inp'] not in (5.0, 5.5, 6.0, 6.5, 7.0, 7.5, 8.0, 8.5)]
    for p in design: eff[p['category']].append(p['check']['effect_db'])
    for c, v in eff.items(): print(f'  effect level {c:24} median {np.median(v):+.1f} dB  range {min(v):+.1f}..{max(v):+.1f}')
    print('input levels lowered on', len(inp_changed), 'presets:', inp_changed)
    for b in bad: print('  ', b[0], '|', b[1], b[2], {k: b[3][k] for k in ('trim', 'peak', 'adc_clip_pct', 'effect_db', 'tail_db')})
