#!/usr/bin/env python3
"""PULSAR 3.6 · the FINE library: a clean, high-definition kit for French touch, filter house, disco and every style that
wants air instead of grit. Everything is synthesized here from code (numpy + scipy, fixed seeds), made at 4 x 48 kHz and
filtered down, never clipped: every sound keeps its natural transient (nothing goes through a saturator), and is peak-
normalized to -1 dBFS. The breaks are played here on this same kit by a humanized drummer (ghost notes, open hats, micro
timing, a small room), so they have the top end the old ones lacked.
Writes sounds/fine/*.wav and sounds/fine breaks/*.wav (48 kHz mono 16-bit, TPDF dither) and APPENDS them to
sounds/manifest.json (older sounds keep their numbers). Run again: it replaces its own entries.
    python3 tools/build_fine_sounds.py"""
import json, wave, pathlib
import numpy as np
from scipy.signal import butter, sosfilt, resample_poly, fftconvolve

ROOT = pathlib.Path(__file__).resolve().parents[1]
SND = ROOT / 'sounds'
OUT = 48000; OS = 4; SR = OUT * OS
SRC = 'PULSAR FINE synthesis (tools/build_fine_sounds.py)'
made = []

def T(sec): return np.arange(int(sec * SR)) / SR
def noise(sec, seed): return np.random.default_rng(seed).standard_normal(len(T(sec))) * 0.33
def filt(x, kind, f, order=2):
    nyq = SR / 2
    if kind == 'bp': sos = butter(order, [f[0] / nyq, min(f[1] / nyq, 0.99)], 'bandpass', output='sos')
    else: sos = butter(order, min(f / nyq, 0.99), kind, output='sos')
    return sosfilt(sos, x)
def dec(sec, d, a=0.0003, hold=0.0):
    x = T(sec); e = np.exp(-np.maximum(0, x - a - hold) / d); e[x < a] = x[x < a] / a; return e
def phase(f):                       # f: array of frequency over time -> phase in cycles
    return np.cumsum(f) / SR
def pitch_fall(sec, f0, f1, k): x = T(sec); return f1 + (f0 - f1) * np.exp(-x / k)
def sine(f): return np.sin(2 * np.pi * phase(f))
def sq(f): p = phase(f) % 1; return np.where(p < 0.5, 1.0, -1.0)   # oversampled 4 x and filtered down: fine for metal voices
def pad(x, sec): n = int(sec * SR); return np.pad(x, (0, max(0, n - len(x))))[:n]

def room(x, sec=0.35, mix=0.12, seed=99, tone=7000):
    ir = noise(sec, seed) * np.exp(-T(sec) / (sec / 6)); ir = filt(ir, 'low', tone); ir[:int(0.004 * SR)] = 0
    ir /= np.sqrt(np.sum(ir ** 2)) + 1e-12
    w = fftconvolve(x, ir)[:len(x)]; return x + w * mix * (np.max(np.abs(x)) / (np.max(np.abs(w)) + 1e-12))

def finish(x, fade_ms=4):
    y = resample_poly(x, 1, OS, window=('kaiser', 12.0))
    y = y - np.mean(y[-64:]) * 0           # (generators are DC-free; a high-pass below removes any rest)
    sos = butter(1, 18 / (OUT / 2), 'high', output='sos'); y = sosfilt(sos, y)
    n = int(fade_ms / 1000 * OUT); y[-n:] *= np.linspace(1, 0, n) ** 2
    pk = np.max(np.abs(y)) or 1; return y / pk * 0.891   # -1 dBFS, nothing clipped, nothing squashed

