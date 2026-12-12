"""Builds the dry test material (48 kHz, peak -3 dBFS): excerpts of CC-licensed recordings from
github.com/librosa/data (speech, singing, snare, piano, string orchestra; licences in their .txt files) and
synthetic instruments (kick, toms, cymbals, percussion, guitars, bass, keys, strings, choir).

  python3 -I tools/presets/material_testowy.py SAMPLES_DIR OUT_DIR
"""
import numpy as np, soundfile as sf
from scipy import signal
FS = 48000
rng = np.random.default_rng(7)
import sys
D = sys.argv[1] + "/"
def load(f, start, dur):
    x, fs = sf.read(D + f, always_2d=True); x = x.mean(axis=1)
    x = x[int(start * fs): int((start + dur) * fs)]
    y = signal.resample_poly(x, 320, 147)  # 22050 -> 48000
    return y
def norm(x, peak_db=-3.0):
    x = np.asarray(x, float); return x / np.max(np.abs(x)) * 10 ** (peak_db / 20)
def fade(x, ms=20):
    n = int(ms * FS / 1000); w = np.ones(len(x)); w[:n] = np.linspace(0, 1, n); w[-n:] = np.linspace(1, 0, n); return x * (w if x.ndim == 1 else w[:, None])
def pad(x, tail=3.0): return np.concatenate([x, np.zeros(int(tail * FS))])
def t(d): return np.arange(int(d * FS)) / FS
out = {}
# --- real recordings (22.05 kHz originals: band-limited to 11 kHz)
out["wokal_meski_mowa"] = load("5703-47212-0000.ogg", 0.3, 8.0)
out["wokal_meski_mowa2"] = load("3436-172162-0000.ogg", 0.3, 8.0)
out["wokal_zenski_mowa"] = load("198-209-0000.ogg", 0.3, 8.0)
out["wokal_zenski_spiew_z_gitara"] = load("Karissa_Hobbs_-_Lets_Go_Fishin.ogg", 26.0, 10.0)
out["werbel"] = load("snare-accelerate.ogg", 0.0, 8.0)
out["perkusja_i_bas"] = load("admiralbob77_-_Choice_-_Drum-bass.ogg", 0.0, 8.0)
out["fortepian_ragtime"] = load("442789__lena-orsa__happy-music-pistachio-ice-cream-ragtime.ogg", 2.0, 9.0)
out["fortepian_walc"] = load("147793__setuniman__sweet-waltz-0i-22mi.ogg", 0.5, 9.0)
out["orkiestra_smyczkowa"] = load("Hungarian_Dance_number_5_-_Allegro_in_F_sharp_minor_(string_orchestra).ogg", 0.0, 10.0)
out["orkiestra_czelesta"] = load("Kevin_MacLeod_-_P_I_Tchaikovsky_Dance_of_the_Sugar_Plum_Fairy.ogg", 8.0, 10.0)
# --- synthetic material (full band, 48 kHz)
def env(n, a, d):
    e = np.exp(-np.arange(n) / (d * FS)); k = max(1, int(a * FS)); e[:k] *= np.linspace(0, 1, k); return e
def kick():
    d = 0.5; tt = t(d); f = 50 + 110 * np.exp(-tt / 0.03); ph = 2 * np.pi * np.cumsum(f) / FS
    x = np.sin(ph) * np.exp(-tt / 0.18); x[:200] += rng.normal(0, 0.4, 200) * np.linspace(1, 0, 200); return x
def tom(f0):
    d = 0.9; tt = t(d); f = f0 * (1 + 0.15 * np.exp(-tt / 0.05)); ph = 2 * np.pi * np.cumsum(f) / FS
    x = (np.sin(ph) + 0.3 * np.sin(1.6 * ph)) * np.exp(-tt / 0.3); x[:300] += rng.normal(0, 0.3, 300); return x
def hat(dec, lo=6000):
    n = int(dec * 6 * FS); x = rng.normal(0, 1, n); sos = signal.butter(4, lo, "high", fs=FS, output="sos")
    return signal.sosfilt(sos, x) * np.exp(-np.arange(n) / (dec * FS))
def place(seq, total):
    y = np.zeros(int(total * FS))
    for when, s, g in seq:
        i = int(when * FS); m = min(len(s), len(y) - i); y[i:i + m] += g * s[:m]
    return y
beat = 0.5
out["stopa"] = place([(i * beat, kick(), 1.0) for i in range(14)], 8)
out["tomy"] = place([(0.25 * i, tom(f), 1.0) for i, f in enumerate([220, 200, 180, 160, 140, 120, 100, 90])] +
                    [(3 + 0.5 * i, tom(f), 1.0) for i, f in enumerate([180, 140, 100, 180, 140, 100])], 8)
