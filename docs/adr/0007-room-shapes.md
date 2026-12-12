# ADR 0007: Kształty sal: siatka trójkątów, źródła pozorne na płaskich ścianach, ray tracing z gładkimi normalnymi

Data: 2026-12-12. Stan: przyjęta (etap 6).

## Decyzja

- **Osobny moduł `engine/geometry`** (bez JUCE): `RoomMesh` to zamknięta siatka trójkątów wnętrza sali z BVH (podział SAH),
  testem „wewnątrz” (parzystość przecięć, 3 kierunki), odległością do powierzchni i automatyczną orientacją normalnych do środka
  (działa też dla brył wklęsłych). Każda przyszła geometria własna to po prostu inna `RoomMesh`.
- **13 kształtów w 3 rodzinach** (`RoomShape.h`), każda rodzina ma jeden generator i zmienia się płynnie swoimi suwakami:
  - prostopadłościenne: prostopadłościan, sześcian, nieregularny (ściany boczne odchylone, sufit pochylony), zaokrąglone narożniki;
  - przekrój wyciągnięty wzdłuż sali: sala ze sklepieniem, tunel, katedra (bazylika: nawa główna ze sklepieniem i niższe nawy
    boczne), sala koncertowa (balkony po bokach, płytkie sklepienie), hala przemysłowa (dach szedowy);
  - bryły obrotowe o eliptycznym rzucie: walec, kopuła, elipsoida, kula.
  Krzywizna sklepienia/kopuły: superelipsa |x|^p + |z/h|^p = 1, p = 1 + krzywizna (p = 1 prosto: dach dwuspadowy, stożek;
  p = 2 łuk eliptyczny). Zmiana rodziny to skok (płynne przejścia między rodzinami należą do trybu Creative).
- **Prostopadłościan i sześcian** zostają na dokładnym modelu analitycznym (Allen–Berkley, mody analityczne). Kształt nieregularny
  z zerowymi kątami daje identyczny wynik na siatce (test).
- **Materiały**: sześć gniazd jak dotąd (ściany x0, x1, y0, y1, podłoga, sufit). Każdy trójkąt dostaje gniazdo po kierunku swojej
  normalnej: w górę = podłoga, w dół (sklepienia, kopuły, spody balkonów) = sufit, reszta = najbliższy kierunek ściany.
- **Wczesne odbicia**: źródła pozorne na płaskich ścianach siatki do rzędu N, każda ścieżka sprawdzana (punkt odbicia wewnątrz
  ściany, odcinki bez przeszkód), więc metoda jest dokładna także dla brył wklęsłych (balkony, nawy boczne).
- **Powierzchnie zakrzywione**: ray tracing z gładkimi (interpolowanymi) normalnymi, więc skupianie przez sklepienia i kopuły
  powstaje samo. Ścieżki czysto lustrzane rzędu ≤ N, które dotknęły powierzchni zakrzywionej, są spójnymi echami: zamiast do
  histogramu (szum) trafiają jako dyskretne impulsy (energia z okien 0,25 ms, czas średni ważony energią). Brak podwójnego
  liczenia: ray tracer pomija dokładnie te ścieżki, które liczą źródła pozorne (lustrzane, rząd ≤ N, tylko płaskie ściany).
- **Mody (model falowy)** dla kształtów innych niż prostopadłościan: **przybliżenie** równoważnym prostopadłościanem o tej samej
  kubaturze i proporcjach obwiedni, z tymi samymi materiałami. Zgadza się gęstość modów i rząd wielkości tłumienia, nie zgadzają
  się dokładne częstotliwości i kształty modów bryły. Oznaczone w raporcie, w interfejsie i w uwagach symulacji.
- **Szacunki dyfuzyjne** (Sabine, Eyring, długość IR, częstotliwość podziału): z kubatury i pól gniazd siatki.

## Ograniczenia

- Brak dyfrakcji: krawędzie balkonów i filarów nie uginają dźwięku; zasłonięty dźwięk bezpośredni po prostu znika.
- Krzywizny są podzielone na płaskie fragmenty (48 segmentów wokół, 24 na łuk); kubatura kuli/elipsoidy wychodzi ~1 % mniejsza.
- Echo z powierzchni zakrzywionej jest rozmyte na czas przelotu przez detektor (2r/c, kilka ms) i ma szum statystyczny
  ray tracingu; przy małej liczbie promieni (szkic) jest słabsze i bardziej poszarpane.
- Ray tracing w bryłach o wielu trójkątach (kopuła, elipsoida, kula) jest 2–3 razy wolniejszy niż w prostopadłościanie.
- Mody brył innych niż prostopadłościan to przybliżenie (patrz wyżej). Następny krok: numeryczne mody (MES/FDTD) dla niskich
  częstotliwości albo analityczne mody kuli i walca kołowego.

## Odrzucone

- Źródła pozorne na fragmentach powierzchni zakrzywionych: dawałyby echa tylko tam, gdzie akurat trafi fragment, i złe amplitudy
  (płaskie lustro zamiast zwierciadła wklęsłego).
- Udawanie modów (np. mody prostopadłościanu bez oznaczenia): niezgodne z zasadą „nie deklaruj dokładności, której model nie ma”.