def save(group, name, x, cat, how, extra=None, final=True):
    y = finish(x) if final else x
    d = SND / group; d.mkdir(parents=True, exist_ok=True)
    rng = np.random.default_rng(len(name)); dith = (rng.random(len(y)) - rng.random(len(y)))   # TPDF, 1 LSB
    pcm = np.clip(np.round(y * 32767 + dith), -32768, 32767).astype('<i2')
    with wave.open(str(d / f'{name}.wav'), 'wb') as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(OUT); w.writeframes(pcm.tobytes())
    e = {'id': f'{group}/{name}', 'group': group, 'name': name, 'cat': cat, 'len': round(len(y) / OUT, 3), 'src': SRC, 'lic': 'CC0'}
    if extra: e.update(extra)
    made.append((e, {'file': f'sounds/{group}/{name}.wav', 'made_by': how, 'rate': OUT, 'bits': 16, 'channels': 1, 'licence': 'CC0', 'third_party_audio': False}))
    return y

# ================================================================ kicks: a sine with a pitch fall, a short click, no saturator
def kick(sec, f0, f1, k, d, click, seed, hold=0.0, second=0.0, ctone=9000):
    body = sine(pitch_fall(sec, f0, f1, k)) * dec(sec, d, 0.0004, hold)
    if second: body += second * sine(pitch_fall(sec, f0 * 2, f1 * 2, k * 0.6)) * dec(sec, d * 0.25)   # a touch of 2nd harmonic: audible on small speakers
    c = filt(filt(noise(0.02, seed), 'high', 1500), 'low', ctone) * dec(0.02, 0.0025, 0.0001)
    body[:len(c)] += c * click
    return body
K = {}
K['kick house'] = (kick(0.5, 210, 52, 0.028, 0.16, 0.5, 1, 0.03, 0.18), 'sine 210->52 Hz, 30 ms hold, 160 ms decay, soft click; the filter house kick')
K['kick disco'] = (room(kick(0.55, 160, 58, 0.035, 0.18, 0.35, 2, 0.02, 0.25, 6500), 0.3, 0.1, 3), 'sine 160->58 Hz, round, a warm click and a small room: a played disco kick')
K['kick tight'] = (kick(0.3, 320, 62, 0.014, 0.07, 0.8, 4, 0.0, 0.2), 'sine 320->62 Hz, 70 ms: short and punchy (electro, breaks)')
K['kick deep'] = (kick(0.9, 180, 44, 0.04, 0.32, 0.4, 5, 0.06, 0.12), 'sine 180->44 Hz, long sub tail (deep house, halftime)')
K['kick soft'] = (kick(0.45, 140, 55, 0.03, 0.14, 0.15, 6, 0.02, 0.3, 5000), 'sine 140->55 Hz, almost no click: a felt-beater kick')
for n, (x, how) in K.items(): save('fine', n, x, 'kick', how)

# ================================================================ claps and snares
def clap(sec, seed, gaps=(0, 0.009, 0.019, 0.031), f=(900, 3200), tail=0.09, rmix=0.22):
    n = filt(noise(sec, seed), 'bp', f, 2); x = T(sec); e = np.zeros_like(x)
    rng = np.random.default_rng(seed)
    for k, g in enumerate(gaps): e += (x >= g) * np.exp(-np.maximum(0, x - g) / 0.0042) * (0.75 + 0.25 * rng.random())
    g = gaps[-1]; e += (x >= g) * np.exp(-np.maximum(0, x - g) / tail) * 0.55
    return room(n * e, 0.5, rmix, seed + 1, 6000)
save('fine', 'clap house', clap(0.55, 11), 'clap', 'four noise bursts 9-12 ms apart, band 0.9-3.2 kHz, 90 ms tail, small room')
save('fine', 'clap disco', clap(0.8, 12, (0, 0.011, 0.023, 0.032, 0.044), (700, 2600), 0.15, 0.35), 'clap', 'five bursts (a few hands), darker band, longer tail and room')
save('fine', 'clap tight', clap(0.3, 13, (0, 0.007, 0.015), (1200, 5000), 0.045, 0.08), 'clap', 'three quick bursts, bright, dry')
def snare(sec, f, seed, nd=0.11, tone=0.55, nb=(1800, 9000), rmix=0.12, ring=0.05):
    x = T(sec)
    body = (np.sin(2 * np.pi * phase(pitch_fall(sec, f * 1.6, f, 0.012))) + 0.45 * np.sin(2 * np.pi * phase(pitch_fall(sec, f * 2.6, f * 1.62, 0.01)))) * dec(sec, ring)
    sn = filt(noise(sec, seed), 'bp', nb, 2) * dec(sec, nd, 0.0006)
    return room(body * tone + sn, 0.4, rmix, seed + 2)
