# SPACE – dokumentacja dla programistów

Krótki przewodnik po repozytorium: jak jest zbudowane, jak je zbudować, jak dodać parametr i jak wydać instalator.
Szczegóły architektury: [architecture.md](architecture.md) i decyzje w [adr/](adr/).

## Struktura repozytorium

```
engine/                 silnik fizyczny, C++20, BEZ JUCE (współdzielony z przyszłym SPACE DELAY)
  core/                 wektory, pasma oktawowe, FFT (pocketfft), bank filtrów, WAV, etykiety wiarygodności
  physics/              ośrodek: powietrze ISO 9613-1, gazy i mieszaniny, próżnia; geometria sali
  materials/            biblioteka materiałów (data/materials/builtin.json wkompilowany w kod), modele kąta i ośrodka
  acoustics/            scena (SceneDesc, JSON), źródła pozorne, ray tracing, synteza późnego pogłosu, mody, analiza
  render/               splot bez latencji (partycjonowany), plany FFT, korektor parametryczny (ParametricEq, ADR 0009)
  modulation/           generator fal Liquid Wave: pole fal 2D (WaveField) i modulator pogłosu (WaveModulator), ADR 0010
products/space_reverb/  wtyczka JUCE (VST3 + Standalone)
  Source/               procesor, parametry (SceneParameters), wątek symulacji (SimulationWorker), edytor
  Source/eq/            korekcja wejścia i pogłosu: parametry eq_in_* / eq_wet_*, odczepy analizatora (lock-free)
  Source/wave/          generator fal: parametry wave_* (WaveParameters), poza presetami przestrzeni
  Source/ui/            interfejs: Strings (wszystkie teksty, PL/EN), ControlPanel, RoomView3D, ResponseView, EqView, WavePage/WaveView, Theme
  Tests/                PluginSmokeTest (bez GUI), EditorSnapshot (zrzuty ekranu PNG), PluginEqTest (korekcja), WaveTest (generator fal)
tools/spacecli/         narzędzie wiersza poleceń: render sceny, tabela materiałów, właściwości ośrodka
tools/docs/             budowanie instrukcji użytkownika (HTML) i odświeżanie zrzutów
tools/reference/        skrypty danych referencyjnych (CoolProp) do testów
tests/                  testy silnika (ctest)
data/                   dane instalowane jako „Biblioteka” (materiały; kolejne katalogi trafią do instalatora same)
examples/scenes/        przykładowe sceny JSON (też instalowane do biblioteki)
installer/              skrypt Inno Setup instalatora Windows
docs/instrukcja/        źródła instrukcji użytkownika (Markdown, po polsku) + img/
docs/reports/           raporty etapów (pomiary, odsłuch)
```

Zasada: `engine/` nie zna JUCE ani GUI. Wtyczka zamienia parametry na `SceneDesc`, silnik liczy odpowiedź impulsową
w wątku roboczym, wątek audio tylko splata i miksuje (bez alokacji, bez blokad).

## Budowanie

Wymagania: CMake ≥ 3.22, kompilator C++20 (Visual Studio 2022 na Windows, GCC 13+/Clang 16+ na Linuksie), git
(JUCE 9.0.7 pobierany automatycznie; można wskazać własną kopię przez `-DSPACE_JUCE_DIR=...`).

Silnik i testy:

```
cmake --preset linux-release            # Windows: cmake --preset windows-x64
cmake --build build/linux-release -j
ctest --test-dir build/linux-release --output-on-failure
```

Wtyczka (Windows):

```
cmake --preset windows-x64 -DSPACE_BUILD_PLUGIN=ON
cmake --build build/windows-x64 --config Release -j
```

Wynik: `build/windows-x64/products/space_reverb/SpaceReverb_artefacts/Release/VST3/SPACE REVERB.vst3` i `Standalone/SPACE REVERB.exe`.
Na Windows runtime MSVC jest linkowany statycznie, więc użytkownik nie potrzebuje pakietu Visual C++ Redistributable.

