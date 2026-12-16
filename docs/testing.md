# Testy jakości i wydajności SPACE REVERB

Ten dokument opisuje, **co** jest sprawdzane automatycznie, **jak** to uruchomić i **skąd** biorą się liczby
w raporcie jakości ([docs/reports/quality.md](reports/quality.md)). Zasada projektu: nie piszemy „jakość
studyjna”, jeśli nie stoi za tym pomiar; każda liczba w tabelach raportu pochodzi z przebiegu testów.

## Trzy poziomy testów

| Poziom | Program | Gdzie działa | Czas |
|---|---|---|---|
| Testy jednostkowe silnika | `tests/space_tests` (Catch2) | Linux, Windows (CI) | ~10 s |
| Testy jakości silnika | `tests/quality/space_quality_tests`, `space_rt_tests` (Catch2) | Linux, Windows (CI) | ~25 s |
| Test jakości i wydajności wtyczki | `SpaceReverbQualityTest` (JUCE, prawdziwy procesor) | Linux (CI, pełny), Windows (CI, szybki) | 1–2 min szybki, ~10 min pełny |
| Test korekcji (EQ wejścia i pogłosu) | `SpaceReverbEqTest` (JUCE, prawdziwy procesor) + `[eq]` w `space_tests` | Linux, Windows (CI) | ~30 s szybki, ~10 min pełny |

`SpaceReverbEqTest` sprawdza: neutralność (EQ wyłączony / płaski = wyjście bit w bit równe wejściu, Bypass hosta),
zgodność zmierzonej charakterystyki z rysowaną krzywą, działanie korekcji pogłosu tylko na Wet (bez ponownej
symulacji), brak trzasków przy włączaniu / zmianie rodzaju / skokach parametrów, odczepy analizatora, brak alokacji
i blokad w `processBlock`, koszt CPU oraz długą pracę z losową automatyzacją (60 s szybki, 600 s pełny).
Charakterystyki filtrów są porównywane z wzorami RBJ Audio EQ Cookbook w `tests/test_parametric_eq.cpp`.

### 1. Fizyka względem rozwiązań analitycznych (`tests/quality/q_physics.cpp`)

- prędkość dźwięku w suchym powietrzu od −40 do 100 °C względem prawa gazu doskonałego (limit 0,2 %);
- czas dojścia dźwięku bezpośredniego `d / c` w wyrenderowanej odpowiedzi impulsowej: powietrze (−30, 20, 80 °C),
  hel, CO₂, ksenon, przy 44,1 / 48 / 96 / 192 kHz (szczyt na najbliższej próbce);
- czasy wszystkich źródeł pozornych do rzędu 3 względem niezależnie wyliczonej siatki odbić lustrzanych;
- prawo 1/r i tłumienie ośrodka dla dźwięku bezpośredniego (powietrze, hel, 1–40 m);
- mody prostopadłościanu: dokładny wzór i liczba modów względem wzoru Weyla; skalowanie modów z `c` (hel);
- T30 w salach o polu rozproszonym (rozpraszanie 1) względem wzoru Eyringa z tłumieniem powietrza, 4 sale,
  pasma 250 Hz – 4 kHz (limit 10 %);
- energia pogłosu względem teorii pola rozproszonego `E = 16π(1−ᾱ) / (A_Eyring + 4mV)` (limit 1,5 dB).

### 2. Odpowiedź impulsowa jako sygnał (`tests/quality/q_signal.cpp`)

- bank filtrów oktawowych: suma pasm odtwarza wejście (zerowa faza), maski sumują się do 1;
- każde odbicie renderowane liniowo-fazowo (symetryczne wokół czasu dojścia);
- wszystkie sceny z `examples/scenes`: wartości skończone, brak szczytu większego niż dźwięk bezpośredni,
  zanik do −55 dB w krzywej Schroedera (albo zgłoszony limit 15 s), brak składowej stałej;
