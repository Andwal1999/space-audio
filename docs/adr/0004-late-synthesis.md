# ADR 0004: Synteza późnego pogłosu z histogramu energii

Data: 2026-12-12. Stan: przyjęta.

Histogram energii z ray tracingu nie jest dźwiękiem. Sygnał powstaje z sekwencji impulsów ±1 o rozkładzie Poissona,
której gęstość rośnie jak 4πc³t²/V (ograniczona do 500–20000/s), dzielonej na pasma oktawowe. Obwiednia każdego pasma
(wygładzona ~10 ms) jest dopasowana do histogramu. Drobna struktura pozostaje losowa, jak w polu rozproszonym prawdziwej sali.

Bank filtrów: zerofazowe przejścia cos² na osi logarytmicznej; maski sumują się dokładnie do 1 (idealna rekonstrukcja).
Synteza używa przejść szerokości 0,5 oktawy, analiza 0,2 oktawy.

## Zmiany w etapie 5 (2026-12-12)

- **Przejścia 0,2 oktawy w syntezie ogona** (wcześniej 0,5). Przy 0,5 okt. wolno zanikające pasmo przeciekało do
  sąsiedniego i zawyżało jego T30: w teście z zanikami 4 kHz = 2,7 s, 8 kHz = 1,2 s, 16 kHz = 0,45 s wynik był
  8 kHz +27 %, 16 kHz +48 %; teraz +11 % i +20 %. Reszta pochodzi z samych filtrów analizy oktawowej (prawdziwy pomiar
  oktawowy takiego zaniku pokazuje to samo). Źródła pozorne nadal używają przejść 0,5 okt. (krótsze dzwonienie).
- **Wygładzanie obwiedni rosnące z czasem**: okno 10 % czasu (min. 10 ms) zamiast stałych 10 ms. Późno w zaniku
  do mikrofonu docierają nieliczne, długo żyjące promienie (np. dźwięk biegnący równolegle do pochłaniającego sufitu,
  który trafia w niego tylko pod kątem ślizgowym); ich pojedyncze trafienia dawały schodki 5–10 dB w krzywej zaniku.
  Dla zaniku wykładniczego okno o szerokości W tylko skaluje poziom o sinh(aW/2)/(aW/2): przy W = 0,1 t zmiana T30
  jest poniżej 1 %. Test „Late tail decays without steps” (sala 24 × 16 × 9 m).
