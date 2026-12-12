# SPACE

Silnik fizycznej symulacji akustycznej dla produktów **SPACE REVERB** (a w przyszłości **SPACE DELAY**).
Projektujesz przestrzeń, a pogłos jest wynikiem jej fizyki.

Pełna architektura: [docs/architecture.md](docs/architecture.md). Raporty: [etap 2](docs/reports/stage2.md), [etap 2b](docs/reports/stage2b.md), [etap 3](docs/reports/stage3.md), [etap 5](docs/reports/stage5.md), [etap 6](docs/reports/stage6.md). Biblioteka materiałów: [docs/materials.md](docs/materials.md).

## Stan projektu

| Etap | Zakres | Stan |
| --- | --- | --- |
| 1 | Architektura | gotowe |
| 2 | Prototyp prostopadłościennego pomieszczenia (źródła pozorne + ray tracing, powietrze ISO 9613-1) | gotowe |
| 2b | Prosta wtyczka VST3 / Standalone bez własnego GUI, splot bez latencji | gotowe (Linux sprawdzony; Windows budowany w CI) |
| 3 | Biblioteka materiałów (dane z literatury, kąt padania, zależność od ośrodka, materiały własne) | gotowe |
| 4 | Gazy i fizyka ośrodka | gotowe |
| 5 | Model hybrydowy: mody własne poniżej podziału + akustyka geometryczna ([raport](docs/reports/stage5.md)) | gotowe |
| 6 | Kształty sal 3D: 13 kształtów na siatce trójkątów (`engine/geometry`), odbicia i ray tracing na siatce ([raport](docs/reports/stage6.md)) | gotowe |
| 7/8 | Interfejs z widokiem 3D, polskie opisy | gotowe |
| + | Tryb FIZYCZNY / KREATYWNY ([ADR 0007](docs/adr/0007-creative-mode.md)), biblioteka 25 presetów i własne presety ([opis](docs/presets.md)) | gotowe |
| 9, 10 | Dopracowanie VST3, testy | planowane |

## Instalator i instrukcja

- Instalator Windows (VST3 + Standalone + biblioteka + instrukcja, po polsku) buduje CI: artefakt `SPACE-REVERB-instalator`,
  a dla tagów `v*` także GitHub Release. Skrypt: [installer/space_reverb.iss](installer/space_reverb.iss).
- Instrukcja użytkownika (źródła po polsku): [docs/instrukcja/](docs/instrukcja/).
- Dokumentacja dla programistów (struktura, budowanie, dodawanie parametrów, wydania): [docs/dla-programistow.md](docs/dla-programistow.md).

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

## Wtyczka (etap 2b)

```
cmake -S . -B build/plugin -DSPACE_BUILD_PLUGIN=ON          # JUCE 9.0.7 pobierany przez git
cmake --build build/plugin --config Release
```

Wynik: `build/plugin/products/space_reverb/SpaceReverb_artefacts/Release/VST3/SPACE REVERB.vst3` i `Standalone/`.
Parametry: wymiary pomieszczenia, materiały (wszystkie ściany, każda ściana osobno, podłoga, sufit; biblioteka + własny absorber porowaty), ośrodek (powietrze/próżnia),
temperatura, wilgotność, ciśnienie, położenie źródła i słuchacza, rozstaw mikrofonów AB, Dry/Wet, jakość symulacji.
Latencja: 0 próbek. Symulacja w tle (najpierw szkic, potem pełna jakość), zmiana IR z przenikaniem 150 ms.

## Użycie spacecli

```
spacecli render examples/scenes/small_studio.json out/small_studio
```

Powstaje `ir.wav` (odpowiedź impulsowa, kanały = mikrofony), `ir_modal.wav` (mody, poniżej podziału), `ir_early.wav`, `ir_late.wav`,
`report.md` (po polsku), `report.json` i katalog `demo/` z sygnałami testowymi (suche i z pogłosem).
Własne nagranie: `--input moje.wav` (ta sama częstotliwość próbkowania co scena).
`spacecli materials` wypisuje tabelę biblioteki materiałów (Markdown).

## Struktura

```
engine/core        matematyka, FFT, bank filtrów oktawowych, WAV (bez JUCE)
engine/physics     ośrodek (powietrze ISO 9613-1, próżnia), pomieszczenie
engine/materials   biblioteka materiałów, modele pochłaniania i rozpraszania, zależność od kąta i ośrodka
engine/acoustics   źródła pozorne, ray tracing, synteza IR, model modalny (hybryda), analiza, symulator
engine/render      splot w czasie rzeczywistym (FIR + dwa poziomy partycji FFT), bez alokacji w wątku audio
products/space_reverb  wtyczka JUCE (VST3 + Standalone) i test dymny
tools/spacecli     scena JSON -> WAV + raport
tests              testy jednostkowe i walidacji fizycznej (Catch2)
examples/scenes    przykładowe sceny
data/materials     wbudowana biblioteka materiałów (JSON ze źródłami danych)
docs               architektura, decyzje (ADR), raporty
```

Zasady: silnik nie zależy od JUCE, każda wartość fizyczna ma etykietę wiarygodności,
symulacja nigdy nie działa w wątku audio, żadnych atrap funkcji.

Kod jest własnością autora projektu. Wszelkie prawa zastrzeżone. Biblioteki zewnętrzne: `third_party/`
(Catch2, Boost Software License 1.0), nlohmann/json (MIT, pobierany przez CMake). Dane materiałów: tabele M. Vorländera
(*Auralization*, 2008) w transkrypcji pyroomacoustics (MIT), szczegóły w `docs/materials.md`.
