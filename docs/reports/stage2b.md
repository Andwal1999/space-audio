# Raport etapu 2b: prosta wtyczka VST3 / Standalone

Data: 2026-12-12. Linux x64 (GCC 13.3, JUCE 9.0.7). Windows: budowanie, testy i pluginval w CI (GitHub Actions).

## Co działa

- Wtyczka SPACE REVERB (VST3 + Standalone), edytor ogólny JUCE z linią statusu silnika.
- Splot w czasie rzeczywistym `engine/render/Convolver`: FIR dla pierwszych 128 próbek, partycje 128 do 8192 próbek,
  partycje 4096 dla reszty z pracą rozłożoną równomiernie (brak skoków CPU). **Latencja 0 próbek.**
- Symulacja w osobnym wątku: 200 ms po ostatniej zmianie szkic (4000 promieni), potem pełna jakość (30 000 promieni).
- Przekazanie do wątku audio przez wskaźnik atomowy, przenikanie 150 ms, zwalnianie pamięci poza wątkiem audio.
- Próżnia: tor symulowany daje dokładną ciszę, Dry pozostaje, w statusie komunikat (pomarańczowy).
- Zapis i odczyt stanu w projekcie DAW (parametry APVTS), automatyzacja wszystkich parametrów.

## Wyniki testów

| Test | Wynik |
| --- | --- |
| Splot czasu rzeczywistego = splot offline (IR 100–50 000 próbek, bloki hosta 1, 64, 333, 1024) | błąd względny < 1e-4, latencja 0 |
| Obciążenie CPU splotu, IR 15 s, 48 kHz | ok. 2 % jednego rdzenia na kanał; najgorszy blok 256 próbek 0,25 ms (budżet 5,33 ms) |
| pluginval, poziom 5 (bez testów GUI), Linux | SUCCESS, 0 błędów |
| Test dymny: pogłos po impulsie, zanik, próżnia = 0, ponowna symulacja po zmianie pomieszczenia, brak NaN | wszystko OK |
| 23 testy silnika | wszystkie przechodzą |

## Ograniczenia

1. Zmiana parametrów w czasie odtwarzania: przy przenikaniu nowy splot nie zna wcześniejszego sygnału, więc ogon pogłosu
   sprzed zmiany zanika w 150 ms. Przy ciągłej automatyzacji geometrii słychać kroki. Planowane: ścieżka wczesnych odbić
   na liniach opóźniających (płynny ruch źródła/słuchacza) i dłuższe przenikanie ogona.
2. Pełna symulacja długich pogłosów trwa do kilkunastu sekund (w tle; dźwięk płynie dalej ze starą IR).
3. Interfejs to edytor ogólny JUCE, parametry po angielsku. Docelowy GUI z widokiem 3D to etap 7.
4. Materiały poglądowe (etap 3), tylko powietrze i próżnia (etap 4), mody niskich częstotliwości (etap 5).
5. Wersji Windows nie da się zbudować w tym środowisku (Linux). Budują ją CI; pierwszy test w DAW wykona Andrzej.
