#!/usr/bin/env python3
"""Objective measurements of rendered preset impulse responses (tools/presets, stage 11).

Reads DIR/<nn_name>/ir.wav (stereo, 48 kHz) written by SpaceReverbPresetRender --out DIR and prints,
per preset, the measurements used to design and check the instrument library:

  pre      delay of the first arrival in the wet signal [ms] (the dry signal is not delayed: this is the
           effective pre-delay of the reverb)
  T30/T20/EDT  per octave band 63 Hz-8 kHz (Schroeder integration, -5..-35 / -5..-25 / 0..-10 dB).
           Preset design uses T20: in rooms with unevenly placed absorption the decay is not a single
           exponential, and T20 describes the audible part of the tail more steadily than T30
  BR, HF   T20(125 Hz) / T20(mid) and T20(4 kHz) / T20(mid), mid = mean of 500 Hz and 1 kHz
  C50/C80  clarity of the wet signal [dB]
  DRR      direct (first arrival +-2.5 ms) to rest of the response [dB]
  IACC     max normalised L/R cross-correlation within +-1 ms, early (0-80 ms) and late (> 80 ms)
  mono     energy of (L+R)/2 relative to the mean of L and R energies [dB]: 0 = identical channels,
           -3 = uncorrelated, below -3 = partial cancellation in mono
  tone     power spectral density of the reverberant part per octave relative to 1 kHz [dB]
  lfpeak   largest 1/12-octave peak above the 1-octave smoothed magnitude between 40 and 300 Hz [dB]
  ring     largest ratio of a 1/3-octave T30 (50-200 Hz) to the mean of its two neighbour bands
  flutter  largest normalised autocorrelation of the 2-8 kHz envelope (lags 4-60 ms) in 50-500 ms
  gain     broadband energy gain of the IR for white noise [dB]

Usage: python3 -I tools/presets/analyse.py DIR [--json OUT.json]
"""
import json
import pathlib
import sys

import numpy as np
import soundfile as sf
from scipy import signal

BANDS = [63, 125, 250, 500, 1000, 2000, 4000, 8000]


def octave_filter(fc, fs, frac=1.0):
    lo, hi = fc * 2 ** (-0.5 * frac), fc * 2 ** (0.5 * frac)
    return signal.butter(4, [lo, min(hi, 0.45 * fs)], btype="band", fs=fs, output="sos")


def edc_db(x):
    e = np.cumsum((x ** 2)[::-1])[::-1]
    e = e / max(e[0], 1e-30)
    return 10 * np.log10(np.maximum(e, 1e-30))


def decay_time(edc, fs, lo, hi):
    """Time for 60 dB from a line fitted between lo and hi dB of the EDC (None if not reached)."""
    idx = np.where((edc <= lo) & (edc >= hi))[0]
    if len(idx) < 10 or edc[-1] > hi:
        return None
    t = idx / fs
    slope, _ = np.polyfit(t, edc[idx], 1)
    return -60.0 / slope if slope < 0 else None


def first_arrival(h):
    a = np.abs(h).max(axis=0)
    return int(np.argmax(a > 0.25 * a.max()))


def iacc(l, r, fs):
    lag = int(0.001 * fs)
    n = np.sqrt(np.sum(l ** 2) * np.sum(r ** 2))
    if n <= 0:
        return 0.0
    c = signal.correlate(l, r, mode="full", method="fft")
    mid = len(r) - 1
    return float(np.max(np.abs(c[mid - lag: mid + lag + 1])) / n)


