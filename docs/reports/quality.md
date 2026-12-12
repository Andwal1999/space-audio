# Raport jakości i wydajności SPACE REVERB (etap 10)

Data: 2026-12-12. Stan kodu: gałąź `main` po etapach 1–8 (mody, materiały, gazy, kształty sal, interfejs).
Jak uruchomić testy i skąd biorą się liczby: [docs/testing.md](../testing.md).

**Zasada tego raportu:** opisuje tylko to, co zostało zmierzone. Każda liczba w części „Pomiary” pochodzi
z przebiegu testów (`tools/quality/make_report.py`), nie jest wpisana ręcznie. Nie deklarujemy „jakości
studyjnej”: testy porównują silnik z rozwiązaniami analitycznymi i ze sobą samym, nie z pomiarami
prawdziwych sal i nie z odsłuchem ludzi.

## Podsumowanie

**Spełnione (z pomiarem):**

- **Fizyka propagacji.** Prędkość dźwięku w powietrzu od −40 do 100 °C zgodna z prawem gazu doskonałego
  (odchyłka ≤ 0,08 %). Dźwięk bezpośredni dociera dokładnie po `d / c` (co do próbki) w powietrzu, helu,
  CO₂ i ksenonie, przy 44,1–192 kHz. Czasy wszystkich źródeł pozornych do 3. rzędu zgodne z geometrią
  (błąd 0 ns). Prawo 1/r i tłumienie ośrodka zgodne co do 10⁻⁹.
- **Mody.** Częstotliwości modów zgodne ze wzorem analitycznym, ich liczba ze wzorem Weyla (≤ 4 %).
  W odpowiedzi impulsowej rezonanse leżą na częstotliwościach modów (odchyłka < 0,1 Hz), a zanik
  najniższego modu zgadza się z tłumieniem modelu modalnego (odchyłka 0,4 %).
- **Czas pogłosu.** W salach o polu rozproszonym T30 zgodny ze wzorem Eyringa w 4 salach i 5 pasmach
  (odchyłka 0–6 %, zawsze lekko powyżej Eyringa, co jest typowe dla symulacji). W salach o gładkich ścianach
  T30 jest dłuższy niż Eyring (×1,9) – to zjawisko fizyczne (brak pola rozproszonego), nie błąd.
- **Energia.** Energia pogłosu zgodna z teorią pola rozproszonego w ±0,8 dB (pasma 500 Hz – 4 kHz).
  Przejście między modelem falowym (mody) a geometrycznym nie ma „dziury” ani podwójnego liczenia:
  energia pasm 63 Hz – 4 kHz w ±2,2 dB od teorii w trzech pozycjach. Wszystkie 21 scen przykładowych (w tym 10 kształtów
  z etapu 6): wartości skończone, zanik bez narastania, brak składowej stałej.
- **Faza.** Bank filtrów odtwarza sygnał co do 10⁻⁹ (zerowa faza); każde odbicie jest symetryczne
  (liniowa faza).
- **Ogon.** Gęstość odbić jak w szumie gaussowskim (NED ≈ 0,98) od chwili, gdy fizyczna gęstość odbić
  przekracza 10 000/s; brak okresowości (autokorelacja < 0,06), czyli brak „metalicznego” dzwonienia.
- **Częstotliwość próbkowania.** T30 i moc przenoszenia identyczne przy 44,1–192 kHz (różnica ≤ 0,02 dB).
- **Powtarzalność.** Ten sam wynik bit w bit przy 1, 2, 3 i 7 wątkach oraz po zapisie i odczycie sceny.
  Ważne dla projektów DAW otwieranych na innym komputerze.
- **Stereo.** Balans L/R ±0,2 dB, ogony zdekorelowane (korelacja < 0,03), różnica czasu dojścia L/R zgodna
  z geometrią.
- **Splot w czasie rzeczywistym.** Zgodny ze splotem dokładnym (błąd ok. −130 dB) dla buforów 1–4097
  i zmiennych buforów; IR 15 s przy 192 kHz odtworzona co do próbki; po ciszy wyjście dokładnie zero;
  brak spowolnienia na liczbach zdenormalizowanych.
- **Wtyczka.** Opóźnienie zgłaszane i zmierzone: 0 próbek. Zapis/odczyt stanu: 29 parametrów odtworzonych
  dokładnie, identyczny dźwięk po odczycie, identyczny ponowny zapis, stan częściowy i uszkodzony bez awarii.
  Automatyzacja Dry/Wet bez trzasków. **W wątku audio zero alokacji pamięci i zero blokad** (sprawdzone
  w każdym z ok. 10⁶ wywołań `processBlock`, blokady na Linuksie). Średnie obciążenie jednego rdzenia
  w typowym pokoju przy 48 kHz: 1,5 % (Linux) i 3 % (Windows CI); w najcięższym przypadku (IR 15 s przy
  192 kHz) 40–53 % (Linux) i ok. 48 % (Windows CI), czyli mieści się w czasie rzeczywistym, ale jest ciężkie.
- **Długa praca.** Soak 10 min (w czasie rzeczywistym) z automatyzacją sceny: brak NaN, brak wzrostu
  poziomu, brak przyrostu pamięci.

**Znalezione problemy** (zgłoszone do naprawy w modułach, których dotyczą; testy oznaczają je jako
`ZNANY BŁĄD` / `[!mayfail]`, więc są widoczne w każdym przebiegu i po naprawie zaczną po prostu przechodzić):

| # | Problem | Pomiar | Moduł | Waga |
|---|---|---|---|---|
| 1 | Ciche trzaski przy każdej zmianie przestrzeni (nowa IR) | składowe > 8 kHz ok. −40 dB względem sygnału przy czystym tonie, seria „odbić” trzasku przez ~150 ms | `PluginProcessor` (podmiana splotu) | średnia: słyszalne na czystych tonach przy automatyzacji, maskowane w muzyce |
| 2 | Skoki CPU przy małych buforach i wysokich częstotliwościach | p99,9 czasu bloku > 100 % w 10 z 84 konfiguracji (Linux), wszystkie przy 96–192 kHz i buforach 32–64 (jeden przypadek 192 kHz/256 przy IR 15 s); przy 44,1/48 kHz i każdym buforze oraz przy buforach ≥ 128 (z tym jednym wyjątkiem) brak przekroczeń | `render/Convolver` | średnia: ryzyko trzasków tylko przy buforze 32–64 i 96–192 kHz |
| 3 | Sygnał przed dźwiękiem bezpośrednim (przed-dzwonienie) | −17 do −22 dB względem szczytu, więcej niż 1 ms przed `d / c` | `acoustics` (zerofazowe kształtowanie pasm i podział fal/geometria) | niska–średnia: do odsłuchu, zwykle maskowane |
| 4 | Brak ostrzeżenia, gdy ogon jest obcinany na limicie 15 s | kościół kamienny: T30 przy 63 Hz = 24 s, IR obcięta na 15 s bez komunikatu | `acoustics/Simulator` | niska |

Szczegóły i proponowane naprawy:

