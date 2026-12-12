# Ograniczenia modeli

SPACE REVERB nie twierdzi, że jest dokładniejszy, niż pozwalają użyte modele. Ważne ograniczenia obecnej wersji:

- **Kształt sali:** tylko prostopadłościan (inne kształty w przygotowaniu).
- **Metoda:** wczesne odbicia liczone są metodą źródeł pozornych (dokładnie dla odbić lustrzanych), dalszy pogłos
  metodą śledzenia promieni (ray tracing) w 9 pasmach. To akustyka geometryczna: najlepiej opisuje średnie i wysokie
  częstotliwości. Zjawiska falowe (dyfrakcja, fale stojące) na niskich częstotliwościach są przybliżone.
- **Mody pomieszczenia:** model falowy niskich częstotliwości (mody własne) jest w przygotowaniu; wykres modów
  w trybie ZAAWANSOWANY ma charakter informacyjny, dopóki opis tego rozdziału nie mówi inaczej.
- **Materiały:** dane z pomiarów w powietrzu, w pasmach oktawowych. Pasma 63 Hz i 16 kHz są często dopisane z sąsiednich
  pasm. Rozpraszanie bez danych pomiarowych jest szacowane z chropowatości.
- **Gazy:** pochłanianie w innych gazach niż powietrze jest szacowane; nie modelujemy dyspersji ani strat w warstwie
  przyściennej przy bardzo niskim ciśnieniu. Ośrodek jest jednorodny (jeden gaz lub mieszanina w całej sali).
- **Mikrofony:** para AB mikrofonów dookólnych. Gdy mikrofon stoi bardzo blisko ściany, późny pogłos w tym miejscu
  jest mniej dokładny (program to zgłasza).
- **Długość pogłosu:** odpowiedź impulsowa ma najwyżej 15 s.

Każda uwaga silnika o przekroczeniu zakresu modelu pojawia się w pasku stanu („uwagi: N”).