- ogon: gęstość odbić NED (Abel i Huang 2006) ≈ 1 od chwili, gdy gęstość odbić osiąga 10 000/s; brak okresowości
  (autokorelacja 1–100 ms) – czyli brak „metalicznego” dzwonienia; barwa płaska dla ścian bez zależności od częstotliwości;
- niezależność od częstotliwości próbkowania (44,1–192 kHz): T30 i moc przenoszenia |H|²;
- powtarzalność: ten sam wynik przy 1, 2, 3, 7 wątkach i po zapisie/odczycie sceny JSON;
- stereo: balans, korelacja ogonów, różnica czasu dojścia L/R zgodna z geometrią.

### 3. Splot w czasie rzeczywistym (`q_convolver.cpp`, `q_realtime.cpp`)

- zgodność z dokładnym splotem offline dla buforów 1–4097 próbek i zmiennych buforów (jak w niektórych DAW);
- IR 15 s przy 192 kHz (2,88 mln próbek) odtwarzana próbka po próbce; `reset()` czyści cały stan;
- soak: 60 s szumu (w pełnym przebiegu 600 s, zmienna `SPACE_SOAK_SECONDS`), stały poziom, potem dokładna cisza
  i brak spowolnienia na wartościach zdenormalizowanych;
- `space_rt_tests`: `Convolver::process` nie używa sterty (podmieniony globalny `operator new/delete`).

### 4. Wtyczka (`products/space_reverb/Tests/PluginQualityTest.cpp`)

- opóźnienie: zgłaszane 0 próbek, zmierzone 0 próbek; ścieżka mokra zaczyna się po czasie przelotu `d / c`;
- stan DAW: wszystkie parametry odtworzone dokładnie, identyczny dźwięk po odczycie, identyczny ponowny zapis,
  stan częściowy (starsza wersja) i uszkodzony/obcy stan bez awarii;
- trzaski: ton 440 Hz, detektor składowych > 8 kHz (filtr 4. rzędu) podczas automatyzacji Dry/Wet co blok,
  zmian wymiarów, materiałów, pozycji, ośrodka (w tym próżni) i jakości; test sprawdza też, że w trakcie
  rzeczywiście przyszły nowe IR;
- bezpieczeństwo wątku audio: w każdym wywołaniu `processBlock` liczone są alokacje pamięci (wszystkie platformy)
  i blokady `pthread_mutex_lock` (Linux);
- CPU: 44,1 / 48 / 88,2 / 96 / 176,4 / 192 kHz × bufory 32–2048 (szybki tryb: 4 częstotliwości × 4 bufory),
  pokój domyślny i najcięższy przypadek (betonowa sala 50×40×25 m, IR do 15 s); średnia i p99,9 czasu bloku;
- konfiguracje kanałów mono→mono, mono→stereo, stereo→stereo;
- soak wtyczki: 60 s (pełny: 600 s) szumu różowego z automatyzacją sceny co 3 s; NaN/inf, poziom, pamięć RSS.

### 5. Generator fal Liquid Wave (`tests/test_wave.cpp`, `products/space_reverb/Tests/WaveTest.cpp`)

- silnik (`space_wave_tests`, ctest): każdy z 7 rodzajów fal porusza punkt odczytu, zostaje w −1…1 i nie skacze;
  rodzaje różnią się od siebie; częstotliwość = liczba drgań; prędkość = opóźnienie fali między dwoma punktami;
  mieszanie Suma / Iloczyn / Przewaga zgodne z definicją; każda zmiana ustawienia w trakcie bez skoku;
  godzina pracy bez NaN i z ograniczonymi licznikami; szum okresowy bez szwu; moduł wyłączony = neutralny co do bitu;
  każdy cel (poziom, jasność, szerokość, położenie, opóźnienie) zgodny z ustawioną głębokością; opóźnienie bez skoków;