save('fine', 'snare disco', snare(0.45, 190, 21), 'snare', 'two pitched modes at 190/308 Hz + wires (noise 1.8-9 kHz, 110 ms), small room')
save('fine', 'snare tight', snare(0.28, 240, 22, 0.06, 0.45, (2500, 12000), 0.06, 0.03), 'snare', 'higher, shorter, brighter wires')
save('fine', 'snare fat', snare(0.6, 165, 23, 0.17, 0.7, (1200, 7000), 0.22, 0.08), 'snare', 'low, long, more room: a big studio snare')
save('fine', 'snare ghost', snare(0.2, 220, 24, 0.045, 0.3, (2500, 10000), 0.05, 0.02) * 0.5, 'snare', 'a brushed ghost note')
def rim():
    s = 0.12; x = T(s)
    y = (np.sin(2 * np.pi * 1650 * x) * 0.6 + np.sin(2 * np.pi * 520 * x)) * dec(s, 0.012) + filt(noise(s, 31), 'high', 3000) * dec(s, 0.003) * 0.8
    return room(y, 0.25, 0.12, 32)
save('fine', 'rim', rim(), 'perc', 'wood (520 Hz) + metal (1.65 kHz) modes, 12 ms, a click')
def snap():
    s = 0.25; n = filt(noise(s, 41), 'bp', (1500, 4500), 2) * dec(s, 0.018, 0.0004)
    return room(n + 0.4 * np.sin(2 * np.pi * 2200 * T(s)) * dec(s, 0.006), 0.35, 0.25, 42)
save('fine', 'snap', snap(), 'clap', 'finger snap: one burst 1.5-4.5 kHz and a tick')

# ================================================================ metal: six square oscillators (inharmonic), band-passed
MET = [205.3, 304.4, 369.6, 522.7, 540.0, 800.0]
def metal(sec, seed, d, band=(7000, 16000), mul=1.0, nmix=0.35, a=0.0004):
    m = sum(sq(np.full(len(T(sec)), f * mul)) for f in MET) / 6
    m = filt(m, 'bp', band, 3) + filt(noise(sec, seed), 'bp', (band[0] * 1.1, min(band[1] * 1.3, 22000)), 2) * nmix
    return m * dec(sec, d, a)
save('fine', 'hat closed', metal(0.12, 51, 0.022), 'hat', '808-style metal (six squares) 7-16 kHz + air, 22 ms')
save('fine', 'hat closed soft', metal(0.1, 52, 0.016, (6000, 13000), 1.0, 0.5), 'hat', 'softer, darker, shorter')
save('fine', 'hat pedal', metal(0.09, 53, 0.012, (5500, 12000), 0.97, 0.25, 0.002), 'hat', 'foot hat: slower attack, 12 ms')
save('fine', 'hat open', metal(0.7, 54, 0.16), 'hat', 'open hat, 160 ms decay (choke it with the closed one)')
save('fine', 'hat open long', metal(1.2, 55, 0.32, (6500, 15000)), 'hat', 'disco open hat, long and sizzling')
def ride(sec, seed, bell=False):
    x = T(sec); fr = [2440, 3330, 4180, 5150, 6320, 7480, 9100] if not bell else [740, 1110, 1680, 2420]
    rng = np.random.default_rng(seed); y = sum(np.sin(2 * np.pi * f * (1 + 0.002 * rng.standard_normal()) * x + rng.random() * 6) * np.exp(-x / (0.5 + rng.random() * 0.6)) for f in fr)
    y = y / len(fr) * (1.4 if bell else 0.8) + filt(noise(sec, seed + 1), 'bp', (5000, 14000), 2) * dec(sec, 0.35) * 0.9
    return y * dec(sec, 0.9, 0.0005)