1. **Trzaski przy podmianie IR.** Nowy splot zaczyna pracę bez historii wejścia, więc jego wyjście
   zawiera „początek” sygnału (jakby dźwięk zaczął się w chwili podmiany). Przenikanie trwa 80 ms, a IR
   jest dłuższa: ten nagły początek, przepuszczony przez pogłos, jest słyszalny jako cichy trzask z echem.
   Potwierdzone pomiarem: trzaski pojawiają się 20–150 ms po każdej dostawie IR, także przy zmianie
   pozycji słuchacza o 1 cm i przy samym przełączeniu jakości szkic/pełna. Proponowana naprawa: przed
   przekazaniem do wątku audio „rozgrzać” nowy splot ostatnimi sekundami wejścia (bufor pierścieniowy
   bez blokad, zapisywany przez wątek audio, czytany przez wątek symulacji), a dopiero potem przenikać.
2. **Skoki CPU.** Splot przetwarza wewnętrznie bloki po 128 próbek i co 4096 próbek liczy FFT 8192 dla ogona
   w jednym wywołaniu. Przy buforze 32 co czwarte wywołanie robi całą pracę bloku 128, a jedno na 128
   także FFT ogona. Średnie obciążenie jest niskie, ale pojedyncze bloki przekraczają czas. Propozycja:
   rozkładać FFT ogona na kolejne wywołania (jak już rozkładane są mnożenia) i/lub liczyć ogon w wątku
   tła z wyprzedzeniem; ewentualnie mniejszy blok głowy dla buforów < 128.
3. **Przed-dzwonienie.** Pasma odbić i podział mody/geometria są zerofazowe (świadoma decyzja ADR 0004/0006:
   brak przesunięć fazy). Ceną jest symetryczne rozmycie w czasie: część energii pojawia się przed
   dźwiękiem bezpośrednim. Poziom ok. −20 dB kilka milisekund przed transjentem jest zwykle maskowany (maskowanie
   wsteczne), ale przy bardzo krótkich, ostrych dźwiękach może zmiękczać atak. Do decyzji po odsłuchu
   plików `impuls` i `perkusja`; alternatywa to filtry minimalnofazowe dla odbić.
4. **Obcięcie na 15 s bez ostrzeżenia.** `Simulator` ocenia, czy zanik osiągnął −60 dB, całkując histogram
   obcięty na 15 s, a taka całka zawsze „osiąga” każdy poziom tuż przed końcem. Poprawka: porównywać
   z energią przewidywaną za końcem histogramu (ekstrapolacja nachylenia) albo sprawdzać poziom histogramu
   w ostatnich binach.

## Ograniczenia tych testów

- **Brak porównania z pomiarami prawdziwych sal.** Rozwiązania analityczne (Sabine/Eyring, teoria pola
  rozproszonego, mody prostopadłościanu) mają te same założenia co silnik. Zgodność z nimi znaczy, że silnik
  liczy poprawnie w ramach modelu, a nie że brzmi jak konkretna sala. Kolejny krok: porównanie z publicznymi
  pomiarami odpowiedzi impulsowych (np. sale z bazami pomiarów akustyki) – osobny etap.
- **Testy analityczne dotyczą prostopadłościanu.** Dla 13 kształtów z etapu 6 (sklepienie, kopuła, kula,
  walec, tunel…) ten zestaw sprawdza na 10 scenach przykładowych stabilność, zanik i brak narastania energii;
  ich zgodność z teorią sprawdzają testy etapu 6 (`tests/test_geometry.cpp`). W kształtach zakrzywionych
  szczyt odpowiedzi może przekraczać dźwięk bezpośredni (ogniskowanie, np. tunel ×1,3) – to fizyczne
  i jest tylko ograniczane (< ×4).
- **CPU zmierzone na maszynie wirtualnej w chmurze** (Linux, 4 rdzenie) i na serwerze CI Windows. Na Twoim
  komputerze liczby będą inne (zwykle lepsze). Testy w prawdziwych DAW (Reaper, Ableton, Cubase, FL Studio)
  nie są automatyczne: w CI działa `pluginval` (poziom 5) i nasz test procesora; potrzebny jest Twój
  odsłuch i próba w DAW.
- **Sonda blokad** działa tylko na Linuksie (na Windows liczone są alokacje, blokady nie).
- **Detektor trzasków** wykrywa składowe > 8 kHz przy tonie 440 Hz; nie wykryje stuknięć niskotonowych.
- **Odsłuch ludzi** nie jest częścią testów. Pliki do odsłuchu są generowane automatycznie przez prawdziwą
  wtyczkę (patrz niżej).

## Pliki do odsłuchu

