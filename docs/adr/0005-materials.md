# ADR 0005: Materiały powierzchni

Data: 2026-12-12. Stan: przyjęta (etap 3).

## Decyzja

1. Moduł `engine/materials` (bez JUCE): definicje materiałów, biblioteka, modele fizyczne i „rozwiązanie”
   materiału dla danego ośrodka (`resolve`). Zależy od `engine/physics` (ośrodek, pomieszczenie).
2. Biblioteka wbudowana to plik danych `data/materials/builtin.json`, wkompilowany w program (CMake zamienia go
   na tablicę bajtów). Każdy materiał ma polską nazwę, opis i źródło danych. Dokumentacja tabel:
   `docs/materials.md` (generowana: `spacecli materials`).
3. Dane pochłaniania pochodzą z tabel M. Vorländera (*Auralization*, Springer 2008, dodatek A) w transkrypcji
   pyroomacoustics (MIT). Pasmo 63 Hz i 16 kHz (oraz 8 kHz, jeśli tabela go nie ma) to powielenie najbliższego pasma,
   oznaczone jako ekstrapolacja. Pozycje bez pomiaru (metal gładki, pochłanianie dyfuzora) oznaczone jako szacunek.
4. Każdy materiał ma zależność od kąta padania i od ośrodka:
   - tabela → równoważna rzeczywista impedancja ściany lokalnie reagującej, dopasowana w każdym paśmie tak, by
     średnia Parisa w powietrzu odniesienia równała się wartości z tabeli; w innym ośrodku ta sama impedancja ściany
     jest odnoszona do ρc tego ośrodka (szacunek);
   - model warstwowy (warstwy porowate Miki 1990 + szczeliny gazowe na sztywnej ścianie) → zespolona impedancja
     liczona dla ρ i c ośrodka, pochłanianie dla każdego kąta i w polu rozproszonym.
   Zależność od kąta jest liczona analitycznie (bez tablicy), żeby zachować ostre maksimum pochłaniania twardych
   ścian przy padaniu prawie stycznym (cos θ = 1/ζ).
5. Rozpraszanie: dane z tabeli (dyfuzory, publiczność) albo szacunek z chropowatości h modelem Kirchhoffa:
   s = 1 − (1 − e^−a)/a, a = (2kh)², z minimum 0,05. k zależy od prędkości dźwięku ośrodka.
6. Źródła pozorne używają pochłaniania dla rzeczywistego kąta każdego odbicia, ray tracing dla kąta trafienia
   promienia. Sabine i Eyring używają średniej Parisa, więc wszystkie trzy opisują te same straty energii.
7. Scena może podać materiał z biblioteki (`"material": "concrete_rough"`), materiał własny (obiekt JSON)
   albo współczynniki wprost (jak w etapie 2, bez zależności od kąta i ośrodka).

## Ograniczenia (świadome)

- Ściany lokalnie reagujące: dla absorberów ze szczeliną powietrzną za warstwą to przybliżenie (w rzeczywistości
  reagują rozciągle, zależność od kąta jest inna).
- Model Miki dopasowano do pomiarów w powietrzu; w innych gazach jest szacunkiem (lepkość gazu nie jest jeszcze
  uwzględniona, dla helu różnica lepkości wobec powietrza to ok. 8 %).
- Pochłanianie tabelaryczne to wartości sabinowskie z pomiaru w komorze pogłosowej, a nie z definicji Parisa;
  różnica jest typowym, znanym błędem tych danych.
- Wielowarstwowe materiały tabelaryczne (np. tynk na cegle) nie są składane z tabel: tabela opisuje gotowy układ.
  Warstwy składa się tylko w modelu fizycznym.