save('fine', 'ride', ride(1.6, 61), 'cymbal', 'seven partials 2.4-9 kHz, slightly detuned, + wash; 0.9 s')
save('fine', 'ride bell', ride(1.4, 62, True), 'cymbal', 'four bell partials 740 Hz-2.4 kHz')
def crash():
    s = 2.4; y = filt(noise(s, 71), 'bp', (3000, 15000), 2) * dec(s, 0.7, 0.002) + metal(s, 72, 0.6, (4000, 12000), 1.31, 0.6) * 0.5
    return room(y, 0.8, 0.2, 73, 9000)
save('fine', 'crash', crash(), 'cymbal', 'filtered noise + shifted metal voice, 0.7 s, room')
def shaker(seed, d=0.04, a=0.012, band=(5000, 14000)):
    s = 0.18; return filt(noise(s, seed), 'bp', band, 2) * dec(s, d, a)
save('fine', 'shaker', shaker(81), 'hat', 'noise 5-14 kHz with a 12 ms swell: a shaker on the beat')
save('fine', 'shaker back', shaker(82, 0.03, 0.025, (6000, 15000)), 'hat', 'slower swell, brighter: the shaker\'s return stroke')
def tamb():
    s = 0.5; x = T(s); rng = np.random.default_rng(91); y = np.zeros_like(x)
    for k in range(14):                                   # jingles: short ringing metal pairs, scattered in time
        t0 = rng.random() * 0.012; f = 5200 + rng.random() * 5200; i = int(t0 * SR)
        y[i:] += np.sin(2 * np.pi * f * x[: len(x) - i]) * np.exp(-x[: len(x) - i] / (0.05 + rng.random() * 0.06)) * (0.5 + rng.random())
    y = y / 14 + filt(noise(s, 92), 'bp', (6000, 16000), 2) * dec(s, 0.05) * 0.6
    return y * dec(s, 0.12, 0.002)
save('fine', 'tambourine', tamb(), 'hat', 'fourteen jingles 5-10 kHz scattered over 12 ms + noise')

# ================================================================ skins: congas, bongos, toms (membrane modes, a slap)
def skin(sec, f, d, seed, slap=0.4, modes=(1.0, 1.59, 2.14), fall=0.04, rmix=0.12):
    x = T(sec); y = 0
    for k, m in enumerate(modes): y = y + np.sin(2 * np.pi * phase(pitch_fall(sec, f * m * 1.08, f * m, 0.02))) * np.exp(-x / (d / (1 + k * 0.9))) / (1 + k)
    y = y + filt(noise(sec, seed), 'bp', (1500, 6000), 2) * dec(sec, 0.006) * slap
    return room(y, 0.35, rmix, seed + 1)
save('fine', 'conga high', skin(0.5, 330, 0.12, 101), 'perc', 'membrane modes 330/525/706 Hz, a slap')
save('fine', 'conga low', skin(0.6, 220, 0.16, 102), 'perc', 'membrane modes 220/350/471 Hz, a slap')
save('fine', 'conga slap', skin(0.3, 360, 0.05, 103, 1.2), 'perc', 'open slap: short tone, strong slap')
save('fine', 'bongo high', skin(0.3, 520, 0.07, 104, 0.5), 'perc', 'bongo, 520 Hz, short')
save('fine', 'bongo low', skin(0.35, 400, 0.09, 105, 0.5), 'perc', 'bongo, 400 Hz')
def tom(sec, f0, f1, d, seed):
    y = sine(pitch_fall(sec, f0, f1, 0.09)) * dec(sec, d) + filt(noise(sec, seed), 'bp', (800, 5000), 2) * dec(sec, 0.01) * 0.3
    return room(y, 0.5, 0.18, seed + 1)
