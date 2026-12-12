"""Listening renders and measurements on audio material for the instrument presets.

  SPACE_MATERIAL=DIR python3 -I tools/presets/odsluch.py IRDIR OUTDIR [--write]

For every preset (IRDIR/<nn_name>/ir.wav) the mix Dry 0 dB + Wet is computed like the plugin does it (stereo dry
plus the mono sum convolved with the L/R response) at a suggested Wet level that keeps the reverb a fixed amount
below the dry signal (depending on the decay time and the kind of preset). Measured: peaks, Wet gain, kept envelope
modulation (clarity), attack contrast on drums, mono fold-down, comb ripple from the direct sound in the wet path.
--write saves the mixes as FLAC 24 bit.
"""
import json, sys, pathlib, re
import numpy as np, soundfile as sf
from scipy import signal
FS = 48000
FX_NAMES = {"infinite", "deep", "floating", "dream", "frozen", "cosmic", "endless", "experimental"}
import os
MAT = pathlib.Path(os.environ.get("SPACE_MATERIAL", "/tmp/material"))  # dry test material (material_testowy.py)
def materials_for(name):
    n = name.lower()
    table = [("male vocal", ["wokal_meski_mowa", "wokal_meski_mowa2"]), ("female vocal", ["wokal_zenski_mowa", "wokal_zenski_spiew_z_gitara"]),
             ("snare", ["werbel", "zestaw_perkusyjny"]), ("kick", ["stopa", "perkusja_i_bas"]), ("toms", ["tomy", "zestaw_perkusyjny"]),
             ("drum kit", ["zestaw_perkusyjny", "perkusja_i_bas"]), ("cymbals", ["talerze"]), ("percussion", ["perkusjonalia"]),
             ("acoustic guitar", ["gitara_akustyczna", "wokal_zenski_spiew_z_gitara"]), ("guitar solo", ["gitara_solo"]),
             ("electric guitar – ambient", ["gitara_elektryczna", "gitara_solo"]), ("electric guitar", ["gitara_elektryczna"]),
             ("synth bass", ["bas_syntezatorowy"]), ("bass", ["bas", "perkusja_i_bas"]),
             ("electric piano", ["pianino_elektryczne"]), ("piano", ["fortepian_ragtime", "fortepian_walc"]),
             ("synth pad", ["pad"]), ("synthesizer", ["syntezator"]), ("organ", ["organy"]),
             ("violin", ["skrzypce", "orkiestra_smyczkowa"]), ("cello", ["wiolonczela"]), ("string section", ["orkiestra_smyczkowa"]),
             ("orchestra", ["orkiestra_czelesta", "orkiestra_smyczkowa"]), ("choir", ["chor"])]
    for k, v in table:
        if k in n: return v
    return ["pad", "werbel", "wokal_zenski_mowa"]  # special effects
def env(x, ms=5):
    n = int(ms * FS / 1000); return np.sqrt(np.convolve(x ** 2, np.ones(n) / n, mode="same") + 1e-20)
def modulation_index(x, lo=None):
    if lo: x = signal.sosfilt(signal.butter(4, lo, "low", fs=FS, output="sos"), x)
    e = np.abs(signal.hilbert(x)); e = signal.sosfilt(signal.butter(2, 30, "low", fs=FS, output="sos"), e)
    e = signal.decimate(signal.decimate(e, 10), 10)  # 480 Hz
    f, p = signal.welch(e - e.mean(), 480, nperseg=min(len(e), 1024))
    sel = (f >= 1) & (f <= 16); return np.sqrt(np.sum(p[sel])) / (e.mean() + 1e-12)
def attack_contrast(x):
    e = 20 * np.log10(env(x, 2)); pk, _ = signal.find_peaks(e, height=e.max() - 20, distance=int(0.12 * FS))
    v = [e[p] - np.mean(e[p + int(0.03 * FS): p + int(0.08 * FS)]) for p in pk if p + int(0.08 * FS) < len(e)]
    return float(np.median(v)) if v else None
def suggested_reverb_level(name, cat_rt):
    n = name.lower(); r = -12 - 3 * np.log2(max(cat_rt, 0.3))
    if "bass" in n and "synth" not in n: r -= 4
    if any(k in n for k in ("intimate", "tight")): r -= 1
    if n.split(" ")[0] in FX_NAMES: r += 6  # special effects are meant to be heard
    return r
