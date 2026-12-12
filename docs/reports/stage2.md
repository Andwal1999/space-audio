# Raport etapu 2: prototyp prostopadłościennego pomieszczenia

Data: 2026-12-12. Platforma testów: Linux x64, GCC 13.3, Release. Wszystkie 22 testy przechodzą.

## Co działa

- Scena z pliku JSON: prostopadłościan, 6 powierzchni z pochłanianiem i rozpraszaniem w 9 pasmach oktawowych (63 Hz – 16 kHz),
  źródło dookólne, dowolna liczba mikrofonów dookólnych (przykłady: para AB 0,4–0,6 m).
- Ośrodek: powietrze (prędkość dźwięku z modelu gazu doskonałego z wilgotnością, tłumienie wg ISO 9613-1) i próżnia (dokładna cisza).
- Wczesne odbicia: metoda źródeł pozornych z ułamkowym opóźnieniem (dokładność czasu poniżej jednej próbki).
- Późny pogłos: wielowątkowy ray tracing z rozpraszaniem Lamberta i synteza sygnału z histogramu energii.
- Analiza: EDC, EDT, T20, T30 w pasmach; Sabine i Eyring do porównania; mody analityczne i częstotliwość Schroedera.
- `spacecli`: IR do WAV (32-bit float), raport po polsku, przykłady odsłuchowe.

## Testy walidacji fizycznej

| Test | Kryterium | Wynik |
| --- | --- | --- |
| Prędkość dźwięku w suchym powietrzu 0 °C i 20 °C | 331,3 i 343,2 m/s ±0,3 | zgodne |
| Tłumienie powietrza vs tabela ISO 9613 (8 punktów: 10–20 °C, 50–70 % RH, 1–4 kHz) | ±3 % | zgodne |
| Czas dźwięku bezpośredniego i odbić 1. rzędu | dokładnie d/c | zgodne (błąd < 1e-12) |
| Liczba źródeł pozornych rzędu n | 4n²+2 | zgodne dla n = 1..4 |
| Wzajemność (zamiana źródła i mikrofonu) | identyczne czasy | zgodne |
| Położenie dźwięku bezpośredniego w IR | co do próbki | zgodne |
| Bilans energii (ściany bez pochłaniania, bez tłumienia) | stała gęstość energii 4πcΔt/V ±5 % | zgodne |
| T30 w sali rozproszonej (α = 0,1 i 0,3) | między 0,95·Eyring a 1,05·Sabine, 250 Hz – 4 kHz | zgodne |
| T30 z IR vs T30 z histogramu energii | ±8 % | zgodne |
| Rozpraszanie zależne od pasma | każde pasmo jak przy stałym s tego pasma, ±8 % | zgodne (po naprawie błędu) |
| Próżnia | wszystkie próbki = 0 | zgodne |
| Determinizm | identyczna IR dla tego samego ziarna i dowolnej liczby wątków | zgodne |
| Dekorelacja mikrofonów AB w polu późnym | |korelacja| < 0,2 | zgodne |
| Przedwczesne dzwonienie filtrów przed dźwiękiem bezpośrednim | sprawdzone ręcznie | −59 dB względem całej energii |

## Przykładowe sceny (materiały ilustracyjne, nie z pomiarów)

T30 w sekundach, mikrofon L. Wartości obliczone z modelu, nie pomiar.

| Scena | V [m³] | 125 Hz | 500 Hz | 1 kHz | 4 kHz | Eyring 1 kHz | Czas obliczeń |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Small Studio 5,5×4,2×2,8 m | 65 | 0,42 | 0,20 | 0,17 | 0,17 | 0,16 | 0,9 s |
| Concert Hall 40×22×16 m | 14 080 | 3,03 | 2,12 | 1,90 | 1,71 | 1,99 | 3,6 s |
| Stone Chamber 12×7×9 m | 756 | 11,68 | 5,68 | 4,37 | 2,70 | 4,28 | 18,6 s |
| Vacuum | – | cisza | cisza | cisza | cisza | – | 0 s |

## Znane ograniczenia (świadome, do kolejnych etapów)

1. **Poniżej częstotliwości Schroedera** (ok. 100 Hz w małym studiu) model geometryczny nie oddaje modów. EDT 63 Hz w małym studiu (0,21 s)
   jest więc niewiarygodne. Mody wejdą do dźwięku w etapie 5.
2. **Pasmo 16 kHz**: T30 z IR jest dłuższy niż z histogramu (0,70 vs 0,45 s w Stone Chamber), bo tłumienie powietrza jest liczone dla
   środka pasma, a filtr analizy obejmuje 11–22 kHz, gdzie tłumienie bardzo się zmienia. Dodatkowo ISO 9613-1 obowiązuje do 10 kHz.
   Do poprawy: drobniejsze pasma (1/3 oktawy) w wysokich częstotliwościach.
3. **Sala koncertowa, 63–125 Hz**: T30 dłuższy niż Sabine (3,7 vs 3,1 s), bo pochłanianie jest skupione na podłodze, a rozpraszanie niskich
   częstotliwości małe. Pole nie jest rozproszone i wzory Sabine/Eyring tu nie obowiązują. To oczekiwane zachowanie, nie błąd.
4. **Materiały** w przykładach są ilustracyjne. Biblioteka z udokumentowanymi danymi to etap 3.
5. **Czas obliczeń** długich pogłosów (Stone Chamber, 15 s IR) to ok. 19 s. Wymaga optymalizacji przed wtyczką (podgląd o niższej jakości,
   szybsza synteza). Nie dotyczy wątku audio.
6. **Kierunkowość** źródła i mikrofonów: na razie dookólne.

## Błąd znaleziony i naprawiony w trakcie etapu

Przy rozpraszaniu silnie zależnym od pasma (np. 0,1 na 63 Hz i 0,6 na 4 kHz) jeden zestaw promieni z wagami energii dawał zbyt szybki
zanik w pasmach o małym rozpraszaniu (T30 63 Hz: 1,1 s zamiast ok. 11,9 s). Przyczyna: wagi daleko od 1 powodują dryf energii pojedynczych
promieni. Naprawa: pasma o podobnym rozpraszaniu są grupowane, a każda grupa ma własne promienie. Dodany test regresji.

## Jak odsłuchać

Pliki w `demo/` każdej sceny: `*_dry.wav` (sucho) i `*_wet.wav` (sam pogłos, 100 % wet, normalizacja −1 dBFS).
Plik `ir.wav` można też załadować do dowolnego splotowego pogłosu w DAW (stereo, 48 kHz, 32-bit float).