save('fine', 'tom disco', tom(0.8, 420, 120, 0.3, 111), 'perc', 'synth tom: sine 420->120 Hz in 90 ms (the disco pew)')
save('fine', 'tom low', tom(0.6, 150, 95, 0.22, 112), 'perc', 'floor tom, 150->95 Hz')
save('fine', 'tom mid', tom(0.5, 210, 140, 0.18, 113), 'perc', 'tom, 210->140 Hz')
save('fine', 'tom high', tom(0.45, 300, 200, 0.15, 114), 'perc', 'tom, 300->200 Hz')
def cowbell():
    s = 0.4; y = (sq(np.full(len(T(s)), 540.)) + sq(np.full(len(T(s)), 800.))) * 0.5
    return filt(y, 'bp', (600, 3500), 2) * (dec(s, 0.02) * 0.6 + dec(s, 0.15) * 0.4)
save('fine', 'cowbell', cowbell(), 'perc', 'two squares 540/800 Hz, band-passed, two-stage decay')
def clave(): s = 0.15; return np.sin(2 * np.pi * 2500 * T(s)) * dec(s, 0.02) + filt(noise(s, 121), 'high', 4000) * dec(s, 0.001) * 0.3
save('fine', 'clave', clave(), 'perc', '2.5 kHz wood, 20 ms')

# ================================================================ effects
def sweep_up(sec=2.0, seed=131):
    n = noise(sec, seed); x = T(sec); f = 300 * (40 ** (x / sec)); out = np.zeros_like(n)
    for i in range(0, len(n), 2048):                          # a band that climbs: block-wise band-pass
        fc = f[i]; out[i:i + 2048] = filt(n[max(0, i - 4096): i + 2048], 'bp', (fc * 0.7, fc * 1.4), 2)[-len(n[i:i + 2048]):]
    return out * (x / sec) ** 1.5
save('fine', 'sweep up', sweep_up(), 'fx', 'noise through a band that climbs 300 Hz -> 12 kHz over 2 s, rising')
save('fine', 'sweep down', sweep_up(1.6, 132)[::-1] * 1.0, 'fx', 'the sweep reversed: a downlifter')
save('fine', 'impact', room(kick(1.5, 120, 38, 0.06, 0.5, 0.3, 133, 0.05) + filt(noise(1.5, 134), 'low', 3000) * dec(1.5, 0.25) * 0.5, 1.2, 0.3, 135, 5000), 'fx', 'sub drop + dark noise + room: the downbeat after a build')

# ================================================================ the breaks: played on this kit by a humanized drummer
def mono(name):
    for e, _ in made:
        if e['id'] == 'fine/' + name: break
    w = wave.open(str(SND / 'fine' / (name + '.wav'))); return np.frombuffer(w.readframes(w.getnframes()), dtype='<i2') / 32768
def play_break(bpm, bars, hits, seed, swing=0.0, room_mix=0.16):
    rng = np.random.default_rng(seed); spb = 60 / bpm / 4; n = int(round(bars * 16 * spb * OUT)); y = np.zeros(n + OUT)
    for (bar_step, snd, vel, *jit) in hits:
        for b in range(bars):
            st = b * 16 + bar_step; t = st * spb + (swing * spb if st % 2 else 0) + rng.normal(0, 0.0035 if not jit else jit[0])
            if st == 0: t = 0
            s = mono(snd) * vel * (0.92 + 0.16 * rng.random()); i = max(0, int(t * OUT)); y[i:i + len(s)] += s[: len(y) - i]
    y = y[:n]
    ir = np.random.default_rng(seed + 1).standard_normal(int(0.3 * OUT)) * np.exp(-np.arange(int(0.3 * OUT)) / (0.05 * OUT))
    w = fftconvolve(y, ir)[:n]; y = y + w / (np.max(np.abs(w)) + 1e-9) * np.max(np.abs(y)) * room_mix
    y[-64:] *= np.linspace(1, 0, 64)
    return y / np.max(np.abs(y)) * 0.891
