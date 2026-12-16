# Ograniczenia modeli

SPACE REVERB nie twierdzi, że jest dokładniejszy, niż pozwalają użyte modele. Ważne ograniczenia obecnej wersji:

- **Metoda (model hybrydowy):** wczesne odbicia liczone są metodą źródeł pozornych (dokładnie dla odbić lustrzanych
  od płaskich ścian), dalszy pogłos śledzeniem promieni (ray tracing) w 9 pasmach. Poniżej częstotliwości podziału
  (60–250 Hz, zależnie od sali) dźwięk tworzy model falowy: mody własne sali (fale stojące). Oba modele łączy
  łagodne przejście bez podwójnego liczenia energii. Dyfrakcji na krawędziach nie modelujemy.
- **Mody a kształt:** mody są dokładne dla prostopadłościanu i sześcianu (przy ścianach sztywnych, tłumienie z pochłaniania
  ścian jest oszacowaniem, mniej dokładnym przy bardzo pochłaniających ścianach). Dla innych kształtów mody są
  **przybliżone** równoważnym prostopadłościanem o tej samej kubaturze i proporcjach; program to oznacza.
- **Kształty:** 13 gotowych kształtów; własnych geometrii (np. z pliku 3D) jeszcze nie ma. Zakrzywione powierzchnie są
  przybliżone siatką trójkątów.
- **Materiały:** dane z pomiarów w powietrzu, w pasmach oktawowych. Pasma 63 Hz i 16 kHz są często dopisane z sąsiednich
  pasm. Rozpraszanie bez danych pomiarowych jest szacowane z chropowatości.
- **Gazy:** pochłanianie w innych gazach niż powietrze jest szacowane; nie modelujemy dyspersji ani strat w warstwie
  przyściennej przy bardzo niskim ciśnieniu. Ośrodek jest jednorodny (jeden gaz lub mieszanina w całej sali).
- **Ciecze:** ściany w cieczy są liczone jako gruba warstwa materiału o typowych właściwościach (szacunek); kwasy mają
  stałe właściwości z jednego pomiaru. Szczegóły w rozdziale „Gazy, próżnia i ciecze”.
- **Mikrofony:** para AB mikrofonów dookólnych. Gdy mikrofon stoi bardzo blisko ściany, późny pogłos w tym miejscu
  jest mniej dokładny (program to zgłasza).
- **Długość pogłosu:** odpowiedź impulsowa ma najwyżej 15 s (dłuższy ogon jest łagodnie wygaszany w ostatniej sekundzie).
- **Tryb KREATYWNY** z definicji nie jest symulacją fizyczną; wszystko powyżej dotyczy trybu FIZYCZNEGO.

Każda uwaga silnika o przekroczeniu zakresu modelu pojawia się w pasku stanu („uwagi: N”).
