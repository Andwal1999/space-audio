# ADR 0008: Splot bez skoków CPU i podmiana IR bez trzasków

Data: 2026-12-12. Stan: przyjęta (poprawki jakości po testach z PR #9).

## Problem

Testy jakości wtyczki (PR #9) wykazały:

1. **Ciche trzaski przy każdej podmianie IR** (zmiana sali, ośrodka, ruch słuchacza o 1 cm, przełączenie jakości):
   składowe > 8 kHz ok. −37…−44 dB względem sygnału, 20–150 ms po dostawie nowej IR. Nowy splot startował bez
   historii wejścia, więc jego wyjście zaczynało się od „włączenia” sygnału, a każde odbicie odtwarzało ten początek
   jako trzask. Przenikanie 80 ms jest krótsze niż IR, więc późne odbicia już go nie maskowały.
2. **Skoki CPU przy małym buforze i wysokim próbkowaniu**: p99,9 czasu bloku do 192 % (pokój domyślny, 192 kHz,
   bufor 32) i 386 % (IR 15 s). Przyczyna: na granicy bloku 4096 próbek liczone były dwie FFT 8192 punktów
   w jednym wywołaniu, a mnożenie widm ogona przypadało tylko na co czwarty blok 32 próbek.
3. **Brak ostrzeżenia o obcięciu IR na 15 s**: `decayTimeToLevel` całkował obcięty histogram, który zawsze „osiąga”
   −60 dB tuż przed końcem.

## Decyzja

- **Splot nierównomiernie podzielony** (`engine/render/Convolver`): FIR 128 + etap B = 128 (jak dotąd) oraz etapy
  „rozłożone” o partycjach 1024, 8192, 32768. Etap o partycji S ma S próbek zapasu między końcem okna wejściowego
  a pierwszą próbką wyjścia, więc całą jego pracę dla jednego okna (FFT w przód, mnożenie wszystkich partycji,
  FFT odwrotna) da się pociąć na małe kroki: równa porcja co 32 próbki (`kTick`). FFT ma wznawialne motylki
  (`FFTPlan::runButterflies`). Zero opóźnienia, zero alokacji i blokad w wątku audio; na granicy bloku nie ma już
  dużej FFT. Większe partycje dla długich IR zmniejszają też średni koszt (IR 15 s przy 192 kHz: średnio 50 % → ok. 15 %
  czasu bloku na tej maszynie testowej).
- **Rozgrzanie nowego splotu historią wejścia**: wątek audio zapisuje wejście splotu (mono) do bufora pierścieniowego
  (≥ 18 s, bez blokad; indeks bezwzględny `written`). Wątek symulacji czyta ostatnie `primeLength()` próbek i wywołuje
  `Convolver::prime()` (starsze próbki tylko wypełniają linie opóźniające w dziedzinie częstotliwości, więc jest to
  tanie), czeka, aż wątek audio skończy poprzednie przenikanie, dogania bieżące wejście i dopiero wtedy przekazuje zestaw.
  Wątek audio domyka resztę różnicy (najwyżej 2 × blok na blok, offline od razu) i zaczyna przenikanie 80 ms między dwoma
  splotami w stanie ustalonym: nie ma czego „włączać”, więc nie ma trzasku. Wynik: −93…−95 dB (kryterium < −60 dB).
- **Obcięcie na 15 s**: do całkowitej energii w krzywej Schroedera dochodzi energia po końcu histogramu, ekstrapolowana
  z nachylenia zaniku ostatnich 40 % (`energyBeyondEnd`); tak samo dla modów dzwoniących dłużej niż limit (najwolniejszy
  mod). Ostrzeżenie trafia do `SimulationResult::warnings`, a interfejs pokazuje je wprost na pasku stanu
  (pomarańczowe „POGŁOS DŁUŻSZY NIŻ 15 s: ogon obcięty na 15 s”) i w podpowiedzi.

## Poza zakresem

- **Pre-ringing** (sygnał mokry ok. −20 dB 1–10 ms przed dźwiękiem bezpośrednim, wynik liniowo-fazowego renderowania
  odbić): świadomy kompromis, do rozstrzygnięcia po odsłuchu.
