# ADR 0006: Model hybrydowy: mody własne poniżej podziału, akustyka geometryczna powyżej

Data: 2026-12-12. Stan: przyjęta (etap 5).

## Decyzja

Odpowiedź impulsowa = mody · LP(f) + (źródła pozorne + ray tracing) · HP(f), gdzie LP + HP = 1 (zerofazowy podział cos²
szerokości 0,5 oktawy na osi logarytmicznej, `space/core/Crossover.h`).

- **Częstotliwość podziału**: automatycznie 2 × częstotliwość Schroedera (z najdłuższego czasu Eyringa w pasmach
  63–250 Hz), ograniczona do 60–250 Hz. Można ją podać w scenie (`simulation.crossoverHz`). `waveModel: false` wyłącza model falowy.
- **Model falowy** (`engine/acoustics/ModalModel`): suma modów prostopadłościanu. Kształty i częstotliwości: rozwiązanie
  analityczne dla ścian sztywnych, prędkość dźwięku z aktualnego ośrodka (hel przesuwa mody w górę). Źródło punktowe
  i każdy mikrofon w swoim miejscu (węzły, strzałki, różnice między mikrofonami L i R). Kalibracja jak w źródłach pozornych:
  dźwięk bezpośredni 1/d.
- **Tłumienie modu** (Morse i Ingard 1968; Kuttruff, *Room Acoustics*, rozdz. 3), pierwszy rząd w admitancji ściany:
  δ = c/(8V) · Σ a_w S_w ε_w + c·m(f)/2, a_w = −ln(1−α_w), ε_w = 1 gdy mod zmienia się wzdłuż normalnej ściany, ½ gdy nie
  (ściana spotykana stycznie). Mod ukośny zanika jak w Eyringu, osiowy i styczny wolniej. α_w to pochłanianie materiału
  przeliczone dla aktualnego ośrodka (etapy 3–4), m to tłumienie w gazie.
- **Rozpraszanie** sprzęga mody i zbliża ich zanik do pola rozproszonego. Szacunek: suma mieszana współczynnikiem
  rozpraszania ważonym powierzchnią, s = 0 daje wynik Morse’a, s = 1 zanik Eyringa dla każdego modu. Ta sama wielkość
  czyni model geometryczny rozproszonym, więc oba modele zgadzają się co do zaniku przy podziale.
- **Mod (0,0,0) pominięty**: źródło monopolowe pompujące objętość do zamkniętego pudła podnosi ciśnienie statyczne
  liniowo w czasie; prawdziwe źródła nie wprowadzają objętości netto.
- **Obliczenia**: dla każdego modu widmo obciętego (na długości IR) tłumionego sinusa w postaci zamkniętej, liczone
  tylko na częstotliwościach poniżej krawędzi LP, potem jedna odwrotna FFT. Brak aliasingu w czasie i w częstotliwości.
  Mody do 1,5 × krawędzi: w każdym prążku FFT. Wyższe (do 3–8 × krawędzi, ile pozwala budżet) dają poniżej podziału
  tylko gładką odpowiedź poza rezonansem: liczona na siatce 514 punktów i interpolowana (czynnik e^{−iωT} dokładnie).
- **Długość IR**: mody niskie mogą dzwonić dłużej niż ogon geometryczny (np. mody osiowe między twardymi ścianami);
  IR kończy się 50 ms po punkcie, w którym pozostała energia całości spadła o 60 dB (maks. 15 s).

## Dlaczego podział sumujący się amplitudowo do 1

Dźwięk bezpośredni i wczesne odbicia w obu modelach są tym samym sygnałem (w sztywnej sali suma modów i suma źródeł
pozornych są identyczne, sprawdzone testem do −42 dB w odległości 3 m). Dla takich składowych LP + HP = 1 odtwarza je
dokładnie, a zerofazowe dzwonienie filtrów się znosi. Późne ogony obu modeli są od siebie niezależne, więc w paśmie
przejścia ich oczekiwana energia to LP² + HP²: od −3 dB w środku do 0 dB na krawędziach, średnio −1,25 dB w obrębie
tego pół oktawy. Test „Hybrid model: no double counting” sprawdza w sali rozproszonej, uśrednionej po 8 mikrofonach,
że energia w pasmach oktawowych zgadza się z samym modelem geometrycznym (125 Hz: −1,0 dB; 250 Hz: −0,2 dB;
od 500 Hz bez zmian).

## Ograniczenia (nie deklarujemy więcej)

- Częstotliwości modów są dla ścian sztywnych: brak przesunięcia od reaktancji ścian (dla miękkich, grubych
  absorberów rzeczywiste mody leżą niżej).
- Tłumienie jest pierwszego rzędu w admitancji: dla powierzchni silnie pochłaniających (α > ~0,3) to szacunek.
- Brak sprzężenia modów przez nierównomiernie rozłożone pochłanianie; wpływ rozpraszania to szacunek opisany wyżej.
- Źródło i mikrofon są punktowe i wszechkierunkowe (jak w całym silniku do etapu kierunkowości).
- Tylko prostopadłościan. Inne kształty (etap 6) wymagają modów numerycznych lub analitycznych dla kuli i walca.
- Obcięcie sumy modów: poza rezonansem brakuje modów powyżej f_max; błąd rośnie blisko źródła
  (w teście: −31 dB przy 0,55 m, −42 dB przy 3,1 m dla f_max = 3 × krawędź).