- wtyczka (`SpaceReverbWaveTest --quick | --full`): wyłączony generator = wyjście identyczne co do bitu, po wyłączeniu
  powrót do brzmienia bez generatora; każdy rodzaj fali i każdy cel realnie zmienia wyjście; trzaski (ton 440 Hz,
  wszystkie cele naraz, automatyzacja rodzaju, częstotliwości, położenia, mieszania i włączania co 0,5 s);
  Bypass i Dry co do bitu; średni poziom z falami i bez; brak alokacji i blokad w `processBlock`; koszt CPU przy
  44,1–192 kHz; długa praca 120 s (pełny: 1200 s) z losową zmianą wszystkich 49 parametrów co 0,25 s;
  `--render DIR [--input plik.wav]` zapisuje pliki do odsłuchu (każdy rodzaj fali z innym celem).

Wyniki, które przekraczają kryterium z powodu **znanego i zgłoszonego** błędu, są oznaczone jako
`ZNANY BŁĄD` (wtyczka) lub `[!mayfail]` (Catch2): widać je w każdym przebiegu, ale nie blokują CI.
Po naprawie wystarczy zdjąć oznaczenie.

## Uruchamianie

```bash
# silnik + testy jakości (Linux)
cmake --preset linux-release && cmake --build build/linux-release -j
SPACE_QUALITY_METRICS=$PWD/pomiary-silnik.tsv ctest --test-dir build/linux-release --output-on-failure

# wtyczka (wymaga zależności JUCE, patrz README)
cmake -S . -B build/plugin -G Ninja -DCMAKE_BUILD_TYPE=Release -DSPACE_BUILD_PLUGIN=ON
cmake --build build/plugin -j --target SpaceReverbQualityTest SpaceReverbEqTest
Q=build/plugin/products/space_reverb/SpaceReverbQualityTest_artefacts/Release/SpaceReverbQualityTest
SPACE_QUALITY_METRICS=$PWD/pomiary-wtyczka.tsv $Q --quick      # albo --full
$Q --render-only odsluch                                         # pliki do odsłuchu
build/plugin/products/space_reverb/SpaceReverbEqTest_artefacts/Release/SpaceReverbEqTest --quick   # korekcja (EQ)

# tabele raportu z pomiarów (kolumna na platformę)
cat pomiary-silnik.tsv pomiary-wtyczka.tsv > linux.tsv
python3 tools/quality/make_report.py pomiary.md Linux=linux.tsv Windows=windows.tsv
```

Na Windows: `ctest --test-dir build/windows-x64 -C Release` oraz
`SpaceReverbQualityTest.exe --quick` (CI robi to w zadaniu `windows`; pomiary są w artefakcie
`SPACE-REVERB-windows-x64/quality`). Pełny przebieg w CI: *Actions → CI → Run workflow → full_quality*.

Szybka diagnoza trzasków: zmienna `SPACE_CLICK_DIAG=1` wypisuje chwile podmiany IR i chwile trzasków.

## Pliki do odsłuchu

`SpaceReverbQualityTest --render-only <katalog>` przepuszcza sygnały testowe przez **prawdziwą wtyczkę**
(nie przez osobny renderer) i zapisuje WAV 24 bit:

| Katalog | Przestrzeń |
|---|---|
| `01_pokoj_domyslny` | ustawienia domyślne wtyczki (8 × 6 × 3,5 m) |
| `02_sala_betonowa_30x20x12` | duża sala, ściany i sufit z betonu |
| `03_pokoj_hel` | pokój domyślny wypełniony helem |
| `04_proznia` | próżnia: tor mokry ma być ciszą |
| `05_sala_tynk_96kHz` | sala 16 × 11 × 6 m, tynk, 96 kHz |

W każdym: `impuls`, `sweep_20Hz-20kHz` (6 s, logarytmiczny), `szum_rozowy` (1,5 s), `perkusja` (120 BPM),
każdy jako `_suchy.wav` i `_mokry.wav` (tylko pogłos, znormalizowany do −1 dBFS). Plik
`06_automatyzacja_ton_i_perkusja.wav` to ton 440 Hz z perkusją przy zmianach sali, ośrodka i próżni co 2 s
(sygnał wyjściowy wtyczki bez normalizacji) – do odsłuchu trzasków przy zmianach.
W CI pliki są w artefakcie `odsluch-pliki-testowe`.