def analyse(path):
    h, fs = sf.read(str(path), always_2d=True)
    h = h.T  # channels x samples
    t0 = first_arrival(h)
    m = h.mean(axis=0)
    res = {"pre": 1000.0 * t0 / fs, "len": h.shape[1] / fs}
    t30, t20, edt = {}, {}, {}
    for fc in BANDS:
        sos = octave_filter(fc, fs)
        vals30, vals20, valsedt = [], [], []
        for ch in h:
            y = signal.sosfilt(sos, ch)[t0:]
            e = edc_db(y)
            vals30.append(decay_time(e, fs, -5, -35))
            vals20.append(decay_time(e, fs, -5, -25))
            valsedt.append(decay_time(e, fs, 0, -10))
        t30[fc] = np.mean([v for v in vals30 if v]) if any(vals30) else None
        t20[fc] = np.mean([v for v in vals20 if v]) if any(vals20) else None
        edt[fc] = np.mean([v for v in valsedt if v]) if any(valsedt) else None
    res["t30"], res["t20"], res["edt"] = t30, t20, edt
    mid = np.mean([t20[500], t20[1000]]) if t20[500] and t20[1000] else None
    res["mid"] = mid
    res["t30_mid"] = np.mean([t30[500], t30[1000]]) if t30[500] and t30[1000] else None
    res["edt_mid"] = np.mean([edt[500], edt[1000]]) if edt[500] and edt[1000] else None
    res["br"] = t20[125] / mid if mid and t20[125] else None
    res["hf"] = t20[4000] / mid if mid and t20[4000] else None
    e = (h ** 2).mean(axis=0)
    w = int(0.0025 * fs)
    direct = e[max(0, t0 - w): t0 + w].sum()
    res["drr"] = 10 * np.log10(direct / max(e.sum() - direct, 1e-30))
    for name, ms in (("c50", 50), ("c80", 80)):
        k = t0 + int(ms * fs / 1000)
        res[name] = 10 * np.log10(e[t0:k].sum() / max(e[k:].sum(), 1e-30))
    k80 = t0 + int(0.08 * fs)
    res["iacc_e"] = iacc(h[0, t0:k80], h[1, t0:k80], fs)
    res["iacc_l"] = iacc(h[0, k80:], h[1, k80:], fs)
    # mono compatibility per band and broadband, on the wet signal
    mono = {}
    for fc in [None] + BANDS:
        if fc is None:
            l, r = h[0], h[1]
        else:
            sos = octave_filter(fc, fs)
            l, r = signal.sosfilt(sos, h[0]), signal.sosfilt(sos, h[1])
        el, er, em = np.sum(l ** 2), np.sum(r ** 2), np.sum(((l + r) / 2) ** 2)
        mono[fc or "all"] = 10 * np.log10(em / max(0.5 * (el + er), 1e-30))
    res["mono"] = mono
    # tonal balance of the reverberant part (after the direct sound), PSD per octave re 1 kHz
    rev = m[t0 + w:]
    f, p = signal.welch(rev, fs, nperseg=8192, scaling="density") if len(rev) > 8192 else (None, None)
    tone = {}
    if f is not None:
        for fc in BANDS:
            sel = (f >= fc / np.sqrt(2)) & (f < fc * np.sqrt(2))
            tone[fc] = 10 * np.log10(np.mean(p[sel]) + 1e-30)
        ref = tone[1000]
        tone = {k: v - ref for k, v in tone.items()}
    res["tone"] = tone
    # low-frequency peaks: 1/12-octave vs 1-octave smoothed magnitude of the response (mean of L, R)
    n = 1 << int(np.ceil(np.log2(len(m))))
    H = np.mean([np.abs(np.fft.rfft(ch, n)) ** 2 for ch in h], axis=0)
    fr = np.fft.rfftfreq(n, 1 / fs)

    def smooth(fc, frac):
        sel = (fr >= fc * 2 ** (-frac / 2)) & (fr < fc * 2 ** (frac / 2))
        return np.mean(H[sel])

    peaks = []
    for fc in np.geomspace(40, 300, 60):
        peaks.append(10 * np.log10(smooth(fc, 1 / 12) / smooth(fc, 1.0)))
    res["lfpeak"] = float(np.max(peaks))
    res["lfpeak_f"] = float(np.geomspace(40, 300, 60)[int(np.argmax(peaks))])
    # ringing: 1/3-octave T30 between 40 and 250 Hz
    rts = []
    for fc in [40, 50, 63, 80, 100, 125, 160, 200, 250]:
        sos = signal.butter(3, [fc * 2 ** (-1 / 6), fc * 2 ** (1 / 6)], btype="band", fs=fs, output="sos")
        y = signal.sosfilt(sos, m)[t0:]
        rts.append(decay_time(edc_db(y), fs, -5, -25) or 0.0)
    rts = np.array(rts)
    # a band that rings much longer than both neighbours (an isolated, slowly decaying mode)
    local = [rts[i] / max(0.5 * (rts[i - 1] + rts[i + 1]), 1e-6) for i in range(1, len(rts) - 1) if rts[i - 1] > 0 and rts[i + 1] > 0]
    res["ring"] = float(max(local)) if local else None
    res["ring_f"] = [50, 63, 80, 100, 125, 160, 200][int(np.argmax(local))] if local else None
    # flutter: periodicity of the 2-8 kHz envelope 50-500 ms after the first arrival
    sos = signal.butter(4, [2000, 8000], btype="band", fs=fs, output="sos")
    y = signal.sosfilt(sos, m)
    seg = y[t0 + int(0.05 * fs): t0 + int(0.5 * fs)]
    if len(seg) > fs // 10:
        env = np.abs(signal.hilbert(seg))
        env = signal.decimate(env, 8)
        # remove the decay trend
        env = env / np.maximum(signal.savgol_filter(env, 301 if len(env) > 301 else (len(env) // 2) * 2 - 1, 1), 1e-12) - 1
        ac = signal.correlate(env, env, mode="full")[len(env) - 1:]
        ac = ac / ac[0]
        fs2 = fs / 8
        lags = slice(int(0.004 * fs2), int(0.06 * fs2))
        res["flutter"] = float(np.max(ac[lags]))
    else:
        res["flutter"] = None
    res["gain"] = 10 * np.log10(e.sum())
    return res


def fmt(v, d=2):
    return "-" if v is None else f"{v:.{d}f}"


def main():
    root = pathlib.Path(sys.argv[1])
    out = {}
    for d in sorted(p for p in root.iterdir() if (p / "ir.wav").exists()):
        r = analyse(d / "ir.wav")
        out[d.name] = r
        t = r["t20"]
        print(f"{d.name[:38]:38s} pre {r['pre']:5.1f}  T20 " + " ".join(fmt(t[b], 2) for b in BANDS)
              + f" | mid {fmt(r['mid'])} EDT {fmt(r['edt_mid'])} BR {fmt(r['br'])} HF {fmt(r['hf'])}"
              + f" | C80 {r['c80']:5.1f} DRR {r['drr']:5.1f} IACC {r['iacc_e']:.2f}/{r['iacc_l']:.2f} mono {r['mono']['all']:5.1f}"
              + f" | lfpk {r['lfpeak']:4.1f}@{r['lfpeak_f']:.0f} ring {fmt(r['ring'])}@{r['ring_f']} flut {fmt(r['flutter'])} gain {r['gain']:5.1f}")
    if "--json" in sys.argv:
        json.dump(out, open(sys.argv[sys.argv.index("--json") + 1], "w"), indent=1, default=float)


if __name__ == "__main__":
    main()