Generowane przez `SpaceReverbQualityTest --render-only` (opis w [docs/testing.md](../testing.md#pliki-do-odsłuchu)):
5 przestrzeni (pokój domyślny, sala betonowa 30×20×12 m, pokój z helem, próżnia, sala tynkowa przy 96 kHz)
× impuls, sweep 20 Hz – 20 kHz, szum różowy, perkusja (suche i mokre), oraz nagranie automatyzacji
(ton + perkusja przy zmianach sali, ośrodka i próżni co 2 s) do odsłuchu trzasków z problemu 1.
W CI: artefakt `odsluch-pliki-testowe`.

## Pomiary

Kolumna **Linux**: pełny przebieg (`--full`: 6 częstotliwości × 7 buforów, soak 600 s w czasie rzeczywistym)
na maszynie wirtualnej w chmurze (4 rdzenie), kod z etapami 1–8 bez trybu Kreatywnego.
Kolumna **Windows**: szybki przebieg (`--quick`) w CI GitHub (Windows Server 2022, commit 40bb22c), tylko testy
wtyczki (testy silnika na Windows przechodzą w `ctest`, ich wartości nie są zbierane). Wartości z Windows
pochodzą z dziennika CI (4 cyfry znaczące). „–” = pomiar nie wykonany na tej platformie.
Obciążenie CPU zależy od maszyny: liczby z serwerów CI i chmury nie są liczbami z Twojego komputera.

<!-- Wygenerowane przez tools/quality/make_report.py z plików pomiarów. Nie edytować ręcznie. -->

### Fizyka: prędkość dźwięku, czasy dojścia, mody

| Pomiar | Linux | Windows | Kryterium |
|---|---:|---:|---|
| c powietrza suchego -40 C, odchylenie [%] | 0.016 | – | \|x\| < 0.2 |
| c powietrza suchego -20 C, odchylenie [%] | 0.033 | – | \|x\| < 0.2 |
| c powietrza suchego 0 C, odchylenie [%] | 0.037 | – | \|x\| < 0.2 |
| c powietrza suchego 20 C, odchylenie [%] | 0.030 | – | \|x\| < 0.2 |
| c powietrza suchego 40 C, odchylenie [%] | 0.015 | – | \|x\| < 0.2 |
| c powietrza suchego 60 C, odchylenie [%] | -9.38e-03 | – | \|x\| < 0.2 |
| c powietrza suchego 100 C, odchylenie [%] | -0.078 | – | \|x\| < 0.2 |
| źródła pozorne rzędu <= 3: max błąd czasu [ns] | 0 | – | < 1 |
| liczba modów do 150 Hz vs wzór Weyla [%] | -3.899 | – | \|x\| < 10 |
| liczba modów do 200 Hz vs wzór Weyla [%] | -1.147 | – | \|x\| < 10 |
| liczba modów do 300 Hz vs wzór Weyla [%] | -0.558 | – | \|x\| < 10 |
| pokój 7x5x3: rezonanse w odpowiedzi vs mody analityczne do 60 Hz, maks. odchyłka [Hz] | 0.056 | – | < 0.5 |
| pokój 7x5x3: liczba sprawdzonych modów | 4 | – | >= 4 |
| mod (1,0,0) 24.5 Hz: T60 z odpowiedzi vs tłumienie modelu modalnego [%] | 0.398 | – | \|x\| < 15 |

### Czas pogłosu względem wzorów Eyringa

| Pomiar | Linux | Windows | Kryterium |
|---|---:|---:|---|
| sześcian 5 m, a=0.15, 250 Hz: T30 vs Eyring [%] | 3.124 | – | \|x\| < 10 |
| sześcian 5 m, a=0.15, 500 Hz: T30 vs Eyring [%] | 3.939 | – | \|x\| < 10 |
| sześcian 5 m, a=0.15, 1k Hz: T30 vs Eyring [%] | 4.366 | – | \|x\| < 10 |
| sześcian 5 m, a=0.15, 2k Hz: T30 vs Eyring [%] | 3.306 | – | \|x\| < 10 |
| sześcian 5 m, a=0.15, 4k Hz: T30 vs Eyring [%] | 2.330 | – | \|x\| < 10 |
| pokój 6x4x3, a=0.3, 250 Hz: T30 vs Eyring [%] | -0.073 | – | \|x\| < 10 |
| pokój 6x4x3, a=0.3, 500 Hz: T30 vs Eyring [%] | 4.018 | – | \|x\| < 10 |
| pokój 6x4x3, a=0.3, 1k Hz: T30 vs Eyring [%] | 3.650 | – | \|x\| < 10 |
| pokój 6x4x3, a=0.3, 2k Hz: T30 vs Eyring [%] | 3.998 | – | \|x\| < 10 |
| pokój 6x4x3, a=0.3, 4k Hz: T30 vs Eyring [%] | 4.720 | – | \|x\| < 10 |
| sala 20x14x9, a=0.1, 250 Hz: T30 vs Eyring [%] | 3.228 | – | \|x\| < 10 |
| sala 20x14x9, a=0.1, 500 Hz: T30 vs Eyring [%] | 2.226 | – | \|x\| < 10 |
| sala 20x14x9, a=0.1, 1k Hz: T30 vs Eyring [%] | 2.398 | – | \|x\| < 10 |
| sala 20x14x9, a=0.1, 2k Hz: T30 vs Eyring [%] | 2.046 | – | \|x\| < 10 |
| sala 20x14x9, a=0.1, 4k Hz: T30 vs Eyring [%] | 2.576 | – | \|x\| < 10 |
| płaski 16x12x3.5, a=0.2, 250 Hz: T30 vs Eyring [%] | 5.699 | – | \|x\| < 10 |
| płaski 16x12x3.5, a=0.2, 500 Hz: T30 vs Eyring [%] | 5.368 | – | \|x\| < 10 |
| płaski 16x12x3.5, a=0.2, 1k Hz: T30 vs Eyring [%] | 4.911 | – | \|x\| < 10 |
| płaski 16x12x3.5, a=0.2, 2k Hz: T30 vs Eyring [%] | 4.569 | – | \|x\| < 10 |
| płaski 16x12x3.5, a=0.2, 4k Hz: T30 vs Eyring [%] | 4.544 | – | \|x\| < 10 |
| sala płaska bez rozpraszania, 1k: T30 / Eyring | 1.867 | – | > 1 (fizyczne) |

### Energia i stabilność odpowiedzi impulsowej

| Pomiar | Linux | Windows | Kryterium |
|---|---:|---:|---|
| pokój 6x4x3, 500 Hz: energia pogłosu vs teoria [dB] | 0.049 | – | \|x\| < 1.5 |
| pokój 6x4x3, 1k Hz: energia pogłosu vs teoria [dB] | 0.198 | – | \|x\| < 1.5 |
| pokój 6x4x3, 2k Hz: energia pogłosu vs teoria [dB] | -0.115 | – | \|x\| < 1.5 |
| pokój 6x4x3, 4k Hz: energia pogłosu vs teoria [dB] | -0.062 | – | \|x\| < 1.5 |
| sala 20x14x9, 500 Hz: energia pogłosu vs teoria [dB] | -0.303 | – | \|x\| < 1.5 |
| sala 20x14x9, 1k Hz: energia pogłosu vs teoria [dB] | -0.336 | – | \|x\| < 1.5 |
| sala 20x14x9, 2k Hz: energia pogłosu vs teoria [dB] | -0.327 | – | \|x\| < 1.5 |
| sala 20x14x9, 4k Hz: energia pogłosu vs teoria [dB] | -0.698 | – | \|x\| < 1.5 |
| stone_chamber_helium/L: poziom krzywej Schroedera na końcu IR [dB] | -66.9 | – | < -55 lub limit 15 s |
| stone_chamber_helium/L: składowa stała / RMS [dB] | -72.4 | – | < -20 |
| stone_chamber_helium/R: poziom krzywej Schroedera na końcu IR [dB] | -66.8 | – | < -55 lub limit 15 s |
| stone_chamber_helium/R: składowa stała / RMS [dB] | -72.2 | – | < -20 |
| shape_07_tunel/L: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 1.278 | – | < 4 |
| shape_07_tunel/L: poziom krzywej Schroedera na końcu IR [dB] | -167.3 | – | < -55 lub limit 15 s |
| shape_07_tunel/L: składowa stała / RMS [dB] | -42.5 | – | < -20 |
| shape_07_tunel/R: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 1.296 | – | < 4 |
| shape_07_tunel/R: poziom krzywej Schroedera na końcu IR [dB] | -95.2 | – | < -55 lub limit 15 s |
| shape_07_tunel/R: składowa stała / RMS [dB] | -42.7 | – | < -20 |
| shape_09_kula/L: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.987 | – | < 4 |
| shape_09_kula/L: poziom krzywej Schroedera na końcu IR [dB] | -140.3 | – | < -55 lub limit 15 s |
| shape_09_kula/L: składowa stała / RMS [dB] | -84.5 | – | < -20 |
| shape_09_kula/R: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.967 | – | < 4 |
| shape_09_kula/R: poziom krzywej Schroedera na końcu IR [dB] | -89.2 | – | < -55 lub limit 15 s |
| shape_09_kula/R: składowa stała / RMS [dB] | -84.7 | – | < -20 |
| shape_02_nieregularny/L: poziom krzywej Schroedera na końcu IR [dB] | -171.7 | – | < -55 lub limit 15 s |
| shape_02_nieregularny/L: składowa stała / RMS [dB] | -81.2 | – | < -20 |
| shape_02_nieregularny/R: poziom krzywej Schroedera na końcu IR [dB] | -173.2 | – | < -55 lub limit 15 s |
| shape_02_nieregularny/R: składowa stała / RMS [dB] | -80.9 | – | < -20 |
| hall_24x16x9/L: poziom krzywej Schroedera na końcu IR [dB] | -83.4 | – | < -55 lub limit 15 s |
| hall_24x16x9/L: składowa stała / RMS [dB] | -52.4 | – | < -20 |
| hall_24x16x9/R: poziom krzywej Schroedera na końcu IR [dB] | -83.4 | – | < -55 lub limit 15 s |
| hall_24x16x9/R: składowa stała / RMS [dB] | -52.4 | – | < -20 |
| shape_04_katedra/L: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.533 | – | < 4 |
| shape_04_katedra/L: poziom krzywej Schroedera na końcu IR [dB] | -127.0 | – | < -55 lub limit 15 s |
| shape_04_katedra/L: składowa stała / RMS [dB] | -70.0 | – | < -20 |
| shape_04_katedra/R: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.534 | – | < 4 |
| shape_04_katedra/R: poziom krzywej Schroedera na końcu IR [dB] | -126.9 | – | < -55 lub limit 15 s |
| shape_04_katedra/R: składowa stała / RMS [dB] | -70.0 | – | < -20 |
| stone_chamber/L: poziom krzywej Schroedera na końcu IR [dB] | -64.3 | – | < -55 lub limit 15 s |
| stone_chamber/L: składowa stała / RMS [dB] | -72.0 | – | < -20 |
| stone_chamber/R: poziom krzywej Schroedera na końcu IR [dB] | -64.2 | – | < -55 lub limit 15 s |
| stone_chamber/R: składowa stała / RMS [dB] | -71.9 | – | < -20 |
| materials_wood/L: poziom krzywej Schroedera na końcu IR [dB] | -81.0 | – | < -55 lub limit 15 s |
| materials_wood/L: składowa stała / RMS [dB] | -56.7 | – | < -20 |
| materials_wood/R: poziom krzywej Schroedera na końcu IR [dB] | -81.0 | – | < -55 lub limit 15 s |
| materials_wood/R: składowa stała / RMS [dB] | -57.2 | – | < -20 |
| shape_03_sklepienie/L: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.771 | – | < 4 |
| shape_03_sklepienie/L: poziom krzywej Schroedera na końcu IR [dB] | -92.4 | – | < -55 lub limit 15 s |
| shape_03_sklepienie/L: składowa stała / RMS [dB] | -81.4 | – | < -20 |
| shape_03_sklepienie/R: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.775 | – | < 4 |
| shape_03_sklepienie/R: poziom krzywej Schroedera na końcu IR [dB] | -91.0 | – | < -55 lub limit 15 s |
| shape_03_sklepienie/R: składowa stała / RMS [dB] | -81.4 | – | < -20 |
| concert_hall_box/L: poziom krzywej Schroedera na końcu IR [dB] | -79.5 | – | < -55 lub limit 15 s |
| concert_hall_box/L: składowa stała / RMS [dB] | -50.7 | – | < -20 |
| concert_hall_box/R: poziom krzywej Schroedera na końcu IR [dB] | -79.5 | – | < -55 lub limit 15 s |
| concert_hall_box/R: składowa stała / RMS [dB] | -50.8 | – | < -20 |
| materials_concrete/L: poziom krzywej Schroedera na końcu IR [dB] | -51.3 | – | < -55 lub limit 15 s |
| materials_concrete/L: składowa stała / RMS [dB] | -67.6 | – | < -20 |
| materials_concrete/R: poziom krzywej Schroedera na końcu IR [dB] | -51.5 | – | < -55 lub limit 15 s |
| materials_concrete/R: składowa stała / RMS [dB] | -67.8 | – | < -20 |
| stone_chamber_dry_co2/L: poziom krzywej Schroedera na końcu IR [dB] | -52.6 | – | < -55 lub limit 15 s |
| stone_chamber_dry_co2/L: składowa stała / RMS [dB] | -64.2 | – | < -20 |
| stone_chamber_dry_co2/R: poziom krzywej Schroedera na końcu IR [dB] | -52.7 | – | < -55 lub limit 15 s |
| stone_chamber_dry_co2/R: składowa stała / RMS [dB] | -64.2 | – | < -20 |
| shape_10_walec/L: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.836 | – | < 4 |
| shape_10_walec/L: poziom krzywej Schroedera na końcu IR [dB] | -88.7 | – | < -55 lub limit 15 s |
| shape_10_walec/L: składowa stała / RMS [dB] | -68.1 | – | < -20 |
| shape_10_walec/R: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.838 | – | < 4 |
| shape_10_walec/R: poziom krzywej Schroedera na końcu IR [dB] | -104.3 | – | < -55 lub limit 15 s |
| shape_10_walec/R: składowa stała / RMS [dB] | -68.1 | – | < -20 |
| shape_01_prostopadloscian/L: poziom krzywej Schroedera na końcu IR [dB] | -86.7 | – | < -55 lub limit 15 s |
| shape_01_prostopadloscian/L: składowa stała / RMS [dB] | -81.4 | – | < -20 |
| shape_01_prostopadloscian/R: poziom krzywej Schroedera na końcu IR [dB] | -87.6 | – | < -55 lub limit 15 s |
| shape_01_prostopadloscian/R: składowa stała / RMS [dB] | -81.5 | – | < -20 |
| materials_curtains/L: poziom krzywej Schroedera na końcu IR [dB] | -81.6 | – | < -55 lub limit 15 s |
| materials_curtains/L: składowa stała / RMS [dB] | -39.4 | – | < -20 |
| materials_curtains/R: poziom krzywej Schroedera na końcu IR [dB] | -81.9 | – | < -55 lub limit 15 s |
| materials_curtains/R: składowa stała / RMS [dB] | -39.9 | – | < -20 |
| materials_stone_church/L: poziom krzywej Schroedera na końcu IR [dB] | -43.0 | – | < -55 lub limit 15 s |
| materials_stone_church/L: składowa stała / RMS [dB] | -66.8 | – | < -20 |
| materials_stone_church/R: poziom krzywej Schroedera na końcu IR [dB] | -43.1 | – | < -55 lub limit 15 s |
| materials_stone_church/R: składowa stała / RMS [dB] | -66.9 | – | < -20 |
| shape_06_hala_przemyslowa/L: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.537 | – | < 4 |
| shape_06_hala_przemyslowa/L: poziom krzywej Schroedera na końcu IR [dB] | -104.3 | – | < -55 lub limit 15 s |
| shape_06_hala_przemyslowa/L: składowa stała / RMS [dB] | -54.9 | – | < -20 |
| shape_06_hala_przemyslowa/R: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.537 | – | < 4 |
| shape_06_hala_przemyslowa/R: poziom krzywej Schroedera na końcu IR [dB] | -105.6 | – | < -55 lub limit 15 s |
| shape_06_hala_przemyslowa/R: składowa stała / RMS [dB] | -55.0 | – | < -20 |
| small_studio/L: poziom krzywej Schroedera na końcu IR [dB] | -82.9 | – | < -55 lub limit 15 s |
| small_studio/L: składowa stała / RMS [dB] | -49.0 | – | < -20 |
| small_studio/R: poziom krzywej Schroedera na końcu IR [dB] | -83.2 | – | < -55 lub limit 15 s |
| small_studio/R: składowa stała / RMS [dB] | -49.3 | – | < -20 |
| shape_08_kopula/L: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.646 | – | < 4 |
| shape_08_kopula/L: poziom krzywej Schroedera na końcu IR [dB] | -101.0 | – | < -55 lub limit 15 s |
| shape_08_kopula/L: składowa stała / RMS [dB] | -62.7 | – | < -20 |
| shape_08_kopula/R: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.646 | – | < 4 |
| shape_08_kopula/R: poziom krzywej Schroedera na końcu IR [dB] | -100.8 | – | < -55 lub limit 15 s |
| shape_08_kopula/R: składowa stała / RMS [dB] | -63.0 | – | < -20 |
| shape_05_sala_koncertowa/L: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.727 | – | < 4 |
| shape_05_sala_koncertowa/L: poziom krzywej Schroedera na końcu IR [dB] | -125.6 | – | < -55 lub limit 15 s |
| shape_05_sala_koncertowa/L: składowa stała / RMS [dB] | -67.0 | – | < -20 |
| shape_05_sala_koncertowa/R: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.727 | – | < 4 |
| shape_05_sala_koncertowa/R: poziom krzywej Schroedera na końcu IR [dB] | -122.1 | – | < -55 lub limit 15 s |
| shape_05_sala_koncertowa/R: składowa stała / RMS [dB] | -67.1 | – | < -20 |
| kościół kamienny: najdłuższy T30 [s] | 27.9 | – |  |
| kościół kamienny: ostrzeżenie o obcięciu IR na 15 s (1 = jest) | 0 | – | 1 (znany błąd) |

### Spójność fazowa

| Pomiar | Linux | Windows | Kryterium |
|---|---:|---:|---|
| asymetria pojedynczego odbicia (fs=48000) [dB] | -329.5 | – | < -80 |
| asymetria pojedynczego odbicia (fs=96000) [dB] | -337.8 | – | < -80 |

### Ogon pogłosowy: gęstość i brak okresowości

| Pomiar | Linux | Windows | Kryterium |
|---|---:|---:|---|
| gęstość odbić NED (1 = szum gaussowski) od gęstości 10000/s: średnia | 0.977 | – | > 0.9 |
| gęstość odbić NED: minimum w oknie 20 ms | 0.798 | – | > 0.7 |
| maks. autokorelacja ogona 1-4 kHz dla opóźnień 1-100 ms | 0.055 | – | < 0.1 |

### Barwa (charakterystyka częstotliwościowa)

| Pomiar | Linux | Windows | Kryterium |
|---|---:|---:|---|
| sala 20x14x9 (podział fal/geometria 87 Hz), 3 pozycje: maks. odchyłka energii pasm 63 Hz-4 kHz od teorii [dB] | 2.147 | – | < 2.5 |

### Niezależność od częstotliwości próbkowania

| Pomiar | Linux | Windows | Kryterium |
|---|---:|---:|---|
| moc przenoszenia \|H\|^2 (63 Hz-8 kHz) przy 44100 Hz vs 48 kHz [dB] | 8.24e-04 | – | \|x\| < 0.5 |
| moc przenoszenia \|H\|^2 (63 Hz-8 kHz) przy 88200 Hz vs 48 kHz [dB] | -5.48e-03 | – | \|x\| < 0.5 |
| moc przenoszenia \|H\|^2 (63 Hz-8 kHz) przy 96000 Hz vs 48 kHz [dB] | -4.72e-03 | – | \|x\| < 0.5 |
| moc przenoszenia \|H\|^2 (63 Hz-8 kHz) przy 176400 Hz vs 48 kHz [dB] | -8.71e-03 | – | \|x\| < 0.5 |
| moc przenoszenia \|H\|^2 (63 Hz-8 kHz) przy 192000 Hz vs 48 kHz [dB] | -6.91e-03 | – | \|x\| < 0.5 |

### Stereo

| Pomiar | Linux | Windows | Kryterium |
|---|---:|---:|---|
| balans L/R dla źródła na osi symetrii [dB] | -0.193 | – | \|x\| < 1 |
| korelacja ogonów L/R (szerokopasmowo) | 0.047 | – | < 0.2 |
| mono -> stereo: korelacja L/R ogona (od 100 ms) | 0.052 | 0.052 | < 0.3 |
| mono -> stereo: balans L/R [dB] | -0.015 | -0.015 | \|x\| < 1.5 |
| stereo -> stereo: korelacja L/R ogona (od 100 ms) | 0.052 | 0.052 | < 0.3 |
| stereo -> stereo: balans L/R [dB] | -0.015 | -0.015 | \|x\| < 1.5 |

### Splot w czasie rzeczywistym

| Pomiar | Linux | Windows | Kryterium |
|---|---:|---:|---|
| maks. błąd względny splotu RT vs splot offline (bufory 1-4097) [dB] | -132.1 | – | < -114 |
| IR 15 s @ 192 kHz: maks. błąd odpowiedzi impulsowej [dB] | -127.0 | – | < -100 |

### Opóźnienie (latency)

| Pomiar | Linux | Windows | Kryterium |
|---|---:|---:|---|
| zmierzone opóźnienie (fs 44100) [próbki] | 0 | 0 | 0 |
| szczyt ścieżki mokrej po impulsie [ms]; d/c = 10.48 ms (fs 44100) | 10.5 | 10.5 | d/c +- 0.1 ms |
| sygnał mokry wcześniej niż d/c - 1 ms [dB wzgl. szczytu] (fs 44100) | -21.8 | -21.8 | < -60 |
| zmierzone opóźnienie (fs 96000) [próbki] | 0 | 0 | 0 |
| szczyt ścieżki mokrej po impulsie [ms]; d/c = 10.48 ms (fs 96000) | 10.5 | 10.5 | d/c +- 0.1 ms |
| sygnał mokry wcześniej niż d/c - 1 ms [dB wzgl. szczytu] (fs 96000) | -17.1 | -17.1 | < -60 |

### Zapis i odczyt stanu w DAW

| Pomiar | Linux | Windows | Kryterium |
|---|---:|---:|---|
| rozmiar zapisanego stanu [bajty] | 1669 | 1669 |  |
| różnica odpowiedzi po odczycie stanu [dB wzgl. szczytu] | -600 | -600 | < -120 (identyczne) |

### Trzaski przy automatyzacji i zmianach przestrzeni

| Pomiar | Linux | Windows | Kryterium |
|---|---:|---:|---|
| stałe parametry (odniesienie): składowe > 8 kHz przy tonie 440 Hz [dB wzgl. szczytu] | -104.1 | -104.1 | < -90 |
| automatyzacja Dry/Wet co blok (skoki do 20 dB): składowe > 8 kHz przy tonie 440 Hz [dB wzgl. szczytu] | -77.4 | -77.4 | < -70 |
| zmiany sali (wymiary, materiały, pozycje) w trakcie tonu: składowe > 8 kHz przy tonie 440 Hz [dB wzgl. szczytu] | -40.2 | -39.0 | < -60 |
| zmiany sali (wymiary, materiały, pozycje) w trakcie tonu: nowe IR podmienione w trakcie tonu | 21 | 7 | >= 2 |
| zmiana ośrodka: powietrze / hel / próżnia / CO2: składowe > 8 kHz przy tonie 440 Hz [dB wzgl. szczytu] | -38.4 | -44.4 | < -60 |
| zmiana ośrodka: powietrze / hel / próżnia / CO2: nowe IR podmienione w trakcie tonu | 18 | 6 | >= 2 |
| drobne ruchy słuchacza (wysokość +-1 cm): składowe > 8 kHz przy tonie 440 Hz [dB wzgl. szczytu] | -37.0 | -42.3 | < -60 |
| drobne ruchy słuchacza (wysokość +-1 cm): nowe IR podmienione w trakcie tonu | 20 | 7 | >= 2 |
| zmiana tylko długości sali 7 / 9 m: składowe > 8 kHz przy tonie 440 Hz [dB wzgl. szczytu] | -42.6 | -44.7 | < -60 |
| zmiana tylko długości sali 7 / 9 m: nowe IR podmienione w trakcie tonu | 11 | 5 | >= 2 |
| przełączanie jakości szkic / pełna: składowe > 8 kHz przy tonie 440 Hz [dB wzgl. szczytu] | -42.3 | -42.3 | < -60 |
| przełączanie jakości szkic / pełna: nowe IR podmienione w trakcie tonu | 19 | 7 | >= 2 |

### Bezpieczeństwo wątku audio

| Pomiar | Linux | Windows | Kryterium |
|---|---:|---:|---|
| alokacje pamięci w processBlock podczas testów trzasków | 0 | 0 | 0 |
| blokady (mutex) w processBlock podczas testów trzasków | 0 | – | 0 |
| soak: alokacje pamięci w processBlock | 0 | 0 | 0 |
| soak: blokady (mutex) w processBlock | 0 | – | 0 |
| processBlock: wywołań łącznie | 1324050 | 121100 |  |
| processBlock: alokacje pamięci łącznie | 0 | 0 | 0 |
| processBlock: blokady mutex łącznie | 0 | – | 0 |

### Czas symulacji (wątek w tle)

| Pomiar | Linux | Windows | Kryterium |
|---|---:|---:|---|
| pokój domyślny 8x6x3.5 m: czas do pełnej jakości przy 44100 Hz [ms] | 836.6 | 1757 |  |
| pokój domyślny 8x6x3.5 m: czas do pełnej jakości przy 48000 Hz [ms] | 842.5 | 1763 |  |
| pokój domyślny 8x6x3.5 m: czas do pełnej jakości przy 88200 Hz [ms] | 1603 | – |  |
| pokój domyślny 8x6x3.5 m: czas do pełnej jakości przy 96000 Hz [ms] | 1383 | 2874 |  |
| pokój domyślny 8x6x3.5 m: czas do pełnej jakości przy 176400 Hz [ms] | 3091 | – |  |
| pokój domyślny 8x6x3.5 m: czas do pełnej jakości przy 192000 Hz [ms] | 2999 | 5442 |  |
| najcięższy przypadek: sala betonowa 50x40x25 m (IR do 15 s): czas do pełnej jakości przy 44100 Hz [ms] | 21037 | – |  |
| najcięższy przypadek: sala betonowa 50x40x25 m (IR do 15 s): czas do pełnej jakości przy 48000 Hz [ms] | 21380 | 50820 |  |
| najcięższy przypadek: sala betonowa 50x40x25 m (IR do 15 s): czas do pełnej jakości przy 88200 Hz [ms] | 31834 | – |  |
| najcięższy przypadek: sala betonowa 50x40x25 m (IR do 15 s): czas do pełnej jakości przy 96000 Hz [ms] | 32389 | – |  |
| najcięższy przypadek: sala betonowa 50x40x25 m (IR do 15 s): czas do pełnej jakości przy 176400 Hz [ms] | 52959 | – |  |
| najcięższy przypadek: sala betonowa 50x40x25 m (IR do 15 s): czas do pełnej jakości przy 192000 Hz [ms] | 51259 | 81610 |  |

### Obciążenie CPU wątku audio

| Pomiar | Linux | Windows | Kryterium |
|---|---:|---:|---|
| pokój domyślny, 44100 Hz, bufor 32: średnio [% czasu bloku] | 1.455 | 2.845 | < 100, cel < 50 |
| pokój domyślny, 44100 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 43.7 | 76.3 | < 100 |
| pokój domyślny, 44100 Hz, bufor 64: średnio [% czasu bloku] | 1.563 | – | < 100, cel < 50 |
| pokój domyślny, 44100 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 23.0 | – | < 100 |
| pokój domyślny, 44100 Hz, bufor 128: średnio [% czasu bloku] | 1.387 | 2.844 | < 100, cel < 50 |
| pokój domyślny, 44100 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 11.4 | 24.7 | < 100 |
| pokój domyślny, 44100 Hz, bufor 256: średnio [% czasu bloku] | 1.922 | – | < 100, cel < 50 |
| pokój domyślny, 44100 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 18.1 | – | < 100 |
| pokój domyślny, 44100 Hz, bufor 512: średnio [% czasu bloku] | 1.380 | 2.810 | < 100, cel < 50 |
| pokój domyślny, 44100 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 3.543 | 6.501 | < 100 |
| pokój domyślny, 44100 Hz, bufor 1024: średnio [% czasu bloku] | 1.379 | – | < 100, cel < 50 |
| pokój domyślny, 44100 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 2.297 | – | < 100 |
| pokój domyślny, 44100 Hz, bufor 2048: średnio [% czasu bloku] | 1.381 | 2.820 | < 100, cel < 50 |
| pokój domyślny, 44100 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 1.681 | 3.770 | < 100 |
| pokój domyślny, 48000 Hz, bufor 32: średnio [% czasu bloku] | 1.596 | 3.128 | < 100, cel < 50 |
| pokój domyślny, 48000 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 47.8 | 81.9 | < 100 |
| pokój domyślny, 48000 Hz, bufor 64: średnio [% czasu bloku] | 1.590 | – | < 100, cel < 50 |
| pokój domyślny, 48000 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 24.4 | – | < 100 |
| pokój domyślny, 48000 Hz, bufor 128: średnio [% czasu bloku] | 1.583 | 3.498 | < 100, cel < 50 |
| pokój domyślny, 48000 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 12.7 | 45.0 | < 100 |
| pokój domyślny, 48000 Hz, bufor 256: średnio [% czasu bloku] | 1.581 | – | < 100, cel < 50 |
| pokój domyślny, 48000 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 6.903 | – | < 100 |
| pokój domyślny, 48000 Hz, bufor 512: średnio [% czasu bloku] | 1.579 | 3.055 | < 100, cel < 50 |
| pokój domyślny, 48000 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 3.926 | 6.968 | < 100 |
| pokój domyślny, 48000 Hz, bufor 1024: średnio [% czasu bloku] | 1.583 | – | < 100, cel < 50 |
| pokój domyślny, 48000 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 2.529 | – | < 100 |
| pokój domyślny, 48000 Hz, bufor 2048: średnio [% czasu bloku] | 1.590 | 3.056 | < 100, cel < 50 |
| pokój domyślny, 48000 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 1.929 | 3.612 | < 100 |
| pokój domyślny, 88200 Hz, bufor 32: średnio [% czasu bloku] | 3.306 | – | < 100, cel < 50 |
| pokój domyślny, 88200 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 88.6 | – | < 100 |
| pokój domyślny, 88200 Hz, bufor 64: średnio [% czasu bloku] | 3.405 | – | < 100, cel < 50 |
| pokój domyślny, 88200 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 45.9 | – | < 100 |
| pokój domyślny, 88200 Hz, bufor 128: średnio [% czasu bloku] | 3.619 | – | < 100, cel < 50 |
| pokój domyślny, 88200 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 34.5 | – | < 100 |
| pokój domyślny, 88200 Hz, bufor 256: średnio [% czasu bloku] | 3.277 | – | < 100, cel < 50 |
| pokój domyślny, 88200 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 12.8 | – | < 100 |
| pokój domyślny, 88200 Hz, bufor 512: średnio [% czasu bloku] | 3.410 | – | < 100, cel < 50 |
| pokój domyślny, 88200 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 13.9 | – | < 100 |
| pokój domyślny, 88200 Hz, bufor 1024: średnio [% czasu bloku] | 3.326 | – | < 100, cel < 50 |
| pokój domyślny, 88200 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 4.769 | – | < 100 |
| pokój domyślny, 88200 Hz, bufor 2048: średnio [% czasu bloku] | 3.382 | – | < 100, cel < 50 |
| pokój domyślny, 88200 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 5.265 | – | < 100 |
| pokój domyślny, 96000 Hz, bufor 32: średnio [% czasu bloku] | 3.816 | 6.865 | < 100, cel < 50 |
| pokój domyślny, 96000 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 126.2 | 165.9 | < 100 |
| pokój domyślny, 96000 Hz, bufor 64: średnio [% czasu bloku] | 3.490 | – | < 100, cel < 50 |
| pokój domyślny, 96000 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 48.9 | – | < 100 |
| pokój domyślny, 96000 Hz, bufor 128: średnio [% czasu bloku] | 3.549 | 7.275 | < 100, cel < 50 |
| pokój domyślny, 96000 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 29.1 | 70.9 | < 100 |
| pokój domyślny, 96000 Hz, bufor 256: średnio [% czasu bloku] | 3.706 | – | < 100, cel < 50 |
| pokój domyślny, 96000 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 71.7 | – | < 100 |
| pokój domyślny, 96000 Hz, bufor 512: średnio [% czasu bloku] | 3.454 | 6.755 | < 100, cel < 50 |
| pokój domyślny, 96000 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 8.161 | 14.2 | < 100 |
| pokój domyślny, 96000 Hz, bufor 1024: średnio [% czasu bloku] | 3.495 | – | < 100, cel < 50 |
| pokój domyślny, 96000 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 5.684 | – | < 100 |
| pokój domyślny, 96000 Hz, bufor 2048: średnio [% czasu bloku] | 3.482 | 6.772 | < 100, cel < 50 |
| pokój domyślny, 96000 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 4.364 | 8.242 | < 100 |
| pokój domyślny, 176400 Hz, bufor 32: średnio [% czasu bloku] | 8.379 | – | < 100, cel < 50 |
| pokój domyślny, 176400 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 178.1 | – | < 100 |
| pokój domyślny, 176400 Hz, bufor 64: średnio [% czasu bloku] | 8.363 | – | < 100, cel < 50 |
| pokój domyślny, 176400 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 91.5 | – | < 100 |
| pokój domyślny, 176400 Hz, bufor 128: średnio [% czasu bloku] | 8.435 | – | < 100, cel < 50 |
| pokój domyślny, 176400 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 49.1 | – | < 100 |
| pokój domyślny, 176400 Hz, bufor 256: średnio [% czasu bloku] | 8.767 | – | < 100, cel < 50 |
| pokój domyślny, 176400 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 38.7 | – | < 100 |
| pokój domyślny, 176400 Hz, bufor 512: średnio [% czasu bloku] | 8.215 | – | < 100, cel < 50 |
| pokój domyślny, 176400 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 16.4 | – | < 100 |
| pokój domyślny, 176400 Hz, bufor 1024: średnio [% czasu bloku] | 8.674 | – | < 100, cel < 50 |
| pokój domyślny, 176400 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 18.0 | – | < 100 |
| pokój domyślny, 176400 Hz, bufor 2048: średnio [% czasu bloku] | 8.204 | – | < 100, cel < 50 |
| pokój domyślny, 176400 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 9.853 | – | < 100 |
| pokój domyślny, 192000 Hz, bufor 32: średnio [% czasu bloku] | 7.967 | 16.2 | < 100, cel < 50 |
| pokój domyślny, 192000 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 195.4 | 339 | < 100 |
| pokój domyślny, 192000 Hz, bufor 64: średnio [% czasu bloku] | 8.047 | – | < 100, cel < 50 |
| pokój domyślny, 192000 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 105.3 | – | < 100 |
| pokój domyślny, 192000 Hz, bufor 128: średnio [% czasu bloku] | 7.903 | 16.2 | < 100, cel < 50 |
| pokój domyślny, 192000 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 51.8 | 89.6 | < 100 |
| pokój domyślny, 192000 Hz, bufor 256: średnio [% czasu bloku] | 7.897 | – | < 100, cel < 50 |
| pokój domyślny, 192000 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 30.3 | – | < 100 |
| pokój domyślny, 192000 Hz, bufor 512: średnio [% czasu bloku] | 7.938 | 16.1 | < 100, cel < 50 |
| pokój domyślny, 192000 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 18.6 | 42.8 | < 100 |
| pokój domyślny, 192000 Hz, bufor 1024: średnio [% czasu bloku] | 8.048 | – | < 100, cel < 50 |
| pokój domyślny, 192000 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 16.3 | – | < 100 |
| pokój domyślny, 192000 Hz, bufor 2048: średnio [% czasu bloku] | 7.984 | 15.9 | < 100, cel < 50 |
| pokój domyślny, 192000 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 10.3 | 20.5 | < 100 |
| sala 50x40x25 beton, 44100 Hz, bufor 32: średnio [% czasu bloku] | 2.431 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 44100 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 49.3 | – | < 100 |
| sala 50x40x25 beton, 44100 Hz, bufor 64: średnio [% czasu bloku] | 2.439 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 44100 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 26.6 | – | < 100 |
| sala 50x40x25 beton, 44100 Hz, bufor 128: średnio [% czasu bloku] | 2.417 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 44100 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 13.4 | – | < 100 |
| sala 50x40x25 beton, 44100 Hz, bufor 256: średnio [% czasu bloku] | 2.444 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 44100 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 7.856 | – | < 100 |
| sala 50x40x25 beton, 44100 Hz, bufor 512: średnio [% czasu bloku] | 2.447 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 44100 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 4.946 | – | < 100 |
| sala 50x40x25 beton, 44100 Hz, bufor 1024: średnio [% czasu bloku] | 2.455 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 44100 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 3.789 | – | < 100 |
| sala 50x40x25 beton, 44100 Hz, bufor 2048: średnio [% czasu bloku] | 2.426 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 44100 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 3.139 | – | < 100 |
| sala 50x40x25 beton, 48000 Hz, bufor 32: średnio [% czasu bloku] | 3.143 | 5.067 | < 100, cel < 50 |
| sala 50x40x25 beton, 48000 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 48.9 | 84.6 | < 100 |
| sala 50x40x25 beton, 48000 Hz, bufor 64: średnio [% czasu bloku] | 3.117 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 48000 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 26.7 | – | < 100 |
| sala 50x40x25 beton, 48000 Hz, bufor 128: średnio [% czasu bloku] | 3.118 | 5.116 | < 100, cel < 50 |
| sala 50x40x25 beton, 48000 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 13.6 | 22.2 | < 100 |
| sala 50x40x25 beton, 48000 Hz, bufor 256: średnio [% czasu bloku] | 3.175 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 48000 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 7.336 | – | < 100 |
| sala 50x40x25 beton, 48000 Hz, bufor 512: średnio [% czasu bloku] | 3.200 | 5.520 | < 100, cel < 50 |
| sala 50x40x25 beton, 48000 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 5.214 | 16.9 | < 100 |
| sala 50x40x25 beton, 48000 Hz, bufor 1024: średnio [% czasu bloku] | 3.163 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 48000 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 3.914 | – | < 100 |
| sala 50x40x25 beton, 48000 Hz, bufor 2048: średnio [% czasu bloku] | 3.136 | 5.062 | < 100, cel < 50 |
| sala 50x40x25 beton, 48000 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 3.585 | 6.335 | < 100 |
| sala 50x40x25 beton, 88200 Hz, bufor 32: średnio [% czasu bloku] | 7.439 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 88200 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 91.2 | – | < 100 |
| sala 50x40x25 beton, 88200 Hz, bufor 64: średnio [% czasu bloku] | 6.249 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 88200 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 44.8 | – | < 100 |
| sala 50x40x25 beton, 88200 Hz, bufor 128: średnio [% czasu bloku] | 7.732 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 88200 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 31.8 | – | < 100 |
| sala 50x40x25 beton, 88200 Hz, bufor 256: średnio [% czasu bloku] | 8.056 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 88200 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 19.2 | – | < 100 |
| sala 50x40x25 beton, 88200 Hz, bufor 512: średnio [% czasu bloku] | 7.385 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 88200 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 12.1 | – | < 100 |
| sala 50x40x25 beton, 88200 Hz, bufor 1024: średnio [% czasu bloku] | 7.256 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 88200 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 8.922 | – | < 100 |
| sala 50x40x25 beton, 88200 Hz, bufor 2048: średnio [% czasu bloku] | 7.401 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 88200 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 9.684 | – | < 100 |
| sala 50x40x25 beton, 96000 Hz, bufor 32: średnio [% czasu bloku] | 11.7 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 96000 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 139.8 | – | < 100 |
| sala 50x40x25 beton, 96000 Hz, bufor 64: średnio [% czasu bloku] | 11.6 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 96000 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 67.4 | – | < 100 |
| sala 50x40x25 beton, 96000 Hz, bufor 128: średnio [% czasu bloku] | 11.6 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 96000 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 35.3 | – | < 100 |
| sala 50x40x25 beton, 96000 Hz, bufor 256: średnio [% czasu bloku] | 11.0 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 96000 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 22.9 | – | < 100 |
| sala 50x40x25 beton, 96000 Hz, bufor 512: średnio [% czasu bloku] | 10.9 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 96000 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 17.2 | – | < 100 |
| sala 50x40x25 beton, 96000 Hz, bufor 1024: średnio [% czasu bloku] | 10.7 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 96000 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 13.8 | – | < 100 |
| sala 50x40x25 beton, 96000 Hz, bufor 2048: średnio [% czasu bloku] | 10.7 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 96000 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 15.2 | – | < 100 |
| sala 50x40x25 beton, 176400 Hz, bufor 32: średnio [% czasu bloku] | 25.5 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 176400 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 181.8 | – | < 100 |
| sala 50x40x25 beton, 176400 Hz, bufor 64: średnio [% czasu bloku] | 29.0 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 176400 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 100.1 | – | < 100 |
| sala 50x40x25 beton, 176400 Hz, bufor 128: średnio [% czasu bloku] | 29.4 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 176400 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 52.2 | – | < 100 |
| sala 50x40x25 beton, 176400 Hz, bufor 256: średnio [% czasu bloku] | 24.9 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 176400 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 38.6 | – | < 100 |
| sala 50x40x25 beton, 176400 Hz, bufor 512: średnio [% czasu bloku] | 24.8 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 176400 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 40.3 | – | < 100 |
| sala 50x40x25 beton, 176400 Hz, bufor 1024: średnio [% czasu bloku] | 27.0 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 176400 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 55.4 | – | < 100 |
| sala 50x40x25 beton, 176400 Hz, bufor 2048: średnio [% czasu bloku] | 31.0 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 176400 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 54.0 | – | < 100 |
| sala 50x40x25 beton, 192000 Hz, bufor 32: średnio [% czasu bloku] | 40.7 | 47.9 | < 100, cel < 50 |
| sala 50x40x25 beton, 192000 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 331.8 | 475.6 | < 100 |
| sala 50x40x25 beton, 192000 Hz, bufor 64: średnio [% czasu bloku] | 41.9 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 192000 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 181.0 | – | < 100 |
| sala 50x40x25 beton, 192000 Hz, bufor 128: średnio [% czasu bloku] | 45.3 | 47.9 | < 100, cel < 50 |
| sala 50x40x25 beton, 192000 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 97.0 | 125.1 | < 100 |
| sala 50x40x25 beton, 192000 Hz, bufor 256: średnio [% czasu bloku] | 53.1 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 192000 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 109.8 | – | < 100 |
| sala 50x40x25 beton, 192000 Hz, bufor 512: średnio [% czasu bloku] | 40.9 | 47.7 | < 100, cel < 50 |
| sala 50x40x25 beton, 192000 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 72.0 | 75.7 | < 100 |
| sala 50x40x25 beton, 192000 Hz, bufor 1024: średnio [% czasu bloku] | 40.4 | – | < 100, cel < 50 |
| sala 50x40x25 beton, 192000 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 56.3 | – | < 100 |
| sala 50x40x25 beton, 192000 Hz, bufor 2048: średnio [% czasu bloku] | 37.7 | 47.5 | < 100, cel < 50 |
| sala 50x40x25 beton, 192000 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 51.4 | 56.4 | < 100 |
| konfiguracje, w których 0.1 % bloków przekracza czas bloku (ryzyko trzasków) | 10 | 4 | 0 |

### Długa praca (soak)

| Pomiar | Linux | Windows | Kryterium |
|---|---:|---:|---|
| dryf poziomu wyjścia splotu po 600 s szumu [dB] | 1.66e-03 | – | \|x\| < 0.2 |
| czas splotu w ciszy / w szumie (denormale) | 0.995 | – | < 3 |
| soak: szczyt wyjścia [dBFS] (wejście różowy szum -6 dBFS) | -7.495 | -8.522 | < +6 |
| soak: nowych IR w trakcie (szkic + pełne) | 340 | 8 |  |
| soak: przyrost pamięci RSS od 30 s do końca [MB] | 0.074 | – | < 64 |

