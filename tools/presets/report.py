#!/usr/bin/env python3
"""Measurement tables of the instrument preset library (docs/presets-instrumenty.md).

  python3 -I tools/presets/report.py IRDIR MIXMETRICS.json > tables.md

IRDIR: SpaceReverbPresetRender --out output analysed with analyse.py --json IRDIR/metrics.json.
MIXMETRICS: mix_metrics.json written by odsluch.py (renders on audio material). Nothing is typed by hand.
"""
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]


def main():
    irdir = pathlib.Path(sys.argv[1])
    m = json.load(open(irdir / "metrics.json"))
    mx = json.load(open(sys.argv[2]))
    lib = json.load(open(ROOT / "data/presets/instrumenty.json"))["presets"]
    key = {k.split("_", 1)[1].replace("_", " "): k for k in m}
    cat = None
    print("Kolumny: T20 = czas pogłosu w środku pasma (500 Hz-1 kHz), EDT = wczesny czas zaniku, BR = T20(125 Hz)/T20(środek), "
          "HF = T20(4 kHz)/T20(środek), start = opóźnienie pogłosu względem suchego sygnału, C80 = klarowność sygnału Wet, "
          "IACC = korelacja L/P późnego ogona (0 = szeroko, 1 = mono), mono = utrata energii Wet po zsumowaniu do mono (−3 dB = "
          "kanały nieskorelowane, bez wygaszania), Wet = sugerowany poziom, szczyt = szczyt miksu Dry 0 dB + Wet sugerowany przy "
          "materiale o szczycie −3 dBFS, Wet 0 dB = szczyt samego toru Wet przy Wet 0 dB, obwiednia = zachowana modulacja obwiedni "
          "(czytelność; 100 % = jak sucho), atak = spadek kontrastu ataku na werblu/perkusji, rez. = największy wąski szczyt "
          "40-300 Hz ponad wygładzoną charakterystykę, flutter = okresowość obwiedni 2-8 kHz (powyżej ok. 0,3 słyszalne trzepotanie).\n")
    for p in lib:
        if p["category"] != cat:
            cat = p["category"]
            print(f"\n### {cat}\n")
            print("| Preset | Tryb | T20 [s] | EDT [s] | BR | HF | start [ms] | C80 [dB] | IACC | mono [dB] | Wet [dB] | szczyt [dBFS] | Wet 0 dB [dBFS] | obwiednia | atak [dB] | rez. [dB] | flutter |")
            print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
        k = key[p["name"]]
        r, q = m[k], mx[k]
        pm = q["per_material"][q["materials"][0]]
        atk = pm.get("attack_contrast_drop_db")
        mode = "kreatywny" if p["values"]["mode"] == "creative" else "fizyczny"
        print(f"| {p['name']} | {mode} | {r['mid']:.2f} | {r['edt_mid']:.2f} | {r['br']:.2f} | {r['hf']:.2f} | {r['pre']:.0f} | {r['c80']:.1f} | "
              f"{r['iacc_l']:.2f} | {r['mono']['all']:.1f} | {int(round(q['wet_db'])):+d} | {pm['peak_mix']:.1f} | {q['peak_wet_0db']:+.1f} | "
              f"{pm['mod_kept_pct']:.0f} % | {'-' if atk is None else f'{max(atk, 0):.1f}'} | {r['lfpeak']:.1f} | {r['flutter']:.2f} |")


if __name__ == "__main__":
    main()