def pat(spec, snd, v=1.0):  # 'X' full, 'x' 0.7, 'o' 0.4 (ghost), '.' rest
    m = {'X': 1.0, 'x': 0.7, 'o': 0.38}; return [(i, snd, m[c] * v) for i, c in enumerate(spec) if c in m]
B = {
  'brk french 124': (124, 2, pat('X.....x...X..o..', 'kick tight') + pat('....X..o....X...', 'snare disco') + pat('..o.....o..o...o', 'snare ghost')
                     + pat('xox.xoxoxox.xoxo', 'hat closed soft', .55) + pat('...X.......X....', 'hat open', .5), 0.04),
  'brk disco 118':  (118, 2, pat('X...X...X...X...', 'kick disco') + pat('....X.......X...', 'snare fat', .9) + pat('..X...X...X...X.', 'hat open', .45)
                     + pat('xoxoxoxoxoxoxoxo', 'hat closed', .5) + pat('.o...o.o.o...o.o', 'snare ghost', .9), 0.05),
  'brk funky 104':  (104, 2, pat('X.x.......X..x..', 'kick tight') + pat('....X..o.o..X..o', 'snare tight') + pat('.o.o...o..o.....', 'snare ghost')
                     + pat('xxxxxxxxxxxxxxxx', 'hat closed soft', .5) + pat('.......X........', 'hat open', .5), 0.08),
  'brk shuffle 96': (96, 2, pat('X.....X.X.....x.', 'kick soft') + pat('....X.......X...', 'snare disco') + pat('..o..o.o..o..o..', 'snare ghost')
                     + pat('x.xox.xox.xox.xo', 'hat closed soft', .55) + pat('..............X.', 'hat open', .4), 0.14),
  'brk electro 128':(128, 2, pat('X......X..X.....', 'kick tight') + pat('....X.......X...', 'clap tight') + pat('x.x.x.x.x.x.x.x.', 'hat closed', .5)
                     + pat('.......X......x.', 'rim', .6) + pat('...o..o....o..o.', 'conga high', .45), 0.0),
  'brk conga 122':  (122, 2, pat('X...X...X...X...', 'kick house') + pat('..x..x.o..x..x.o', 'conga high', .6) + pat('x..x..x.x..x....', 'conga low', .6)
                     + pat('.o.o.o.o.o.o.o.o', 'shaker', .55) + pat('....X.......X...', 'clap house', .7), 0.06),
}
for name, (bpm, bars, hits, sw) in B.items():
    y = play_break(bpm, bars, hits, sum(map(ord, name)), sw)
    save('fine breaks', name, y, 'break', f'played here on the FINE kit at {bpm} BPM, {bars} bars, humanized (3.5 ms timing, velocity), small room',
         {'bpm': bpm, 'bars': bars, 'slices': bars * 16}, final=False)

# ================================================================ the manifest: replace our own entries, append (old numbers stay)
man = json.loads((SND / 'manifest.json').read_text())
ours = {e['id'] for e, _ in made}
keep = [m for m in man if m['id'] not in ours]
idx = {m['id']: i for i, m in enumerate(man)}
# entries already present keep their slot; new ones are appended
for e, _ in made:
    if e['id'] in idx: man[idx[e['id']]] = e
    else: man.append(e)
(SND / 'manifest.json').write_text(json.dumps(man, indent=1))
(SND / 'fine' / 'MANIFEST-FINE.json').write_text(json.dumps([a for _, a in made], indent=1))
print(len(made), 'FINE sounds; manifest', len(man))
