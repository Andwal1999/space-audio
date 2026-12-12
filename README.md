# SPACE

Silnik fizycznej symulacji akustycznej dla produktów **SPACE REVERB** (a w przyszłości **SPACE DELAY**).
Projektujesz przestrzeń, a pogłos jest wynikiem jej fizyki.

Pełna architektura: [docs/architecture.md](docs/architecture.md). Raport etapu 2: [docs/reports/stage2.md](docs/reports/stage2.md).

## Stan projektu

| Etap | Zakres | Stan |
| --- | --- | --- |
| 1 | Architektura | gotowe |
| 2 | Prototyp prostopadłościennego pomieszczenia (źródła pozorne + ray tracing, powietrze ISO 9613-1) | gotowe |
| 2b | Prosta wtyczka VST3 / Standalone bez własnego GUI | w toku |
| 3–10 | Materiały, gazy, model hybrydowy, geometrie 3D, GUI, VST3, testy | planowane |

## Budowanie (Linux)

```
cmake --preset linux-release
cmake --build build/linux-release -j
ctest --test-dir build/linux-release --output-on-failure
```

## Budowanie (Windows, Visual Studio 2022)

```
cmake --preset windows-x64
cmake --build build/windows-x64 --config Release
```

## Użycie spacecli

```
spacecli render examples/scenes/small_studio.json out/small_studio
```

Powstaje `ir.wav` (odpowiedź impulsowa, kanały = mikrofony), `ir_early.wav`, `ir_late.wav`,
`report.md` (po polsku), `report.json` i katalog `demo/` z sygnałami testowymi (suche i z pogłosem).
Własne nagranie: `--input moje.wav` (ta sama częstotliwość próbkowania co scena).

## Struktura

```
engine/core        matematyka, FFT, bank filtrów oktawowych, WAV (bez JUCE)
engine/physics     ośrodek (powietrze ISO 9613-1, próżnia), pomieszczenie, materiały
engine/acoustics   źródła pozorne, ray tracing, synteza IR, mody, analiza, symulator
tools/spacecli     scena JSON -> WAV + raport
tests              testy jednostkowe i walidacji fizycznej (Catch2)
examples/scenes    przykładowe sceny
docs               architektura, decyzje (ADR), raporty
```

Zasady: silnik nie zależy od JUCE, każda wartość fizyczna ma etykietę wiarygodności,
symulacja nigdy nie działa w wątku audio, żadnych atrap funkcji.

Kod jest własnością autora projektu. Wszelkie prawa zastrzeżone. Biblioteki zewnętrzne: `third_party/`
(Catch2, Boost Software License 1.0), nlohmann/json (MIT, pobierany przez CMake).