def main():
    irdir, outdir = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]); write = "--write" in sys.argv
    metrics = json.load(open(irdir / "metrics.json"))
    res = {}
    for d in sorted(p for p in irdir.iterdir() if (p / "ir.wav").exists()):
        name = re.sub(r"^\d+_", "", d.name).replace("_", " ")
        h, fs = sf.read(str(d / "ir.wav"), always_2d=True); h = h.T
        mats = materials_for(name); m = metrics[d.name]
        rt = min(m["mid"] or 1.0, 6.0)
        r = {"materials": mats}
        # wet/dry energy ratio on the primary material at Wet 0 dB
        dry0, _ = sf.read(str(MAT / f"{mats[0]}.wav"), always_2d=True)
        mono0 = dry0.mean(axis=1)
        wet0 = np.stack([signal.fftconvolve(mono0, h[c]) for c in range(2)], 1)
        ratio = 10 * np.log10(np.sum(wet0 ** 2) / 2 / np.sum(mono0 ** 2))
        target = suggested_reverb_level(name, rt)
        wet_db = float(np.clip(np.round(target - ratio), -30, 6))
        g = 10 ** (wet_db / 20); r["wet_db"] = wet_db; r["reverb_rel_dry_db"] = ratio + wet_db
        r["peak_wet_0db"] = 20 * np.log10(np.abs(wet0).max() + 1e-12)
        a = np.abs(h[:, max(0, int(m["pre"] * FS / 1000) - 50): int(m["pre"] * FS / 1000) + 50]).max() * g
        r["comb_ripple_db"] = 20 * np.log10((1 + a) / max(1 - a, 1e-6))
        r["per_material"] = {}
        for mat in (mats if any(k in name.lower() for k in ("female vocal", "snare")) else mats[:1]):
            dry, _ = sf.read(str(MAT / f"{mat}.wav"), always_2d=True)
            if dry.shape[1] == 1: dry = np.repeat(dry, 2, axis=1)
            mono = dry.mean(axis=1)
            wet = np.stack([signal.fftconvolve(mono, h[c]) for c in range(2)], 1)
            n = len(wet); dryp = np.zeros((n, 2)); dryp[:len(dry)] = dry
            mix = dryp + g * wet
            q = {"peak_mix": 20 * np.log10(np.abs(mix).max()), "peak_dry": 20 * np.log10(np.abs(dry).max())}
            md, mm = modulation_index(dryp.mean(1)), modulation_index(mix.mean(1))
            q["mod_kept_pct"] = 100 * mm / md
            if any(k in mat for k in ("bas", "stopa")):
                q["lf_mod_kept_pct"] = 100 * modulation_index(mix.mean(1), 150) / modulation_index(dryp.mean(1), 150)
            if any(k in mat for k in ("werbel", "stopa", "tomy", "perkus", "zestaw", "talerze")):
                cd, cm = attack_contrast(dryp.mean(1)), attack_contrast(mix.mean(1))
                q["attack_contrast_drop_db"] = (cd - cm) if cd is not None and cm is not None else None
            # mono fold-down of the mix: (L+R)/2 vs mean channel energy
            q["mix_mono_db"] = 10 * np.log10(np.sum(mix.mean(1) ** 2) / (0.5 * np.sum(mix ** 2)))
            r["per_material"][mat] = q
            if write:
                od = outdir / d.name; od.mkdir(parents=True, exist_ok=True)
                tail_end = min(len(mix), len(dry) + int(10 * FS))
                out = mix[:tail_end].copy(); f = int(FS); out[-f:] *= np.linspace(1, 0, f)[:, None]
                sf.write(str(od / f"{mat}_mokry_Wet{int(wet_db):+d}dB.flac"), out, FS, subtype="PCM_24")
        res[d.name] = r
        pm = r["per_material"][mats[0]]
        print(f"{d.name[:36]:36s} Wet {wet_db:+4.0f} dB  rev/dry {r['reverb_rel_dry_db']:5.1f}  peak mix {pm['peak_mix']:5.1f}  wet@0dB peak {r['peak_wet_0db']:5.1f}  mod {pm['mod_kept_pct']:4.0f}%"
              + (f"  LFmod {pm['lf_mod_kept_pct']:4.0f}%" if 'lf_mod_kept_pct' in pm else "")
              + (f"  atak -{pm['attack_contrast_drop_db']:.1f} dB" if pm.get('attack_contrast_drop_db') is not None else "") + f"  comb {r['comb_ripple_db']:.1f}")
    json.dump(res, open(outdir / "mix_metrics.json", "w"), indent=1, default=float)
main()
