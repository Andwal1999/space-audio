#!/usr/bin/env python3
"""Build the measured-values tables of the quality report from metric files.

Usage: make_report.py OUT.md LABEL=metrics.tsv [LABEL=metrics.tsv ...]

Each metrics file holds lines "group<TAB>name<TAB>value<TAB>limit", written by the quality tests
(tests/quality, SpaceReverbQualityTest) when SPACE_QUALITY_METRICS is set. One column per label
(e.g. Linux, Windows). Nothing in the tables is typed by hand.
"""
import sys
from collections import OrderedDict

GROUP_TITLES = OrderedDict([
    ("fizyka", "Fizyka: prędkość dźwięku, czasy dojścia, mody"),
    ("pogłos", "Czas pogłosu względem wzorów Eyringa"),
    ("energia", "Energia i stabilność odpowiedzi impulsowej"),
    ("faza", "Spójność fazowa"),
    ("ogon", "Ogon pogłosowy: gęstość i brak okresowości"),
    ("barwa", "Barwa (charakterystyka częstotliwościowa)"),
    ("częstotliwość próbkowania", "Niezależność od częstotliwości próbkowania"),
    ("stereo", "Stereo"),
    ("splot", "Splot w czasie rzeczywistym"),
    ("opóźnienie", "Opóźnienie (latency)"),
    ("stan", "Zapis i odczyt stanu w DAW"),
    ("trzaski", "Trzaski przy automatyzacji i zmianach przestrzeni"),
    ("czas rzeczywisty", "Bezpieczeństwo wątku audio"),
    ("symulacja", "Czas symulacji (wątek w tle)"),
    ("cpu", "Obciążenie CPU wątku audio"),
    ("długa praca", "Długa praca (soak)"),
])


def fmt(v):
    try:
        x = float(v)
    except ValueError:
        return v
    if x == 0:
        return "0"
    if abs(x) >= 1000 or x == int(x):
        return f"{x:.0f}"
    if abs(x) >= 10:
        return f"{x:.1f}"
    if abs(x) >= 0.01:
        return f"{x:.3f}"
    return f"{x:.2e}"


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    out = sys.argv[1]
    labels, data = [], OrderedDict()  # group -> name -> {label: (value, limit)}
    for arg in sys.argv[2:]:
        label, path = arg.split("=", 1)
        labels.append(label)
        try:
            lines = open(path, encoding="utf-8").read().splitlines()
        except OSError:
            continue
        for line in lines:
            parts = line.split("\t")
            if len(parts) < 3:
                continue
            group, name, value = parts[0], parts[1], parts[2]
            limit = parts[3] if len(parts) > 3 else ""
            data.setdefault(group, OrderedDict()).setdefault(name, {})[label] = (value, limit)
    groups = [g for g in GROUP_TITLES if g in data] + [g for g in data if g not in GROUP_TITLES]
    with open(out, "w", encoding="utf-8") as f:
        f.write("<!-- Wygenerowane przez tools/quality/make_report.py z plików pomiarów. Nie edytować ręcznie. -->\n\n")
        for g in groups:
            f.write(f"### {GROUP_TITLES.get(g, g)}\n\n")
            f.write("| Pomiar | " + " | ".join(labels) + " | Kryterium |\n")
            f.write("|---|" + "---:|" * len(labels) + "---|\n")
            for name, per in data[g].items():
                limit = next((lim for (_, lim) in per.values() if lim), "")
                cells = [fmt(per[l][0]) if l in per else "–" for l in labels]
                esc = lambda t: t.replace("|", "\\|")
                f.write(f"| {esc(name)} | " + " | ".join(cells) + f" | {esc(limit)} |\n")
            f.write("\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
