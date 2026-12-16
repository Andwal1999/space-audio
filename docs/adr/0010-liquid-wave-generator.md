# ADR 0010: Generator fal Liquid Wave (modulacja pogłosu w czasie rzeczywistym)

Data: 2026-12-16. Stan: przyjęta (implementacja w tej gałęzi).

## Problem

Andrzej zamówił moduł generujący fale inspirowane zjawiskami w cieczach (sinusoida, fala koncentryczna,
zmarszczki, fala uderzeniowa, interferencja, turbulencja, wir) z parametrami Frequency, Amplitude, Speed, Phase,
Damping, Turbulence; kilka niezależnych źródeł, nakładanie i mieszanie fal, wizualizacja w czasie rzeczywistym
i **modulacja parametrów pogłosu**, bez obciążania wątku audio i bez trzasków.

Pogłos SPACE REVERB to splot z odpowiedzią impulsową liczoną przez symulator. Parametry sceny (wymiary,
materiały, ośrodek, położenia) wymagają nowej symulacji (setki ms do sekund) i podmiany IR z przenikaniem.
Modulowanie ich falą o częstotliwości do 20 Hz jest niemożliwe bez udawania (a każda podmiana IR to koszt CPU).

## Decyzja

1. **Fale jako pole 2D, nie oscylator.** Źródła (do 4) leżą na „basenie” o współrzędnych −1…1. Każde wytwarza falę
   swojego rodzaju; *Speed* to prędkość rozchodzenia się po powierzchni (długość fali = prędkość / częstotliwość),
   więc fala dociera do punktu odczytu z opóźnieniem = odległość / prędkość, a fale kilku źródeł naprawdę
   interferują. Sygnałem modulacji jest wartość powierzchni w **punkcie odczytu** (−1…1). Edytor rysuje to samo
   pole (ta sama funkcja `evaluateField`, ta sama kopia stanu), więc obraz = to, co słychać.
2. **Moduł silnika bez JUCE**: `engine/modulation` (`WaveField`, `WaveModulator`), testy Catch2 `tests/test_wave.cpp`.
3. **Modulowane są tylko parametry działające w czasie rzeczywistym**, próbka po próbce, bez nowej symulacji:
   poziom pogłosu (±24 dB), jasność (półka 1. rzędu TPT 1,5 kHz, ±12 dB), szerokość stereo (M/S 0…2),
   położenie (panorama o stałej mocy), opóźnienie wejścia pogłosu (0…50 ms, interpolacja Hermite'a, zmiana wysokości
   ograniczona płynnie do ±10 % funkcją tanh). Opóźnienie działa **przed** pierścieniem historii wejścia, więc nowe IR
   są „primowane” dokładnie tym, co słyszał pogłos (ADR 0008 nadal obowiązuje).
4. **Czas rzeczywisty**: generator liczy się co 32 próbki (1,5 kHz przy 48 kHz), wartości etapów są interpolowane
   liniowo i wygładzane jednobiegunowo (1 ms) na próbkę. Bez alokacji, blokad i wyjątków. Ustawienia są wygładzane
   (50 ms; częstotliwość i prędkość 300 ms, bo zmieniają fazę w każdym punkcie; położenia 80 ms), zmiana rodzaju fali
   i trybu mieszania to przenikanie 150 ms. Zmarszczki / uderzenia: do 12 aktywnych na źródło, wygaszane płynnie przed
   usunięciem. Szum turbulencji jest okresowy (256), a jego zegary zawijają się bez szwu, więc godziny pracy nie
   psują precyzji.
5. **Wyłączony generator = brak wpływu co do bitu.** Gdy generator jest wyłączony i wszystko wróciło do neutralnych
   wartości, sygnał nie jest dotykany; aktualizowana jest tylko historia linii opóźniającej i stan filtra barwy, żeby
   ponowne włączenie nie odczytało starych próbek (to był znaleziony w testach trzask −40 dB).
6. **Przekaz do edytora**: potrójny bufor (`LatestValue`) ze stanem fal i odczytami etapów, pierścień SPSC z historią
   sygnału; edytor nigdy nie czeka na wątek audio. Gdy audio nie przesuwa fal (generator wyłączony, host zatrzymany),
   edytor animuje własną kopię generatora od ostatniego stanu.
7. **Presety przestrzeni nie zmieniają generatora** (jak Dry/Wet/jakość): to efekt wykonawczy, nie część sali.
   Stan generatora zapisuje się w projekcie DAW (parametry wtyczki, 49 sztuk, grupa „FALE”).

## Odrzucone

- Modulacja parametrów sceny (wymiary, materiały) przez resymulację: przy falach 0,01–20 Hz oznaczałaby ciągłe
  przeliczanie i przenikanie IR; brzmiałoby to jak seria przejść, a nie fala. Może wrócić jako wolna (< 0,1 Hz)
  „morfing sali” w osobnym etapie.
- Modulacja wewnątrz splotu (np. zmienne wzmocnienie partycji): zmienia znaczenie IR w czasie i komplikuje
  primowanie z ADR 0008.

## Konsekwencje

- Koszt CPU: +0,1…+1,8 % budżetu bloku w najcięższym ustawieniu (4 źródła, turbulencja 100 %, 20 Hz, wszystkie cele).
- Fale uderzeniowe i zmarszczki to krótkie impulsy: przy dużej odległości punktu odczytu od źródła słychać je słabiej
  (rozchodzenie się i tłumienie są celowo zachowane).
- Test wtyczki: `SpaceReverbWaveTest --quick | --full [--render DIR --input plik.wav]` (docs/testing.md).

## Kolejność z korektorem (po scaleniu z ADR 0009)

Korekcja wejścia działa przed wszystkim, więc generator (opóźnienie wejścia pogłosu) słyszy już skorygowany sygnał.
Na ścieżce Wet kolejność to: splot → korekcja pogłosu (z odczepami analizatora) → modulacja falami → poziom Wet.
Analizator korekcji pokazuje więc stałą barwę pogłosu, a fale są efektem wykonawczym na jej wierzchu.
W edytorze FALE to trzecia zakładka widoku obok PRZESTRZEŃ (3D) i KOREKCJA (EQ); strona fal ma własny panel.