out["talerze"] = place([(i * 0.25, hat(0.04), 0.6) for i in range(28)] + [(0.0, hat(1.2, 3000), 1.0), (4.0, hat(1.2, 3000), 1.0)], 8)
def shaker():
    n = int(0.12 * FS); x = rng.normal(0, 1, n) * np.hanning(n); return signal.sosfilt(signal.butter(2, [3000, 10000], "band", fs=FS, output="sos"), x)
def wood(f):
    tt = t(0.15); return np.sin(2 * np.pi * f * tt) * np.exp(-tt / 0.03)
def clap():
    x = np.zeros(int(0.2 * FS))
    for k in range(3): x[int(k * 0.01 * FS):][:2000] += rng.normal(0, 1, 2000) * np.exp(-np.arange(2000) / 300)
    x[int(0.03 * FS):] += rng.normal(0, 1, len(x) - int(0.03 * FS)) * np.exp(-np.arange(len(x) - int(0.03 * FS)) / (0.05 * FS))
    return signal.sosfilt(signal.butter(2, [900, 6000], "band", fs=FS, output="sos"), x)
out["perkusjonalia"] = place([(i * 0.25, shaker(), 0.5) for i in range(30)] + [(i * 0.5 + 0.25, wood(800 if i % 2 else 1200), 0.8) for i in range(15)] +
                             [(1.0 + i, clap(), 0.9) for i in range(0, 7, 2)], 8)
def ks_fast(f, d, decay=0.996):
    n = int(d * FS); N = int(round(FS / f)); y = np.zeros(n); y[:N] = rng.uniform(-1, 1, N)
    # vectorised in blocks of N samples
    for i in range(N, n, N):
        prev = y[i - N:i]; nxt = np.roll(prev, -1); blk = decay * 0.5 * (prev + nxt); m = min(N, n - i); y[i:i + m] = blk[:m]
    return y
notes = {"E2": 82.41, "A2": 110.0, "D3": 146.83, "G3": 196.0, "B3": 246.94, "E4": 329.63, "C3": 130.81, "F3": 174.61, "A3": 220.0, "C4": 261.63, "E3": 164.81, "G2": 98.0}
def chord(fs_, d, strum=0.012, decay=0.997):
    return sum(np.concatenate([np.zeros(int(k * strum * FS)), ks_fast(f, d, decay)])[:int(d * FS)] for k, f in enumerate(fs_))
Em = [82.41, 123.47, 164.81, 196.0, 246.94, 329.63]; C = [130.81, 164.81, 196.0, 261.63, 329.63]; G = [98.0, 123.47, 146.83, 196.0, 246.94, 392.0]; D_ = [146.83, 220.0, 293.66, 369.99]
seq = []
for i, ch in enumerate([Em, C, G, D_, Em, C, G, D_]):
    seq.append((i * 1.0, chord(ch, 1.0), 0.3))
out["gitara_akustyczna"] = place(seq, 8.5)
eg = place([(i * 0.5, chord(ch, 0.5, 0.004, 0.999), 0.3) for i, ch in enumerate([Em, Em, C, C, G, G, D_, D_] * 2)], 8.5)
eg = np.tanh(3 * eg / np.max(np.abs(eg))); eg = signal.sosfilt(signal.butter(2, [90, 5000], "band", fs=FS, output="sos"), eg)
out["gitara_elektryczna"] = eg
solo_notes = [329.63, 392.0, 440.0, 493.88, 587.33, 493.88, 440.0, 392.0]
solo = place([(i * 0.9, ks_fast(f, 0.9, 0.9995) + 0.5 * ks_fast(2 * f, 0.9, 0.999), 0.5) for i, f in enumerate(solo_notes)], 8.5)
solo = np.tanh(4 * solo / np.max(np.abs(solo))); out["gitara_solo"] = signal.sosfilt(signal.butter(2, [150, 6000], "band", fs=FS, output="sos"), solo)
def saw(f, d, det=0.0):
    tt = t(d); return signal.sawtooth(2 * np.pi * f * (1 + det) * tt)
def bassnote(f, d):
    x = saw(f, d); x = signal.sosfilt(signal.butter(2, 600, "low", fs=FS, output="sos"), x) + 0.6 * np.sin(2 * np.pi * f * t(d))
    return x * env(len(x), 0.005, 0.6)
bl = [41.2, 41.2, 55.0, 49.0, 41.2, 61.74, 55.0, 49.0] * 2
out["bas"] = place([(i * 0.5, bassnote(f, 0.48), 1.0) for i, f in enumerate(bl)], 8.5)
def sbass(f, d):
    x = saw(f, d) + saw(f, d, 0.006); sos = signal.butter(2, 900, "low", fs=FS, output="sos"); return signal.sosfilt(sos, x) * env(int(d * FS), 0.003, 0.35)
