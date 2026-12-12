# Raport etapu 5: model hybrydowy (mody + akustyka geometryczna)

Data: 2026-12-12.

## Co powstało

- **Model falowy niskich częstotliwości** (`engine/acoustics/ModalModel`): suma modów własnych prostopadłościanu
  z rozkładem ciśnienia zależnym od położenia źródła i każdego mikrofonu, prędkością dźwięku z wybranego gazu
  i tłumieniem każdego modu od materiałów ścian (przeliczonych dla gazu) i od samego gazu. Mody osiowe i styczne
  zanikają wolniej niż ukośne, jak w prawdziwych salach. Szczegóły i ograniczenia: [ADR 0006](../adr/0006-hybrid-modal-geometric.md).
- **Połączenie z modelem geometrycznym**: poniżej częstotliwości podziału dźwięk z modów, powyżej źródła pozorne
  + ray tracing. Podział zerofazowy, części sumują się dokładnie do 1: dźwięk bezpośredni i wczesne odbicia, wspólne
  dla obu modeli, przechodzą bez zmian, energia nie jest liczona dwa razy. Częstotliwość podziału automatycznie
  2 × Schroeder, 60–250 Hz (np. 82 Hz w sali 24 × 16 × 9 m, 250 Hz w małym studiu).
- **Naprawione schodki w późnym ogonie** (sala 24 × 16 × 9 m): obwiednia ogona wygładzana oknem rosnącym z czasem.
  Przyczyna: nieliczne, długo żyjące promienie biegnące równolegle do pochłaniającego sufitu. Zwiększenie liczby
  promieni 10 × nie usuwało schodków, wygładzanie tak. [ADR 0004](../adr/0004-late-synthesis.md).
- **EDT 2,8 s przy T30 4,5 s w tej sali to fizyka, nie błąd**: gładkie, twarde ściany (rozpraszanie 0,05) i chłonny
  sufit dają zanik dwuspadowy (dźwięk poziomy żyje dłużej). Ta sama sala z rozpraszaniem 0,5 daje EDT ≈ T30 ≈ Eyring
  (1 kHz: T30 1,40 s, EDT 1,45 s, Eyring 1,39 s).
- **Mniejszy przeciek między pasmami w T30**: synteza ogona z przejściami 0,2 oktawy zamiast 0,5. W tej sali 16 kHz:
  T30 0,60 → 0,47 s (Eyring 0,33 s); 8 kHz: 1,26 → 1,16 s.
- **Wtyczka**: model falowy działa automatycznie (szkic i pełna jakość). Panel odpowiedzi (tryb zaawansowany) pokazuje
  mody, które naprawdę są w dźwięku, i częstotliwość podziału.
- **spacecli**: `ir_modal.wav` (część falowa), raport z tabelą modów i ich czasów zaniku; `simulation.waveModel`
  i `simulation.crossoverHz` w scenie JSON. Nowa scena `examples/scenes/hall_24x16x9.json`.

## Testy (analityczne odniesienia)

| Test | Wynik |
| --- | --- |
| Suma modów = suma źródeł pozornych w sztywnej sali (dolnoprzepustowo) | błąd −42 dB przy 3,1 m, −31 dB przy 0,55 m |
| Częstotliwości modów f = c/2L dla powietrza i helu | szczyt widma w ±0,05 Hz |
| Mikrofon na płaszczyźnie węzłowej nie słyszy modu (1,0,0) | > 20 dB ciszej |
| Wzajemność źródło ↔ mikrofon | identyczne (1e−10) |
| Tłumienie: mod ukośny = Eyring, osiowy wolniej, pełne rozpraszanie wyrównuje | zgodne ze wzorem |
| Brak podwójnej energii: sala rozproszona, 8 mikrofonów, hybryda vs sam model geometryczny | 125 Hz −1,0 dB, 250 Hz −0,2 dB, ≥ 500 Hz 0 dB |
| Ogon bez schodków (24 × 16 × 9 m), odchylenie krzywej zaniku od prostej | ≤ 0,83 dB (przed poprawką 1,8 dB) |
| Przeciek pasm: 8 kHz / 16 kHz | +11 % / +20 % (przed: +27 % / +48 %) |

## Wpływ na dźwięk (małe studio 6 × 4 × 3 m, 63 Hz)

Sam model geometryczny: T30 0,52 s, EDT 0,20 s. Hybryda: T30 0,68 s, EDT 0,69 s. Niskie częstotliwości dzwonią
na modach pomieszczenia i zależą od miejsca mikrofonu, jak w prawdziwym małym pokoju.

## Czego model nie robi (uczciwie)

- Częstotliwości modów są dla ścian sztywnych (bez przesunięcia od miękkich absorberów).
- Tłumienie modu dla powierzchni silnie pochłaniających (α > 0,3) i wpływ rozpraszania na mody to szacunki.
- Tylko prostopadłościan; inne kształty w etapie 6.
- Czas obliczeń rośnie o 0,1–1 s (najdłużej w bardzo pogłosowych salach z długą IR).