Linux (wtyczka, zrzuty): potrzebne pakiety `libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libfreetype-dev
libasound2-dev libfontconfig1-dev libgl1-mesa-dev libjack-jackd2-dev` oraz `xvfb` do zrzutów.

### Paczka Linux (tar.gz)

Wydanie dla użytkowników budujemy w kontenerze **Ubuntu 22.04** (glibc 2.35, `g++-12`), żeby działało
na Ubuntu 22.04+, Debianie 12+, Fedorze 36+ itd. Budowa na nowszym systemie podnosi wymaganą wersję glibc.

```bash
docker run --rm -v $PWD:/src -v /tmp/out:/out ubuntu:22.04 bash -c '
  apt-get update && apt-get install -y g++-12 ninja-build cmake git pkg-config libasound2-dev \
    libfontconfig1-dev libfreetype-dev libxrandr-dev libxinerama-dev libxcursor-dev libgl1-mesa-dev \
    libxi-dev libxext-dev libxcomposite-dev libjack-jackd2-dev &&
  CC=gcc-12 CXX=g++-12 cmake -S /src -B /out/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSPACE_BUILD_PLUGIN=ON &&
  cmake --build /out/build'
```

Paczka `SPACE-REVERB-<wersja>-linux-x64/`: `SPACE REVERB.vst3`, `SPACE REVERB` (Standalone; oba po `strip --strip-unneeded`),
`Biblioteka/` (= `data/` + `examples/scenes` jako `sceny/`), instrukcja PDF oraz pliki z `installer/linux/`
(`INSTALACJA.txt`, `zainstaluj.sh`, `odinstaluj.sh`). Standalone na Linuksie ma ALSA i JACK (`JUCE_JACK=1`;
libjack ładowana w czasie działania, więc nie jest wymagana). Sprawdzenie: `pluginval --strictness-level 10`.

Ten sam przepis wykonuje zadanie CI **linux-package** (kontener `ubuntu:22.04`), a pakowanie robi
`tools/release/package_linux.sh <build> <instrukcja.pdf|html> <katalog wyjściowy>`.

### macOS (VST3 + AU + Standalone, universal)

```bash
cmake --preset macos-universal -DSPACE_BUILD_PLUGIN=ON   # arm64 + x86_64, macOS 11+
cmake --build build/macos-universal -j
tools/release/package_macos.sh build/macos-universal build/manual/instrukcja.html build/macos-package
```

Na macOS dochodzi format **AU** (`kAudioUnitType_Effect`, kody `SpRv` / `Spce`; test: `auval -v aufx SpRv Spce`).
Bez certyfikatu Apple Developer ID paczki są podpisane *ad hoc* (`codesign -s -`), a `.pkg` jest niepodpisany: użytkownik
zatwierdza go raz w *Prywatność i ochrona → Otwórz mimo to* (`installer/macos/INSTALACJA-macOS.txt`). Z certyfikatem
wystarczy podmienić `--sign -` na Developer ID Application, dodać `productsign` (Developer ID Installer) i notaryzację
(`xcrun notarytool submit … --wait`, `xcrun stapler staple`).

## Dodawanie parametru wtyczki

1. **Identyfikator:** dodaj stałą w `namespace pid` w `products/space_reverb/Source/SceneParameters.h`.
2. **Definicja:** dodaj parametr w `createParameterLayout()` (`SceneParameters.cpp`) we właściwej grupie
   (zakres, wartość domyślna, jednostka). Nazwa wyświetlana w DAW: `i18n::tr(pid::...)`.
   Nie zmieniaj identyfikatorów ani wersji istniejących parametrów bez potrzeby: od nich zależy zgodność zapisanych projektów.
3. **Fizyka:** jeśli parametr zmienia scenę, dopisz jego id do `sceneParameterIds()` (wtedy zmiana uruchamia nową symulację)
   i użyj go w `buildScene()` / funkcjach pomocniczych w `SceneParameters.cpp`.
