# ADR 0004: Synteza późnego pogłosu z histogramu energii

Data: 2026-12-12. Stan: przyjęta.

Histogram energii z ray tracingu nie jest dźwiękiem. Sygnał powstaje z sekwencji impulsów ±1 o rozkładzie Poissona,
której gęstość rośnie jak 4πc³t²/V (ograniczona do 500–20000/s), dzielonej na pasma oktawowe. Obwiednia każdego pasma
(wygładzona ~10 ms) jest dopasowana do histogramu. Drobna struktura pozostaje losowa, jak w polu rozproszonym prawdziwej sali.

Bank filtrów: zerofazowe przejścia cos² na osi logarytmicznej; maski sumują się dokładnie do 1 (idealna rekonstrukcja).
Synteza używa przejść szerokości 0,5 oktawy, analiza 0,2 oktawy.