out["bas_syntezatorowy"] = place([(i * 0.25, sbass(f, 0.24), 1.0) for i, f in enumerate([55, 55, 110, 55, 65.4, 65.4, 130.8, 65.4] * 4)], 8.5)
def ep(f, d):
    tt = t(d); m = 1.0 * np.exp(-tt / 0.15); x = np.sin(2 * np.pi * f * tt + m * np.sin(2 * np.pi * 14 * f * tt) * 0.3 + 1.2 * np.exp(-tt / 0.3) * np.sin(2 * np.pi * f * tt))
    return x * env(len(tt), 0.002, 1.2)
out["pianino_elektryczne"] = place([(i * 1.0, sum(ep(f, 1.5) for f in c), 0.3) for i, c in enumerate([[220, 261.6, 329.6], [196, 246.9, 293.7], [174.6, 220, 261.6], [164.8, 207.7, 246.9]] * 2)], 9)
def synth_chord(fs_, d, att=0.01, rel=0.3):
    x = sum(saw(f, d, 0.004) + saw(f, d, -0.004) for f in fs_); x = signal.sosfilt(signal.butter(2, 3500, "low", fs=FS, output="sos"), x)
    e = np.ones(len(x)); a = int(att * FS); e[:a] = np.linspace(0, 1, a); r = int(rel * FS); e[-r:] *= np.linspace(1, 0, r); return x * e
out["syntezator"] = place([(i * 0.25, synth_chord([440, 554.4, 659.3] if (i // 4) % 2 == 0 else [392, 493.9, 587.3], 0.18, 0.003, 0.05), 0.3) for i in range(32)], 8.5)
out["pad"] = place([(0, synth_chord([220, 277.2, 329.6, 440], 4.0, 1.0, 1.0), 0.3), (4, synth_chord([196, 246.9, 293.7, 392], 4.0, 1.0, 1.0), 0.3)], 9)
def organ(fs_, d):
    tt = t(d); x = sum(sum(a * np.sin(2 * np.pi * f * h * tt) for h, a in [(0.5, 0.6), (1, 1), (2, 0.6), (3, 0.3), (4, 0.3)]) for f in fs_)
    e = np.ones(len(tt)); k = int(0.03 * FS); e[:k] = np.linspace(0, 1, k); e[-k:] = np.linspace(1, 0, k); return x * e
out["organy"] = place([(0, organ([130.8, 164.8, 196], 2.0), 1), (2, organ([110, 146.8, 174.6], 2.0), 1), (4, organ([98, 123.5, 146.8, 196], 3.0), 1)], 9)
def bowed(f, d, formants):
    tt = t(d); vib = 1 + 0.006 * np.sin(2 * np.pi * 5.5 * tt) * np.clip(tt / 0.4, 0, 1)
    x = signal.sawtooth(2 * np.pi * np.cumsum(f * vib) / FS); y = 0
    for fc, bw, g in formants: y = y + g * signal.sosfilt(signal.butter(2, [fc - bw / 2, fc + bw / 2], "band", fs=FS, output="sos"), x)
    e = np.ones(len(tt)); a = int(0.08 * FS); r = int(0.15 * FS); e[:a] = np.linspace(0, 1, a); e[-r:] = np.linspace(1, 0, r); return y * e
vf = [(300, 200, 1.0), (1000, 600, 0.6), (2800, 1500, 0.4)]
out["skrzypce"] = place([(i * 0.8, bowed(f, 0.75, vf), 1) for i, f in enumerate([440, 493.9, 523.3, 587.3, 659.3, 587.3, 523.3, 493.9, 440, 659.3])], 9)
cf = [(150, 120, 1.0), (500, 400, 0.6), (1500, 1000, 0.3)]
out["wiolonczela"] = place([(i * 1.2, bowed(f, 1.15, cf), 1) for i, f in enumerate([130.8, 146.8, 164.8, 174.6, 196.0, 174.6, 130.8])], 9)
def choir(fs_, d):
    vow = [(700, 200, 1.0), (1150, 250, 0.5), (2800, 400, 0.2)]
    return sum(bowed(f * (1 + rng.uniform(-0.003, 0.003)), d, vow) for f in fs_ for _ in range(3))
out["chor"] = place([(0, choir([220, 277.2, 329.6, 110], 3.0), 1), (3, choir([196, 246.9, 293.7, 98], 3.0), 1)], 9)
# measurement signals
imp = np.zeros(int(4 * FS)); imp[int(0.1 * FS)] = 1.0; out["impuls"] = imp
for k, x in out.items():
    x = fade(norm(x)) if k != "impuls" else x * 10 ** (-3 / 20)
    sf.write(sys.argv[2] + f"/{k}.wav", x.astype(np.float32), FS, subtype="FLOAT")
print(len(out), "files")
