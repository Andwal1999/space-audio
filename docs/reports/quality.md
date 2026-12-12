# Raport jakości i wydajności SPACE REVERB (etap 10)

Data: 2026-12-12. Stan kodu: gałąź `main` po etapach 1–8 i po poprawkach czasu rzeczywistego z PR #10
(podmiana IR bez trzasków, splot bez skoków CPU, ostrzeżenie o obcięciu na 15 s).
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
- **Stereo.** Balans L/R ±0,2 dB, ogony zdekorelowane (korelacja < 0,06), różnica czasu dojścia L/R zgodna
  z geometrią.
- **Splot w czasie rzeczywistym.** Zgodny ze splotem dokładnym (błąd ok. −130 dB) dla buforów 1–4097
  i zmiennych buforów; IR 15 s przy 192 kHz odtworzona co do próbki; po ciszy wyjście dokładnie zero;
  brak spowolnienia na liczbach zdenormalizowanych.
- **Wtyczka.** Opóźnienie zgłaszane i zmierzone: 0 próbek. Zapis/odczyt stanu: 46 parametrów odtworzonych
  dokładnie, identyczny dźwięk po odczycie, identyczny ponowny zapis, stan częściowy i uszkodzony bez awarii.
  Automatyzacja Dry/Wet bez trzasków. **Zmiany przestrzeni w trakcie grania bez trzasków:** przy zmianach
  wymiarów, materiałów, ośrodka (także próżni), pozycji słuchacza o 1 cm i jakości szkic/pełna składowe
  trzasku > 8 kHz leżą na poziomie −91 do −95 dB względem sygnału (przed PR #10: ok. −40 dB). **W wątku audio zero alokacji pamięci i zero blokad** (sprawdzone
  w każdym z ok. 10⁶ wywołań `processBlock`, blokady na Linuksie). Średnie obciążenie jednego rdzenia
  przy 48 kHz: ok. 2,6 % w typowym pokoju i w sali z IR 15 s, przy każdym buforze 32–2048. Najcięższy przypadek
  (IR 15 s przy 176,4/192 kHz, bufor 32): średnio 17 % (przed PR #10: 53 %). **W żadnej z 84 konfiguracji
  (6 częstotliwości × 7 buforów × 2 sale) najgorszy 1 blok na 1000 nie przekracza czasu bloku**
  (maksimum 85 % przy 176,4 kHz/32; przed PR #10: przekroczenia w 10 konfiguracjach). Koszt jest teraz
  równy w każdym wywołaniu, więc średnia w małym pokoju jest nieco wyższa niż przed PR #10 (2,6 % zamiast 1,5 %),
  ale znikły skoki.
- **Długa praca.** Soak 10 min (w czasie rzeczywistym) z automatyzacją sceny: brak NaN, brak wzrostu
  poziomu (340 podmian IR w trakcie). Przyrost pamięci 5,3 MB w 10 min (przed PR #10: 0,07 MB) – w granicy
  testu (< 64 MB), zużyte zestawy IR są zwalniane; do obserwacji przy wielogodzinnej pracy.

**Znalezione problemy.** Testy etapu 10 znalazły cztery problemy. Trzy zostały naprawione w PR #10
i ich testy są teraz zwykłymi testami regresji (błąd = test nie przechodzi). Jeden pozostaje otwarty
i jest oznaczony w testach jako `ZNANY BŁĄD`, więc widać go w każdym przebiegu.

| # | Problem | Przed PR #10 | Teraz | Stan |
|---|---|---|---|---|
| 1 | Ciche trzaski przy każdej zmianie przestrzeni (nowa IR) | ok. −40 dB względem sygnału (składowe > 8 kHz przy czystym tonie) | −91 do −95 dB | **naprawione** (nowy splot jest „rozgrzewany” ostatnim wejściem przed przenikaniem, ADR 0008) |
| 2 | Skoki CPU przy małych buforach i wysokich częstotliwościach | p99,9 > 100 % czasu bloku w 10 z 84 konfiguracji | 0 z 84, maks. 85 % | **naprawione** (praca splotu rozłożona równo co 32 próbki) |
| 3 | Sygnał przed dźwiękiem bezpośrednim (przed-dzwonienie) | −17 do −22 dB względem szczytu, > 1 ms przed `d / c` | bez zmian: −21,8 dB (44,1 kHz), −17,1 dB (96 kHz) | **otwarte** – do decyzji po odsłuchu |
| 4 | Brak ostrzeżenia, gdy ogon jest obcinany na limicie 15 s | kościół kamienny (T30 przy 63 Hz ok. 24 s) bez komunikatu | ostrzeżenie jest wyświetlane | **naprawione** |

O problemie 3: pasma odbić i podział mody/geometria są zerofazowe (świadoma decyzja ADR 0004/0006: brak
przesunięć fazy). Ceną jest symetryczne rozmycie w czasie: część energii pojawia się przed dźwiękiem
bezpośrednim. Poziom ok. −20 dB kilka milisekund przed transjentem jest zwykle maskowany (maskowanie
wsteczne), ale przy bardzo krótkich, ostrych dźwiękach może zmiękczać atak. Do decyzji po odsłuchu
plików `impuls` i `perkusja`; alternatywa to filtry minimalnofazowe dla odbić.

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
- **CPU zmierzone na maszynie wirtualnej w chmurze** (Linux, 4 rdzenie; Windows tylko w CI). Na Twoim
  komputerze liczby będą inne (zwykle lepsze). Testy w prawdziwych DAW (Reaper, Ableton, Cubase, FL Studio)
  nie są automatyczne: w CI działa `pluginval` (poziom 5) i nasz test procesora; potrzebny jest Twój
  odsłuch i próba w DAW.
- **Sonda blokad** działa tylko na Linuksie (na Windows liczone są alokacje, blokady nie).
- **Bardzo niskie częstotliwości w dużych salach.** Gdy sala jest za duża na model falowy (mody), cały zakres
  liczy model geometryczny, który zakłada odbicie bez strat przy 0 Hz. Przykład: komora kamienna z suchym CO₂
  ma wzmocnienie poniżej 2 Hz o ok. 9 dB większe niż przy 20–160 Hz (składowa stała −32 dB względem RMS,
  w granicy testu −20 dB). Tak samo przed i po PR #10 (odpowiedź identyczna). Niesłyszalne, ale filtr
  górnoprzepustowy ok. 10 Hz na ścieżce mokrej byłby bezpieczniejszy dla głośników – do rozważenia.
- **Detektor trzasków** wykrywa składowe > 8 kHz przy tonie 440 Hz; nie wykryje stuknięć niskotonowych.
- **Odsłuch ludzi** nie jest częścią testów. Pliki do odsłuchu są generowane automatycznie przez prawdziwą
  wtyczkę (patrz niżej).

## Pliki do odsłuchu

Generowane przez `SpaceReverbQualityTest --render-only` (opis w [docs/testing.md](../testing.md#pliki-do-odsłuchu)):
5 przestrzeni (pokój domyślny, sala betonowa 30×20×12 m, pokój z helem, próżnia, sala tynkowa przy 96 kHz)
× impuls, sweep 20 Hz – 20 kHz, szum różowy, perkusja (suche i mokre), oraz nagranie automatyzacji
(ton + perkusja przy zmianach sali, ośrodka i próżni co 2 s) do odsłuchu zmian przestrzeni (problem 1, już naprawiony).
W CI: artefakt `odsluch-pliki-testowe`.

## Pomiary

Kolumna **Linux**: pełny przebieg (`--full`: 6 częstotliwości × 7 buforów × 2 sale, soak 600 s w czasie
rzeczywistym, testy silnika z soakiem splotu 600 s) na maszynie wirtualnej w chmurze (4 rdzenie), kod `main`
po PR #10. Wynik: wszystkie testy silnika przechodzą, test wtyczki „WSZYSTKO OK (0 błędów)”, jedyny `ZNANY BŁĄD`
to problem 3. Na Windows ten sam szybki test (`--quick`) działa w każdym CI; jego liczby są w dzienniku
i artefakcie CI (`quality/`), tu ich nie przepisujemy, żeby tabela pochodziła z jednego przebiegu.
Obciążenie CPU zależy od maszyny: liczby z serwerów CI i chmury nie są liczbami z Twojego komputera.

<!-- Wygenerowane przez tools/quality/make_report.py z plików pomiarów. Nie edytować ręcznie. -->

### Fizyka: prędkość dźwięku, czasy dojścia, mody

| Pomiar | Linux | Kryterium |
|---|---:|---|
| c powietrza suchego -40 C, odchylenie [%] | 0.016 | \|x\| < 0.2 |
| c powietrza suchego -20 C, odchylenie [%] | 0.033 | \|x\| < 0.2 |
| c powietrza suchego 0 C, odchylenie [%] | 0.037 | \|x\| < 0.2 |
| c powietrza suchego 20 C, odchylenie [%] | 0.030 | \|x\| < 0.2 |
| c powietrza suchego 40 C, odchylenie [%] | 0.015 | \|x\| < 0.2 |
| c powietrza suchego 60 C, odchylenie [%] | -9.38e-03 | \|x\| < 0.2 |
| c powietrza suchego 100 C, odchylenie [%] | -0.078 | \|x\| < 0.2 |
| źródła pozorne rzędu <= 3: max błąd czasu [ns] | 0 | < 1 |
| liczba modów do 150 Hz vs wzór Weyla [%] | -3.899 | \|x\| < 10 |
| liczba modów do 200 Hz vs wzór Weyla [%] | -1.147 | \|x\| < 10 |
| liczba modów do 300 Hz vs wzór Weyla [%] | -0.558 | \|x\| < 10 |
| pokój 7x5x3: rezonanse w odpowiedzi vs mody analityczne do 60 Hz, maks. odchyłka [Hz] | 0.056 | < 0.5 |
| pokój 7x5x3: liczba sprawdzonych modów | 4 | >= 4 |
| mod (1,0,0) 24.5 Hz: T60 z odpowiedzi vs tłumienie modelu modalnego [%] | 0.398 | \|x\| < 15 |

### Czas pogłosu względem wzorów Eyringa

| Pomiar | Linux | Kryterium |
|---|---:|---|
| sześcian 5 m, a=0.15, 250 Hz: T30 vs Eyring [%] | 3.124 | \|x\| < 10 |
| sześcian 5 m, a=0.15, 500 Hz: T30 vs Eyring [%] | 3.939 | \|x\| < 10 |
| sześcian 5 m, a=0.15, 1k Hz: T30 vs Eyring [%] | 4.366 | \|x\| < 10 |
| sześcian 5 m, a=0.15, 2k Hz: T30 vs Eyring [%] | 3.306 | \|x\| < 10 |
| sześcian 5 m, a=0.15, 4k Hz: T30 vs Eyring [%] | 2.330 | \|x\| < 10 |
| pokój 6x4x3, a=0.3, 250 Hz: T30 vs Eyring [%] | -0.073 | \|x\| < 10 |
| pokój 6x4x3, a=0.3, 500 Hz: T30 vs Eyring [%] | 4.018 | \|x\| < 10 |
| pokój 6x4x3, a=0.3, 1k Hz: T30 vs Eyring [%] | 3.650 | \|x\| < 10 |
| pokój 6x4x3, a=0.3, 2k Hz: T30 vs Eyring [%] | 3.998 | \|x\| < 10 |
| pokój 6x4x3, a=0.3, 4k Hz: T30 vs Eyring [%] | 4.720 | \|x\| < 10 |
| sala 20x14x9, a=0.1, 250 Hz: T30 vs Eyring [%] | 3.228 | \|x\| < 10 |
| sala 20x14x9, a=0.1, 500 Hz: T30 vs Eyring [%] | 2.226 | \|x\| < 10 |
| sala 20x14x9, a=0.1, 1k Hz: T30 vs Eyring [%] | 2.398 | \|x\| < 10 |
| sala 20x14x9, a=0.1, 2k Hz: T30 vs Eyring [%] | 2.046 | \|x\| < 10 |
| sala 20x14x9, a=0.1, 4k Hz: T30 vs Eyring [%] | 2.576 | \|x\| < 10 |
| płaski 16x12x3.5, a=0.2, 250 Hz: T30 vs Eyring [%] | 5.699 | \|x\| < 10 |
| płaski 16x12x3.5, a=0.2, 500 Hz: T30 vs Eyring [%] | 5.368 | \|x\| < 10 |
| płaski 16x12x3.5, a=0.2, 1k Hz: T30 vs Eyring [%] | 4.911 | \|x\| < 10 |
| płaski 16x12x3.5, a=0.2, 2k Hz: T30 vs Eyring [%] | 4.569 | \|x\| < 10 |
| płaski 16x12x3.5, a=0.2, 4k Hz: T30 vs Eyring [%] | 4.544 | \|x\| < 10 |
| sala płaska bez rozpraszania, 1k: T30 / Eyring | 1.867 | > 1 (fizyczne) |

### Energia i stabilność odpowiedzi impulsowej

| Pomiar | Linux | Kryterium |
|---|---:|---|
| pokój 6x4x3, 500 Hz: energia pogłosu vs teoria [dB] | 0.049 | \|x\| < 1.5 |
| pokój 6x4x3, 1k Hz: energia pogłosu vs teoria [dB] | 0.198 | \|x\| < 1.5 |
| pokój 6x4x3, 2k Hz: energia pogłosu vs teoria [dB] | -0.115 | \|x\| < 1.5 |
| pokój 6x4x3, 4k Hz: energia pogłosu vs teoria [dB] | -0.062 | \|x\| < 1.5 |
| sala 20x14x9, 500 Hz: energia pogłosu vs teoria [dB] | -0.303 | \|x\| < 1.5 |
| sala 20x14x9, 1k Hz: energia pogłosu vs teoria [dB] | -0.336 | \|x\| < 1.5 |
| sala 20x14x9, 2k Hz: energia pogłosu vs teoria [dB] | -0.327 | \|x\| < 1.5 |
| sala 20x14x9, 4k Hz: energia pogłosu vs teoria [dB] | -0.698 | \|x\| < 1.5 |
| stone_chamber_helium/L: poziom krzywej Schroedera na końcu IR [dB] | -66.9 | < -55 lub limit 15 s |
| stone_chamber_helium/L: składowa stała / RMS [dB] | -72.4 | < -20 |
| stone_chamber_helium/R: poziom krzywej Schroedera na końcu IR [dB] | -66.8 | < -55 lub limit 15 s |
| stone_chamber_helium/R: składowa stała / RMS [dB] | -72.2 | < -20 |
| shape_07_tunel/L: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 1.278 | < 4 |
| shape_07_tunel/L: poziom krzywej Schroedera na końcu IR [dB] | -167.3 | < -55 lub limit 15 s |
| shape_07_tunel/L: składowa stała / RMS [dB] | -42.5 | < -20 |
| shape_07_tunel/R: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 1.296 | < 4 |
| shape_07_tunel/R: poziom krzywej Schroedera na końcu IR [dB] | -95.2 | < -55 lub limit 15 s |
| shape_07_tunel/R: składowa stała / RMS [dB] | -42.7 | < -20 |
| shape_09_kula/L: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.987 | < 4 |
| shape_09_kula/L: poziom krzywej Schroedera na końcu IR [dB] | -140.3 | < -55 lub limit 15 s |
| shape_09_kula/L: składowa stała / RMS [dB] | -84.5 | < -20 |
| shape_09_kula/R: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.967 | < 4 |
| shape_09_kula/R: poziom krzywej Schroedera na końcu IR [dB] | -89.2 | < -55 lub limit 15 s |
| shape_09_kula/R: składowa stała / RMS [dB] | -84.7 | < -20 |
| shape_02_nieregularny/L: poziom krzywej Schroedera na końcu IR [dB] | -171.7 | < -55 lub limit 15 s |
| shape_02_nieregularny/L: składowa stała / RMS [dB] | -81.2 | < -20 |
| shape_02_nieregularny/R: poziom krzywej Schroedera na końcu IR [dB] | -173.2 | < -55 lub limit 15 s |
| shape_02_nieregularny/R: składowa stała / RMS [dB] | -80.9 | < -20 |
| hall_24x16x9/L: poziom krzywej Schroedera na końcu IR [dB] | -83.4 | < -55 lub limit 15 s |
| hall_24x16x9/L: składowa stała / RMS [dB] | -52.4 | < -20 |
| hall_24x16x9/R: poziom krzywej Schroedera na końcu IR [dB] | -83.4 | < -55 lub limit 15 s |
| hall_24x16x9/R: składowa stała / RMS [dB] | -52.4 | < -20 |
| shape_04_katedra/L: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.533 | < 4 |
| shape_04_katedra/L: poziom krzywej Schroedera na końcu IR [dB] | -127.0 | < -55 lub limit 15 s |
| shape_04_katedra/L: składowa stała / RMS [dB] | -70.0 | < -20 |
| shape_04_katedra/R: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.534 | < 4 |
| shape_04_katedra/R: poziom krzywej Schroedera na końcu IR [dB] | -126.9 | < -55 lub limit 15 s |
| shape_04_katedra/R: składowa stała / RMS [dB] | -70.0 | < -20 |
| stone_chamber/L: poziom krzywej Schroedera na końcu IR [dB] | -65.2 | < -55 lub limit 15 s |
| stone_chamber/L: składowa stała / RMS [dB] | -72.1 | < -20 |
| stone_chamber/R: poziom krzywej Schroedera na końcu IR [dB] | -65.1 | < -55 lub limit 15 s |
| stone_chamber/R: składowa stała / RMS [dB] | -72.0 | < -20 |
| materials_wood/L: poziom krzywej Schroedera na końcu IR [dB] | -81.0 | < -55 lub limit 15 s |
| materials_wood/L: składowa stała / RMS [dB] | -56.7 | < -20 |
| materials_wood/R: poziom krzywej Schroedera na końcu IR [dB] | -81.0 | < -55 lub limit 15 s |
| materials_wood/R: składowa stała / RMS [dB] | -57.2 | < -20 |
| shape_03_sklepienie/L: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.771 | < 4 |
| shape_03_sklepienie/L: poziom krzywej Schroedera na końcu IR [dB] | -92.4 | < -55 lub limit 15 s |
| shape_03_sklepienie/L: składowa stała / RMS [dB] | -81.4 | < -20 |
| shape_03_sklepienie/R: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.775 | < 4 |
| shape_03_sklepienie/R: poziom krzywej Schroedera na końcu IR [dB] | -91.0 | < -55 lub limit 15 s |
| shape_03_sklepienie/R: składowa stała / RMS [dB] | -81.4 | < -20 |
| concert_hall_box/L: poziom krzywej Schroedera na końcu IR [dB] | -79.5 | < -55 lub limit 15 s |
| concert_hall_box/L: składowa stała / RMS [dB] | -50.7 | < -20 |
| concert_hall_box/R: poziom krzywej Schroedera na końcu IR [dB] | -79.5 | < -55 lub limit 15 s |
| concert_hall_box/R: składowa stała / RMS [dB] | -50.8 | < -20 |
| materials_concrete/L: poziom krzywej Schroedera na końcu IR [dB] | -65.2 | < -55 lub limit 15 s |
| materials_concrete/L: składowa stała / RMS [dB] | -67.4 | < -20 |
| materials_concrete/R: poziom krzywej Schroedera na końcu IR [dB] | -65.4 | < -55 lub limit 15 s |
| materials_concrete/R: składowa stała / RMS [dB] | -67.6 | < -20 |
| stone_chamber_dry_co2/L: poziom krzywej Schroedera na końcu IR [dB] | -84.0 | < -55 lub limit 15 s |
| stone_chamber_dry_co2/L: składowa stała / RMS [dB] | -32.4 | < -20 |
| stone_chamber_dry_co2/R: poziom krzywej Schroedera na końcu IR [dB] | -84.0 | < -55 lub limit 15 s |
| stone_chamber_dry_co2/R: składowa stała / RMS [dB] | -34.0 | < -20 |
| shape_10_walec/L: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.836 | < 4 |
| shape_10_walec/L: poziom krzywej Schroedera na końcu IR [dB] | -88.7 | < -55 lub limit 15 s |
| shape_10_walec/L: składowa stała / RMS [dB] | -68.1 | < -20 |
| shape_10_walec/R: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.838 | < 4 |
| shape_10_walec/R: poziom krzywej Schroedera na końcu IR [dB] | -104.3 | < -55 lub limit 15 s |
| shape_10_walec/R: składowa stała / RMS [dB] | -68.1 | < -20 |
| shape_01_prostopadloscian/L: poziom krzywej Schroedera na końcu IR [dB] | -86.7 | < -55 lub limit 15 s |
| shape_01_prostopadloscian/L: składowa stała / RMS [dB] | -81.4 | < -20 |
| shape_01_prostopadloscian/R: poziom krzywej Schroedera na końcu IR [dB] | -87.6 | < -55 lub limit 15 s |
| shape_01_prostopadloscian/R: składowa stała / RMS [dB] | -81.5 | < -20 |
| materials_curtains/L: poziom krzywej Schroedera na końcu IR [dB] | -81.6 | < -55 lub limit 15 s |
| materials_curtains/L: składowa stała / RMS [dB] | -39.4 | < -20 |
| materials_curtains/R: poziom krzywej Schroedera na końcu IR [dB] | -81.9 | < -55 lub limit 15 s |
| materials_curtains/R: składowa stała / RMS [dB] | -39.9 | < -20 |
| materials_stone_church/L: poziom krzywej Schroedera na końcu IR [dB] | -64.9 | < -55 lub limit 15 s |
| materials_stone_church/L: składowa stała / RMS [dB] | -48.1 | < -20 |
| materials_stone_church/R: poziom krzywej Schroedera na końcu IR [dB] | -65.1 | < -55 lub limit 15 s |
| materials_stone_church/R: składowa stała / RMS [dB] | -45.0 | < -20 |
| shape_06_hala_przemyslowa/L: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.537 | < 4 |
| shape_06_hala_przemyslowa/L: poziom krzywej Schroedera na końcu IR [dB] | -104.3 | < -55 lub limit 15 s |
| shape_06_hala_przemyslowa/L: składowa stała / RMS [dB] | -54.9 | < -20 |
| shape_06_hala_przemyslowa/R: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.537 | < 4 |
| shape_06_hala_przemyslowa/R: poziom krzywej Schroedera na końcu IR [dB] | -105.6 | < -55 lub limit 15 s |
| shape_06_hala_przemyslowa/R: składowa stała / RMS [dB] | -55.0 | < -20 |
| small_studio/L: poziom krzywej Schroedera na końcu IR [dB] | -82.9 | < -55 lub limit 15 s |
| small_studio/L: składowa stała / RMS [dB] | -49.0 | < -20 |
| small_studio/R: poziom krzywej Schroedera na końcu IR [dB] | -83.2 | < -55 lub limit 15 s |
| small_studio/R: składowa stała / RMS [dB] | -49.3 | < -20 |
| shape_08_kopula/L: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.646 | < 4 |
| shape_08_kopula/L: poziom krzywej Schroedera na końcu IR [dB] | -101.0 | < -55 lub limit 15 s |
| shape_08_kopula/L: składowa stała / RMS [dB] | -62.7 | < -20 |
| shape_08_kopula/R: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.646 | < 4 |
| shape_08_kopula/R: poziom krzywej Schroedera na końcu IR [dB] | -100.8 | < -55 lub limit 15 s |
| shape_08_kopula/R: składowa stała / RMS [dB] | -63.0 | < -20 |
| shape_05_sala_koncertowa/L: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.727 | < 4 |
| shape_05_sala_koncertowa/L: poziom krzywej Schroedera na końcu IR [dB] | -125.6 | < -55 lub limit 15 s |
| shape_05_sala_koncertowa/L: składowa stała / RMS [dB] | -67.0 | < -20 |
| shape_05_sala_koncertowa/R: szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny) | 0.727 | < 4 |
| shape_05_sala_koncertowa/R: poziom krzywej Schroedera na końcu IR [dB] | -122.1 | < -55 lub limit 15 s |
| shape_05_sala_koncertowa/R: składowa stała / RMS [dB] | -67.1 | < -20 |
| kościół kamienny: najdłuższy T30 [s] | 23.8 |  |
| kościół kamienny: ostrzeżenie o obcięciu IR na 15 s (1 = jest) | 1 | 1 |

### Spójność fazowa

| Pomiar | Linux | Kryterium |
|---|---:|---|
| asymetria pojedynczego odbicia (fs=48000) [dB] | -329.5 | < -80 |
| asymetria pojedynczego odbicia (fs=96000) [dB] | -337.8 | < -80 |

### Ogon pogłosowy: gęstość i brak okresowości

| Pomiar | Linux | Kryterium |
|---|---:|---|
| gęstość odbić NED (1 = szum gaussowski) od gęstości 10000/s: średnia | 0.977 | > 0.9 |
| gęstość odbić NED: minimum w oknie 20 ms | 0.798 | > 0.7 |
| maks. autokorelacja ogona 1-4 kHz dla opóźnień 1-100 ms | 0.055 | < 0.1 |

### Barwa (charakterystyka częstotliwościowa)

| Pomiar | Linux | Kryterium |
|---|---:|---|
| sala 20x14x9 (podział fal/geometria 87 Hz), 3 pozycje: maks. odchyłka energii pasm 63 Hz-4 kHz od teorii [dB] | 2.147 | < 2.5 |

### Niezależność od częstotliwości próbkowania

| Pomiar | Linux | Kryterium |
|---|---:|---|
| moc przenoszenia \|H\|^2 (63 Hz-8 kHz) przy 44100 Hz vs 48 kHz [dB] | 8.24e-04 | \|x\| < 0.5 |
| moc przenoszenia \|H\|^2 (63 Hz-8 kHz) przy 88200 Hz vs 48 kHz [dB] | -5.48e-03 | \|x\| < 0.5 |
| moc przenoszenia \|H\|^2 (63 Hz-8 kHz) przy 96000 Hz vs 48 kHz [dB] | -4.72e-03 | \|x\| < 0.5 |
| moc przenoszenia \|H\|^2 (63 Hz-8 kHz) przy 176400 Hz vs 48 kHz [dB] | -8.71e-03 | \|x\| < 0.5 |
| moc przenoszenia \|H\|^2 (63 Hz-8 kHz) przy 192000 Hz vs 48 kHz [dB] | -6.91e-03 | \|x\| < 0.5 |

### Stereo

| Pomiar | Linux | Kryterium |
|---|---:|---|
| balans L/R dla źródła na osi symetrii [dB] | -0.193 | \|x\| < 1 |
| korelacja ogonów L/R (szerokopasmowo) | 0.047 | < 0.2 |
| mono -> stereo: korelacja L/R ogona (od 100 ms) | 0.052 | < 0.3 |
| mono -> stereo: balans L/R [dB] | -0.015 | \|x\| < 1.5 |
| stereo -> stereo: korelacja L/R ogona (od 100 ms) | 0.052 | < 0.3 |
| stereo -> stereo: balans L/R [dB] | -0.015 | \|x\| < 1.5 |

### Splot w czasie rzeczywistym

| Pomiar | Linux | Kryterium |
|---|---:|---|
| maks. błąd względny splotu RT vs splot offline (bufory 1-4097) [dB] | -132.7 | < -114 |
| IR 15 s @ 192 kHz: maks. błąd odpowiedzi impulsowej [dB] | -127.0 | < -100 |

### Opóźnienie (latency)

| Pomiar | Linux | Kryterium |
|---|---:|---|
| zmierzone opóźnienie (fs 44100) [próbki] | 0 | 0 |
| szczyt ścieżki mokrej po impulsie [ms]; d/c = 10.48 ms (fs 44100) | 10.5 | d/c +- 0.1 ms |
| sygnał mokry wcześniej niż d/c - 1 ms [dB wzgl. szczytu] (fs 44100) | -21.8 | < -60 |
| zmierzone opóźnienie (fs 96000) [próbki] | 0 | 0 |
| szczyt ścieżki mokrej po impulsie [ms]; d/c = 10.48 ms (fs 96000) | 10.5 | d/c +- 0.1 ms |
| sygnał mokry wcześniej niż d/c - 1 ms [dB wzgl. szczytu] (fs 96000) | -17.1 | < -60 |

### Zapis i odczyt stanu w DAW

| Pomiar | Linux | Kryterium |
|---|---:|---|
| rozmiar zapisanego stanu [bajty] | 2307 |  |
| różnica odpowiedzi po odczycie stanu [dB wzgl. szczytu] | -600 | < -120 (identyczne) |

### Trzaski przy automatyzacji i zmianach przestrzeni

| Pomiar | Linux | Kryterium |
|---|---:|---|
| stałe parametry (odniesienie): składowe > 8 kHz przy tonie 440 Hz [dB wzgl. szczytu] | -104.1 | < -90 |
| automatyzacja Dry/Wet co blok (skoki do 20 dB): składowe > 8 kHz przy tonie 440 Hz [dB wzgl. szczytu] | -77.4 | < -70 |
| zmiany sali (wymiary, materiały, pozycje) w trakcie tonu: składowe > 8 kHz przy tonie 440 Hz [dB wzgl. szczytu] | -93.3 | < -60 |
| zmiany sali (wymiary, materiały, pozycje) w trakcie tonu: nowe IR podmienione w trakcie tonu | 20 | >= 2 |
| zmiana ośrodka: powietrze / hel / próżnia / CO2: składowe > 8 kHz przy tonie 440 Hz [dB wzgl. szczytu] | -90.6 | < -60 |
| zmiana ośrodka: powietrze / hel / próżnia / CO2: nowe IR podmienione w trakcie tonu | 17 | >= 2 |
| drobne ruchy słuchacza (wysokość +-1 cm): składowe > 8 kHz przy tonie 440 Hz [dB wzgl. szczytu] | -90.6 | < -60 |
| drobne ruchy słuchacza (wysokość +-1 cm): nowe IR podmienione w trakcie tonu | 16 | >= 2 |
| zmiana tylko długości sali 7 / 9 m: składowe > 8 kHz przy tonie 440 Hz [dB wzgl. szczytu] | -92.5 | < -60 |
| zmiana tylko długości sali 7 / 9 m: nowe IR podmienione w trakcie tonu | 9 | >= 2 |
| przełączanie jakości szkic / pełna: składowe > 8 kHz przy tonie 440 Hz [dB wzgl. szczytu] | -95.1 | < -60 |
| przełączanie jakości szkic / pełna: nowe IR podmienione w trakcie tonu | 14 | >= 2 |

### Bezpieczeństwo wątku audio

| Pomiar | Linux | Kryterium |
|---|---:|---|
| alokacje pamięci w processBlock podczas testów trzasków | 0 | 0 |
| blokady (mutex) w processBlock podczas testów trzasków | 0 | 0 |
| soak: alokacje pamięci w processBlock | 0 | 0 |
| soak: blokady (mutex) w processBlock | 0 | 0 |
| processBlock: wywołań łącznie | 1324050 |  |
| processBlock: alokacje pamięci łącznie | 0 | 0 |
| processBlock: blokady mutex łącznie | 0 | 0 |

### Czas symulacji (wątek w tle)

| Pomiar | Linux | Kryterium |
|---|---:|---|
| pokój domyślny 8x6x3.5 m: czas do pełnej jakości przy 44100 Hz [ms] | 1007 |  |
| pokój domyślny 8x6x3.5 m: czas do pełnej jakości przy 48000 Hz [ms] | 918 |  |
| pokój domyślny 8x6x3.5 m: czas do pełnej jakości przy 88200 Hz [ms] | 2145 |  |
| pokój domyślny 8x6x3.5 m: czas do pełnej jakości przy 96000 Hz [ms] | 2306 |  |
| pokój domyślny 8x6x3.5 m: czas do pełnej jakości przy 176400 Hz [ms] | 4169 |  |
| pokój domyślny 8x6x3.5 m: czas do pełnej jakości przy 192000 Hz [ms] | 4243 |  |
| najcięższy przypadek: sala betonowa 50x40x25 m (IR do 15 s): czas do pełnej jakości przy 44100 Hz [ms] | 7712 |  |
| najcięższy przypadek: sala betonowa 50x40x25 m (IR do 15 s): czas do pełnej jakości przy 48000 Hz [ms] | 6521 |  |
| najcięższy przypadek: sala betonowa 50x40x25 m (IR do 15 s): czas do pełnej jakości przy 88200 Hz [ms] | 14695 |  |
| najcięższy przypadek: sala betonowa 50x40x25 m (IR do 15 s): czas do pełnej jakości przy 96000 Hz [ms] | 17164 |  |
| najcięższy przypadek: sala betonowa 50x40x25 m (IR do 15 s): czas do pełnej jakości przy 176400 Hz [ms] | 34782 |  |
| najcięższy przypadek: sala betonowa 50x40x25 m (IR do 15 s): czas do pełnej jakości przy 192000 Hz [ms] | 34194 |  |

### Obciążenie CPU wątku audio

| Pomiar | Linux | Kryterium |
|---|---:|---|
| pokój domyślny, 44100 Hz, bufor 32: średnio [% czasu bloku] | 2.466 | < 100, cel < 50 |
| pokój domyślny, 44100 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 11.7 | < 100 |
| pokój domyślny, 44100 Hz, bufor 64: średnio [% czasu bloku] | 2.475 | < 100, cel < 50 |
| pokój domyślny, 44100 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 9.488 | < 100 |
| pokój domyślny, 44100 Hz, bufor 128: średnio [% czasu bloku] | 2.445 | < 100, cel < 50 |
| pokój domyślny, 44100 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 8.747 | < 100 |
| pokój domyślny, 44100 Hz, bufor 256: średnio [% czasu bloku] | 2.435 | < 100, cel < 50 |
| pokój domyślny, 44100 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 7.230 | < 100 |
| pokój domyślny, 44100 Hz, bufor 512: średnio [% czasu bloku] | 2.418 | < 100, cel < 50 |
| pokój domyślny, 44100 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 5.508 | < 100 |
| pokój domyślny, 44100 Hz, bufor 1024: średnio [% czasu bloku] | 2.399 | < 100, cel < 50 |
| pokój domyślny, 44100 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 4.359 | < 100 |
| pokój domyślny, 44100 Hz, bufor 2048: średnio [% czasu bloku] | 2.295 | < 100, cel < 50 |
| pokój domyślny, 44100 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 3.870 | < 100 |
| pokój domyślny, 48000 Hz, bufor 32: średnio [% czasu bloku] | 2.673 | < 100, cel < 50 |
| pokój domyślny, 48000 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 12.2 | < 100 |
| pokój domyślny, 48000 Hz, bufor 64: średnio [% czasu bloku] | 2.654 | < 100, cel < 50 |
| pokój domyślny, 48000 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 10.0 | < 100 |
| pokój domyślny, 48000 Hz, bufor 128: średnio [% czasu bloku] | 3.063 | < 100, cel < 50 |
| pokój domyślny, 48000 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 10.7 | < 100 |
| pokój domyślny, 48000 Hz, bufor 256: średnio [% czasu bloku] | 2.608 | < 100, cel < 50 |
| pokój domyślny, 48000 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 7.223 | < 100 |
| pokój domyślny, 48000 Hz, bufor 512: średnio [% czasu bloku] | 2.595 | < 100, cel < 50 |
| pokój domyślny, 48000 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 5.898 | < 100 |
| pokój domyślny, 48000 Hz, bufor 1024: średnio [% czasu bloku] | 2.574 | < 100, cel < 50 |
| pokój domyślny, 48000 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 4.680 | < 100 |
| pokój domyślny, 48000 Hz, bufor 2048: średnio [% czasu bloku] | 2.466 | < 100, cel < 50 |
| pokój domyślny, 48000 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 4.088 | < 100 |
| pokój domyślny, 88200 Hz, bufor 32: średnio [% czasu bloku] | 5.089 | < 100, cel < 50 |
| pokój domyślny, 88200 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 24.1 | < 100 |
| pokój domyślny, 88200 Hz, bufor 64: średnio [% czasu bloku] | 5.062 | < 100, cel < 50 |
| pokój domyślny, 88200 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 20.5 | < 100 |
| pokój domyślny, 88200 Hz, bufor 128: średnio [% czasu bloku] | 5.198 | < 100, cel < 50 |
| pokój domyślny, 88200 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 18.5 | < 100 |
| pokój domyślny, 88200 Hz, bufor 256: średnio [% czasu bloku] | 5.131 | < 100, cel < 50 |
| pokój domyślny, 88200 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 15.6 | < 100 |
| pokój domyślny, 88200 Hz, bufor 512: średnio [% czasu bloku] | 4.977 | < 100, cel < 50 |
| pokój domyślny, 88200 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 11.8 | < 100 |
| pokój domyślny, 88200 Hz, bufor 1024: średnio [% czasu bloku] | 4.967 | < 100, cel < 50 |
| pokój domyślny, 88200 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 10.2 | < 100 |
| pokój domyślny, 88200 Hz, bufor 2048: średnio [% czasu bloku] | 4.720 | < 100, cel < 50 |
| pokój domyślny, 88200 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 8.411 | < 100 |
| pokój domyślny, 96000 Hz, bufor 32: średnio [% czasu bloku] | 5.169 | < 100, cel < 50 |
| pokój domyślny, 96000 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 25.9 | < 100 |
| pokój domyślny, 96000 Hz, bufor 64: średnio [% czasu bloku] | 4.789 | < 100, cel < 50 |
| pokój domyślny, 96000 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 16.4 | < 100 |
| pokój domyślny, 96000 Hz, bufor 128: średnio [% czasu bloku] | 5.430 | < 100, cel < 50 |
| pokój domyślny, 96000 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 20.9 | < 100 |
| pokój domyślny, 96000 Hz, bufor 256: średnio [% czasu bloku] | 5.000 | < 100, cel < 50 |
| pokój domyślny, 96000 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 13.3 | < 100 |
| pokój domyślny, 96000 Hz, bufor 512: średnio [% czasu bloku] | 4.981 | < 100, cel < 50 |
| pokój domyślny, 96000 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 11.2 | < 100 |
| pokój domyślny, 96000 Hz, bufor 1024: średnio [% czasu bloku] | 4.958 | < 100, cel < 50 |
| pokój domyślny, 96000 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 9.191 | < 100 |
| pokój domyślny, 96000 Hz, bufor 2048: średnio [% czasu bloku] | 4.813 | < 100, cel < 50 |
| pokój domyślny, 96000 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 8.407 | < 100 |
| pokój domyślny, 176400 Hz, bufor 32: średnio [% czasu bloku] | 9.508 | < 100, cel < 50 |
| pokój domyślny, 176400 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 43.0 | < 100 |
| pokój domyślny, 176400 Hz, bufor 64: średnio [% czasu bloku] | 9.405 | < 100, cel < 50 |
| pokój domyślny, 176400 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 32.4 | < 100 |
| pokój domyślny, 176400 Hz, bufor 128: średnio [% czasu bloku] | 9.457 | < 100, cel < 50 |
| pokój domyślny, 176400 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 31.3 | < 100 |
| pokój domyślny, 176400 Hz, bufor 256: średnio [% czasu bloku] | 9.386 | < 100, cel < 50 |
| pokój domyślny, 176400 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 24.6 | < 100 |
| pokój domyślny, 176400 Hz, bufor 512: średnio [% czasu bloku] | 9.405 | < 100, cel < 50 |
| pokój domyślny, 176400 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 20.4 | < 100 |
| pokój domyślny, 176400 Hz, bufor 1024: średnio [% czasu bloku] | 9.324 | < 100, cel < 50 |
| pokój domyślny, 176400 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 17.3 | < 100 |
| pokój domyślny, 176400 Hz, bufor 2048: średnio [% czasu bloku] | 9.165 | < 100, cel < 50 |
| pokój domyślny, 176400 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 15.8 | < 100 |
| pokój domyślny, 192000 Hz, bufor 32: średnio [% czasu bloku] | 10.5 | < 100, cel < 50 |
| pokój domyślny, 192000 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 59.4 | < 100 |
| pokój domyślny, 192000 Hz, bufor 64: średnio [% czasu bloku] | 11.7 | < 100, cel < 50 |
| pokój domyślny, 192000 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 47.4 | < 100 |
| pokój domyślny, 192000 Hz, bufor 128: średnio [% czasu bloku] | 10.6 | < 100, cel < 50 |
| pokój domyślny, 192000 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 35.8 | < 100 |
| pokój domyślny, 192000 Hz, bufor 256: średnio [% czasu bloku] | 10.6 | < 100, cel < 50 |
| pokój domyślny, 192000 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 27.8 | < 100 |
| pokój domyślny, 192000 Hz, bufor 512: średnio [% czasu bloku] | 10.8 | < 100, cel < 50 |
| pokój domyślny, 192000 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 53.4 | < 100 |
| pokój domyślny, 192000 Hz, bufor 1024: średnio [% czasu bloku] | 10.5 | < 100, cel < 50 |
| pokój domyślny, 192000 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 19.8 | < 100 |
| pokój domyślny, 192000 Hz, bufor 2048: średnio [% czasu bloku] | 10.3 | < 100, cel < 50 |
| pokój domyślny, 192000 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 17.9 | < 100 |
| sala 50x40x25 beton, 44100 Hz, bufor 32: średnio [% czasu bloku] | 2.440 | < 100, cel < 50 |
| sala 50x40x25 beton, 44100 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 11.0 | < 100 |
| sala 50x40x25 beton, 44100 Hz, bufor 64: średnio [% czasu bloku] | 2.363 | < 100, cel < 50 |
| sala 50x40x25 beton, 44100 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 8.427 | < 100 |
| sala 50x40x25 beton, 44100 Hz, bufor 128: średnio [% czasu bloku] | 2.563 | < 100, cel < 50 |
| sala 50x40x25 beton, 44100 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 73.5 | < 100 |
| sala 50x40x25 beton, 44100 Hz, bufor 256: średnio [% czasu bloku] | 2.331 | < 100, cel < 50 |
| sala 50x40x25 beton, 44100 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 6.043 | < 100 |
| sala 50x40x25 beton, 44100 Hz, bufor 512: średnio [% czasu bloku] | 2.300 | < 100, cel < 50 |
| sala 50x40x25 beton, 44100 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 5.068 | < 100 |
| sala 50x40x25 beton, 44100 Hz, bufor 1024: średnio [% czasu bloku] | 2.293 | < 100, cel < 50 |
| sala 50x40x25 beton, 44100 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 4.244 | < 100 |
| sala 50x40x25 beton, 44100 Hz, bufor 2048: średnio [% czasu bloku] | 2.268 | < 100, cel < 50 |
| sala 50x40x25 beton, 44100 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 4.124 | < 100 |
| sala 50x40x25 beton, 48000 Hz, bufor 32: średnio [% czasu bloku] | 2.924 | < 100, cel < 50 |
| sala 50x40x25 beton, 48000 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 14.7 | < 100 |
| sala 50x40x25 beton, 48000 Hz, bufor 64: średnio [% czasu bloku] | 2.601 | < 100, cel < 50 |
| sala 50x40x25 beton, 48000 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 9.224 | < 100 |
| sala 50x40x25 beton, 48000 Hz, bufor 128: średnio [% czasu bloku] | 2.604 | < 100, cel < 50 |
| sala 50x40x25 beton, 48000 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 8.156 | < 100 |
| sala 50x40x25 beton, 48000 Hz, bufor 256: średnio [% czasu bloku] | 2.597 | < 100, cel < 50 |
| sala 50x40x25 beton, 48000 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 6.806 | < 100 |
| sala 50x40x25 beton, 48000 Hz, bufor 512: średnio [% czasu bloku] | 2.582 | < 100, cel < 50 |
| sala 50x40x25 beton, 48000 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 5.614 | < 100 |
| sala 50x40x25 beton, 48000 Hz, bufor 1024: średnio [% czasu bloku] | 2.571 | < 100, cel < 50 |
| sala 50x40x25 beton, 48000 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 4.816 | < 100 |
| sala 50x40x25 beton, 48000 Hz, bufor 2048: średnio [% czasu bloku] | 2.546 | < 100, cel < 50 |
| sala 50x40x25 beton, 48000 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 4.578 | < 100 |
| sala 50x40x25 beton, 88200 Hz, bufor 32: średnio [% czasu bloku] | 5.501 | < 100, cel < 50 |
| sala 50x40x25 beton, 88200 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 24.0 | < 100 |
| sala 50x40x25 beton, 88200 Hz, bufor 64: średnio [% czasu bloku] | 5.448 | < 100, cel < 50 |
| sala 50x40x25 beton, 88200 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 19.0 | < 100 |
| sala 50x40x25 beton, 88200 Hz, bufor 128: średnio [% czasu bloku] | 5.456 | < 100, cel < 50 |
| sala 50x40x25 beton, 88200 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 17.3 | < 100 |
| sala 50x40x25 beton, 88200 Hz, bufor 256: średnio [% czasu bloku] | 5.360 | < 100, cel < 50 |
| sala 50x40x25 beton, 88200 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 14.8 | < 100 |
| sala 50x40x25 beton, 88200 Hz, bufor 512: średnio [% czasu bloku] | 5.349 | < 100, cel < 50 |
| sala 50x40x25 beton, 88200 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 12.0 | < 100 |
| sala 50x40x25 beton, 88200 Hz, bufor 1024: średnio [% czasu bloku] | 5.350 | < 100, cel < 50 |
| sala 50x40x25 beton, 88200 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 10.7 | < 100 |
| sala 50x40x25 beton, 88200 Hz, bufor 2048: średnio [% czasu bloku] | 5.694 | < 100, cel < 50 |
| sala 50x40x25 beton, 88200 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 14.9 | < 100 |
| sala 50x40x25 beton, 96000 Hz, bufor 32: średnio [% czasu bloku] | 6.583 | < 100, cel < 50 |
| sala 50x40x25 beton, 96000 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 30.1 | < 100 |
| sala 50x40x25 beton, 96000 Hz, bufor 64: średnio [% czasu bloku] | 6.536 | < 100, cel < 50 |
| sala 50x40x25 beton, 96000 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 24.7 | < 100 |
| sala 50x40x25 beton, 96000 Hz, bufor 128: średnio [% czasu bloku] | 6.387 | < 100, cel < 50 |
| sala 50x40x25 beton, 96000 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 21.4 | < 100 |
| sala 50x40x25 beton, 96000 Hz, bufor 256: średnio [% czasu bloku] | 6.209 | < 100, cel < 50 |
| sala 50x40x25 beton, 96000 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 17.8 | < 100 |
| sala 50x40x25 beton, 96000 Hz, bufor 512: średnio [% czasu bloku] | 6.299 | < 100, cel < 50 |
| sala 50x40x25 beton, 96000 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 15.6 | < 100 |
| sala 50x40x25 beton, 96000 Hz, bufor 1024: średnio [% czasu bloku] | 6.122 | < 100, cel < 50 |
| sala 50x40x25 beton, 96000 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 13.9 | < 100 |
| sala 50x40x25 beton, 96000 Hz, bufor 2048: średnio [% czasu bloku] | 5.980 | < 100, cel < 50 |
| sala 50x40x25 beton, 96000 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 10.8 | < 100 |
| sala 50x40x25 beton, 176400 Hz, bufor 32: średnio [% czasu bloku] | 16.4 | < 100, cel < 50 |
| sala 50x40x25 beton, 176400 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 85.1 | < 100 |
| sala 50x40x25 beton, 176400 Hz, bufor 64: średnio [% czasu bloku] | 16.1 | < 100, cel < 50 |
| sala 50x40x25 beton, 176400 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 65.1 | < 100 |
| sala 50x40x25 beton, 176400 Hz, bufor 128: średnio [% czasu bloku] | 16.0 | < 100, cel < 50 |
| sala 50x40x25 beton, 176400 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 54.4 | < 100 |
| sala 50x40x25 beton, 176400 Hz, bufor 256: średnio [% czasu bloku] | 15.8 | < 100, cel < 50 |
| sala 50x40x25 beton, 176400 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 43.6 | < 100 |
| sala 50x40x25 beton, 176400 Hz, bufor 512: średnio [% czasu bloku] | 15.7 | < 100, cel < 50 |
| sala 50x40x25 beton, 176400 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 36.0 | < 100 |
| sala 50x40x25 beton, 176400 Hz, bufor 1024: średnio [% czasu bloku] | 15.3 | < 100, cel < 50 |
| sala 50x40x25 beton, 176400 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 33.2 | < 100 |
| sala 50x40x25 beton, 176400 Hz, bufor 2048: średnio [% czasu bloku] | 15.1 | < 100, cel < 50 |
| sala 50x40x25 beton, 176400 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 23.3 | < 100 |
| sala 50x40x25 beton, 192000 Hz, bufor 32: średnio [% czasu bloku] | 16.8 | < 100, cel < 50 |
| sala 50x40x25 beton, 192000 Hz, bufor 32: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 84.0 | < 100 |
| sala 50x40x25 beton, 192000 Hz, bufor 64: średnio [% czasu bloku] | 15.7 | < 100, cel < 50 |
| sala 50x40x25 beton, 192000 Hz, bufor 64: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 65.8 | < 100 |
| sala 50x40x25 beton, 192000 Hz, bufor 128: średnio [% czasu bloku] | 15.1 | < 100, cel < 50 |
| sala 50x40x25 beton, 192000 Hz, bufor 128: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 45.6 | < 100 |
| sala 50x40x25 beton, 192000 Hz, bufor 256: średnio [% czasu bloku] | 14.9 | < 100, cel < 50 |
| sala 50x40x25 beton, 192000 Hz, bufor 256: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 43.0 | < 100 |
| sala 50x40x25 beton, 192000 Hz, bufor 512: średnio [% czasu bloku] | 15.0 | < 100, cel < 50 |
| sala 50x40x25 beton, 192000 Hz, bufor 512: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 33.0 | < 100 |
| sala 50x40x25 beton, 192000 Hz, bufor 1024: średnio [% czasu bloku] | 14.9 | < 100, cel < 50 |
| sala 50x40x25 beton, 192000 Hz, bufor 1024: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 31.3 | < 100 |
| sala 50x40x25 beton, 192000 Hz, bufor 2048: średnio [% czasu bloku] | 15.2 | < 100, cel < 50 |
| sala 50x40x25 beton, 192000 Hz, bufor 2048: najgorszy 1 blok na 1000 (p99.9) [% czasu bloku] | 35.8 | < 100 |
| najwyższe średnie obciążenie jednego rdzenia [% czasu bloku] | 16.8 | < 50 (cel) |
| konfiguracje, w których 0.1 % bloków przekracza czas bloku (ryzyko trzasków) | 0 | 0 |

### Długa praca (soak)

| Pomiar | Linux | Kryterium |
|---|---:|---|
| dryf poziomu wyjścia splotu po 600 s szumu [dB] | 1.66e-03 | \|x\| < 0.2 |
| czas splotu w ciszy / w szumie (denormale) | 0.997 | < 3 |
| soak: szczyt wyjścia [dBFS] (wejście różowy szum -6 dBFS) | -7.495 | < +6 |
| soak: nowych IR w trakcie (szkic + pełne) | 340 |  |
| soak: przyrost pamięci RSS od 30 s do końca [MB] | 5.316 | < 64 |