4. **Interfejs:** dodaj wiersz `{pid::..., zaawansowany?}` w tablicy `defs` w `ui/ControlPanel.cpp` (zakładka = sekcja).
   Jednostkę suwaka ustawia `textFromValueFunction` w tym samym pliku.
5. **Teksty:** w `ui/Strings.cpp` dodaj wpisy `{"<id>", "English", "Polski"}` i `{"help.<id>", "...", "..."}`.
   Wartości list wyboru tłumaczy `trName`. Wszystkie teksty widoczne dla użytkownika muszą być po polsku.
6. **Instrukcja:** opisz parametr w tabeli odpowiedniej zakładki w `docs/instrukcja/04-zakladki.md`.
7. **Zrzuty:** jeśli zmienił się wygląd, odśwież `docs/instrukcja/img` (`tools/docs/update_screenshots.sh`).
8. **Test:** `SpaceReverbSmokeTest` musi przejść; dla nowej fizyki dodaj test w `tests/`.

## Nowe dane biblioteki

Materiały: `data/materials/builtin.json` (opis pól i źródeł: [materials.md](materials.md), ADR 0005), tabela w dokumentacji:
`spacecli materials > docs/materials.md`. Wszystko w `data/` instalator kopiuje do
`C:\ProgramData\SPACE\SPACE REVERB\Biblioteka` bez zmian w skrypcie instalatora (np. przyszłe `data/presets/`).

## CI i instalator

`.github/workflows/ci.yml`:

- **engine-linux:** budowanie, testy, render przykładowych scen.
- **windows:** silnik + wtyczka, testy, smoke test, zrzuty ekranu, pluginval (poziom 5), instrukcja HTML, instalator
  Inno Setup, test instalatora (cicha instalacja, sprawdzenie plików, odinstalowanie). Artefakty:
  `SPACE-REVERB-instalator` (plik .exe) i `SPACE-REVERB-windows-x64` (pliki wtyczki, spacecli, zrzuty).
- **linux-package:** paczka tar.gz zbudowana w Ubuntu 22.04, smoke test. Artefakt `SPACE-REVERB-linux-x64`.
- **macos:** wtyczka universal, testy silnika i wtyczki, instalator `.pkg`, test instalacji, `auval`, pluginval (VST3 i AU).
  Artefakty `SPACE-REVERB-macos` (.pkg + `INSTALACJA-macOS.txt`) i `zrzuty-macos`.
- **release-linux-macos:** przy tagu `v*` dokłada paczki Linux i macOS do wydania utworzonego przez zadanie Windows.

Minuty Windows w GitHub są ograniczone, dlatego CI uruchamia się tylko dla pull requestów, gałęzi `main`, tagów `v*`
i ręcznie (*Actions → CI → Run workflow*), a nie przy każdym pushu gałęzi roboczej.

**Wydanie wersji:** podnieś `project(SPACE VERSION x.y.z)` w `CMakeLists.txt` (to także wersja wtyczki i instalatora),
scal do `main`, potem utwórz tag `vX.Y.Z` na `main`. CI zbuduje instalator Windows, paczki Linux i macOS i opublikuje je jako GitHub Release.

Instalator lokalnie (Windows, Inno Setup 6):

```
python tools/docs/build_manual.py build/manual/instrukcja.html --version 0.2.0
"C:\Program Files (x86)\Inno Setup 6\ISCC.exe" /DAppVersion=0.2.0 installer\space_reverb.iss
```

Wynik: `build/installer/SPACE-REVERB-<wersja>-Windows-x64-instalator.exe`. `AppId` w skrypcie jest stały (aktualizacje
nadpisują poprzednią instalację): nie zmieniaj go. Instalator nie jest podpisany cyfrowo; podpis (certyfikat code signing,
`SignTool` w Inno Setup) można dodać później bez zmian w reszcie.

## Instrukcja użytkownika

Źródła: `docs/instrukcja/NN-*.md`, zasady aktualizacji w [instrukcja/README.md](instrukcja/README.md).
Budowanie: `pip install markdown` i `python3 tools/docs/build_manual.py build/manual/instrukcja.html`.
