# Etap 6: kształty sal 3D

Data: 2026-12-12. Decyzje i ograniczenia: [ADR 0007](../adr/0007-room-shapes.md).

## Co jest zrobione

- Nowy moduł silnika `engine/geometry` (bez JUCE): zamknięta siatka trójkątów wnętrza sali z BVH, testem „wewnątrz”,
  odległością do ścian i kubaturą. Gotowy na własne geometrie w przyszłości.
- 13 kształtów w trzech rodzinach (płynne zmiany suwakami w obrębie rodziny):
  prostopadłościan, sześcian, nieregularny (ściany nierównoległe, pochylony sufit), zaokrąglone narożniki;
  sala ze sklepieniem, tunel, katedra (bazylika z nawami bocznymi), sala koncertowa z balkonami, hala przemysłowa (dach szedowy);
  walec, kopuła, elipsoida, kula.
- Parametry: długość, szerokość, wysokość, promień zaokrąglenia, odchylenie ścian, pochylenie sufitu, wysokość sklepienia/dachu,
  krzywizna sklepienia. Kubatura i powierzchnia liczone z siatki (widok 3D, panel POMIESZCZENIE, raport).
- Geometria naprawdę liczy dźwięk:
  - wczesne odbicia: źródła pozorne na płaskich ścianach siatki z pełnym sprawdzeniem ścieżek (bryły wklęsłe też);
  - ray tracing na siatce, na powierzchniach zakrzywionych z gładkimi normalnymi (skupianie przez sklepienia i kopuły);
  - echa od powierzchni zakrzywionych renderowane jako dyskretne impulsy, nie szum;
  - Sabine/Eyring, długość IR i częstotliwość podziału z kubatury i pól powierzchni siatki.
- Mody (model falowy, etap 5): dokładne tylko dla prostopadłościanu i sześcianu. Dla innych kształtów **przybliżenie**
  równoważnym prostopadłościanem (ta sama kubatura i proporcje) – oznaczone w panelu, w liście modów i w uwagach symulacji.
- Wtyczka: wybór kształtu i jego suwaki w zakładce POMIESZCZENIE (pokazują się tylko suwaki danego kształtu), widok 3D rysuje
  prawdziwą siatkę z jasnością zależną od materiału, ścieżki odbić z punktami odbić silnika, źródło i mikrofony są
  automatycznie trzymane wewnątrz brył, które nie wypełniają swojego prostopadłościanu (kopuła, kula...). Wszystko po polsku.

## Weryfikacja (testy `[geometry]`)

| Test | Wynik |
| --- | --- |
| Siatka prostopadłościanu = prostopadłościan (kubatura, pola, odległości) | dokładnie |
| Kubatury kształtów vs wzory analityczne | 0 % (płaskie) do 1,2 % (kula, elipsoida, podział na fragmenty) |
| Każdy kształt zamknięty, normalne do środka, punkt w środku | tak, 13/13 |
| Źródła pozorne na siatce = analityczne Allen–Berkley (rząd 3) | identyczne czasy i amplitudy (1e-9) |
| Ray tracing na siatce vs ray tracer prostopadłościanu | energia w granicach 5 % |
| T30 (1 kHz) vs Eyring przy ścianach rozpraszających (s = 0,7), 11 kształtów | w granicach 25 % |
| Kopuła półkulista, źródło i mikrofon przy środku podłogi | skupione echo po ~2R/c, ponad 2× silniejsze niż z płaskiego lustra |
| Balkon zasłania linię widzenia (bryła wklęsła) | tak |

## Czas obliczeń (pełna jakość, 30 000 promieni, 3 wątki)

Prostopadłościenne i sklepione: 1,2–2,1 s (jak prostopadłościan, 1,4 s). Walec 3 s, kopuła 4 s, elipsoida i kula 5 s
(dużo trójkątów). Szkic we wtyczce jest gotowy wcześniej.

## Pliki do odsłuchu (`etap6-ksztalty/`)

Ten sam materiał we wszystkich salach: ściany i sklepienia z tynku wapiennego, na podłodze widownia. Źródło i mikrofony AB
na wysokości ~1,6 m. Wymiary: patrz `report.md` w każdym folderze.

Na co zwrócić uwagę:
- **kopuła i kula**: skupione echa od sklepienia (kula brzmi „metalicznie” i długo, bo jest bardzo nierozpraszająca – to fizyka,
  nie błąd); EDT kuli ≈ T30;
- **tunel**: szybkie, gęste odbicia między ścianami i łukiem, krótszy pogłos;
- **katedra i sala koncertowa**: duża kubatura, odbicia od naw bocznych / balkonów;
- **nieregularny vs prostopadłościan**: mniej echa trzepoczącego.

We wszystkich salach T30 jest wyraźnie dłuższy niż Eyring: cała absorpcja jest na podłodze, a gładkie tynkowane ściany
słabo rozpraszają, więc dźwięk krążący poziomo zanika wolno (ten sam efekt co w etapie 5, fizyczny).
