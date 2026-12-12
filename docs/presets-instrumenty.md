# Biblioteka presetów instrumentalnych (etap 11)

55 presetów do produkcji muzycznej w 8 kategoriach, w pliku `data/presets/instrumenty.json`. Biblioteka korzysta wyłącznie
z istniejących parametrów wtyczki (kształt i wymiary sali, materiał każdej powierzchni, ośrodek, temperatura, wilgotność,
położenie źródła i mikrofonów, rozstaw mikrofonów, a w trybie KREATYWNYM jego 10 suwaków). Kod DSP, interfejs
i 25 wcześniejszych presetów są bez zmian. Jedyne zmiany w kodzie: wczytanie drugiego pliku biblioteki, pole
`purpose` (pokazywane w podpowiedzi pod opisem) i opcje `--filter` / `--json` narzędzia `SpaceReverbPresetRender`.

## Kategorie

| Kategoria | Presety |
|---|---|
| Wokal męski | Studio, Intimate, Warm Plate, Modern Pop, Large Hall, Deep Space |
| Wokal żeński | Studio, Air, Intimate, Warm Plate, Dream Hall, Modern Pop |
| Perkusja | Snare – Classic Room / Vintage Plate / Big Arena, Kick – Tight Room, Toms – Studio Room, Drum Kit – Live Room / Large Hall, Cymbals – Smooth Space, Percussion – Small Room |
| Gitary | Electric Guitar – Studio Room / Vintage Plate / Ambient / Large Hall / Clean Space, Acoustic Guitar – Natural Room / Warm Studio / Wide Hall, Guitar Solo – Sustain Space |
| Bas | Bass – Tight Room / Studio Ambience / Warm Space, Synth Bass – Deep Space |
| Klawisze i fortepian | Piano – Concert Hall / Studio Room / Intimate, Electric Piano – Vintage Room / Warm Plate, Synthesizer – Wide Space, Synth Pad – Dream Space, Organ – Large Hall |
| Smyczki i orkiestra | Violin – Chamber, Cello – Warm Hall, String Section – Concert Hall, Orchestra – Large Hall, Choir – Cathedral |
| Efekty specjalne | Infinite Space, Deep Universe, Floating Atmosphere, Dream Machine, Frozen Space, Cosmic Reflection, Endless Hall, Experimental Texture |

36 presetów działa w trybie FIZYCZNYM (prawdziwe sale), 19 w trybie KREATYWNYM (wszystkie efekty specjalne, „plate”,
„Modern Pop”, „Air”, przestrzenie ambientowe).

## Jak powstały

1. **Cel dla każdego presetu**: czas pogłosu w środku pasma, stosunek dołu (125 Hz) i góry (4 kHz) do środka, opóźnienie
   startu pogłosu, szerokość. Przykłady zasad: wokal męski ma krótszy dół niż środek (nie zamula 150-300 Hz), żeński jaśniejszą
   górę; bas i stopa mają krótki dół; werbel krótkie opóźnienie i gęste wczesne odbicia; sale klasyczne ciepły (dłuższy) dół.
2. **Dobór materiałów i rozmiaru**: model Eyringa (pochłanianie materiałów, ISO 9613-1, przekształcenia trybu KREATYWNEGO)
   skalibrowany pomiarem silnika proponował warianty (`tools/presets/tune.py`); każdy wariant był **symulowany w silniku
   i mierzony** (`tools/presets/analyse.py`), wybierany był najlepszy, a rozmiar sali lub wydłużenie dostrajane. Łącznie
   ok. 850 zmierzonych wariantów. Warianty z nierównym zanikiem między pasmami, trzepotaniem lub dzwoniącymi modami odpadały.
3. **Sprawdzenie na materiale audio** (`tools/presets/odsluch.py`): miks Dry 0 dB + Wet liczony jak we wtyczce (stereo Dry +
   suma mono splatana z odpowiedzią L/P) na nagraniach (mowa męska i żeńska, śpiew, werbel, fortepian, orkiestra smyczkowa;
   licencje CC/domena publiczna) i instrumentach syntetycznych; szczyty, czytelność, atak, mono.

**Pre-delay**: wtyczka nie ma osobnego suwaka. Pogłos startuje z opóźnieniem równym drodze dźwięku od źródła do mikrofonów
(sygnał Dry nie jest opóźniany), więc presety ustawiają „pre-delay” odległością źródła od słuchacza (kolumna „start”).

**Sugerowany Wet**: presety nie zmieniają Dry/Wet (zasada systemu presetów), a energia odpowiedzi różni się między salami
o ponad 30 dB. Dlatego każdy preset podaje w przeznaczeniu sugerowany Wet (przy Dry 0 dB), dobrany tak, by pogłos był
o 9-20 dB cichszy od sygnału (krótsze pogłosy głośniej, długie ciszej, bas ciszej, efekty głośniej).

## Pomiary

Tabela wygenerowana z pomiarów (`tools/presets/report.py`), bez ręcznego wpisywania. Pomiary T20 zamiast T30: w salach
z nierówno rozłożonym pochłanianiem zanik nie jest jednym wykładnikiem i T20 opisuje słyszalną część ogona stabilniej.

Kolumny: T20 = czas pogłosu w środku pasma (500 Hz-1 kHz), EDT = wczesny czas zaniku, BR = T20(125 Hz)/T20(środek), HF = T20(4 kHz)/T20(środek), start = opóźnienie pogłosu względem suchego sygnału, C80 = klarowność sygnału Wet, IACC = korelacja L/P późnego ogona (0 = szeroko, 1 = mono), mono = utrata energii Wet po zsumowaniu do mono (−3 dB = kanały nieskorelowane, bez wygaszania), Wet = sugerowany poziom, szczyt = szczyt miksu Dry 0 dB + Wet sugerowany przy materiale o szczycie −3 dBFS, Wet 0 dB = szczyt samego toru Wet przy Wet 0 dB, obwiednia = zachowana modulacja obwiedni (czytelność; 100 % = jak sucho), atak = spadek kontrastu ataku na werblu/perkusji, rez. = największy wąski szczyt 40-300 Hz ponad wygładzoną charakterystykę, flutter = okresowość obwiedni 2-8 kHz (powyżej ok. 0,3 słyszalne trzepotanie).


### Wokal męski

| Preset | Tryb | T20 [s] | EDT [s] | BR | HF | start [ms] | C80 [dB] | IACC | mono [dB] | Wet [dB] | szczyt [dBFS] | Wet 0 dB [dBFS] | obwiednia | atak [dB] | rez. [dB] | flutter |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Male Vocal – Studio | fizyczny | 0.75 | 0.69 | 1.01 | 1.09 | 14 | 7.9 | 0.09 | -3.0 | -10 | -2.8 | -4.6 | 91 % | - | 7.7 | 0.07 |
| Male Vocal – Intimate | fizyczny | 0.35 | 0.30 | 1.46 | 0.80 | 6 | 20.7 | 0.36 | -3.0 | -9 | -2.3 | -3.2 | 93 % | - | 6.8 | 0.09 |
| Male Vocal – Warm Plate | kreatywny | 1.60 | 1.55 | 0.75 | 0.79 | 12 | 3.5 | 0.07 | -2.9 | -19 | -2.7 | +0.9 | 91 % | - | 6.3 | 0.07 |
| Male Vocal – Modern Pop | kreatywny | 1.14 | 0.74 | 0.77 | 0.86 | 26 | 8.5 | 0.07 | -3.0 | -1 | -2.4 | -12.2 | 95 % | - | 5.0 | 0.06 |
| Male Vocal – Large Hall | fizyczny | 2.00 | 1.42 | 0.94 | 0.87 | 44 | 2.7 | 0.16 | -2.0 | +0 | -2.7 | -18.6 | 92 % | - | 2.9 | 0.09 |
| Male Vocal – Deep Space | kreatywny | 4.51 | 4.19 | 0.78 | 0.80 | 62 | -3.1 | 0.05 | -2.7 | -12 | -2.9 | -11.5 | 95 % | - | 3.2 | 0.08 |

### Wokal żeński

| Preset | Tryb | T20 [s] | EDT [s] | BR | HF | start [ms] | C80 [dB] | IACC | mono [dB] | Wet [dB] | szczyt [dBFS] | Wet 0 dB [dBFS] | obwiednia | atak [dB] | rez. [dB] | flutter |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Female Vocal – Studio | fizyczny | 1.12 | 0.56 | 0.63 | 0.90 | 16 | 11.4 | 0.20 | -2.7 | -10 | -2.6 | -6.1 | 94 % | - | 7.7 | 0.06 |
| Female Vocal – Air | kreatywny | 1.34 | 0.92 | 0.73 | 0.98 | 21 | 6.9 | 0.05 | -3.1 | -4 | -2.1 | -11.5 | 96 % | - | 2.9 | 0.05 |
| Female Vocal – Intimate | fizyczny | 0.48 | 0.32 | 1.02 | 0.98 | 5 | 17.0 | 0.17 | -2.8 | -13 | -2.4 | +0.9 | 95 % | - | 6.5 | 0.09 |
| Female Vocal – Warm Plate | kreatywny | 1.90 | 1.94 | 0.72 | 0.84 | 11 | 1.9 | 0.06 | -2.9 | -22 | -2.6 | +4.5 | 92 % | - | 6.3 | 0.08 |
| Female Vocal – Dream Hall | fizyczny | 2.80 | 2.63 | 0.93 | 0.76 | 45 | -0.6 | 0.04 | -2.5 | -11 | -2.8 | -8.9 | 94 % | - | 4.7 | 0.06 |
| Female Vocal – Modern Pop | kreatywny | 1.43 | 0.72 | 0.47 | 0.74 | 28 | 8.6 | 0.06 | -3.1 | -2 | -2.0 | -14.3 | 95 % | - | 3.6 | 0.07 |

### Perkusja

| Preset | Tryb | T20 [s] | EDT [s] | BR | HF | start [ms] | C80 [dB] | IACC | mono [dB] | Wet [dB] | szczyt [dBFS] | Wet 0 dB [dBFS] | obwiednia | atak [dB] | rez. [dB] | flutter |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Snare – Classic Room | fizyczny | 0.73 | 0.72 | 1.03 | 0.89 | 9 | 9.0 | 0.07 | -2.6 | -11 | -3.1 | -3.3 | 84 % | 4.1 | 6.7 | 0.04 |
| Snare – Vintage Plate | kreatywny | 1.42 | 1.46 | 0.61 | 0.89 | 12 | 3.1 | 0.06 | -3.0 | -18 | -3.0 | -1.8 | 79 % | 1.2 | 5.5 | 0.08 |
| Snare – Big Arena | fizyczny | 2.78 | 1.35 | 1.17 | 0.57 | 58 | 3.5 | 0.46 | -0.6 | +5 | -3.0 | -27.7 | 80 % | 2.7 | 4.3 | 0.09 |
| Kick – Tight Room | fizyczny | 0.44 | 0.32 | 1.10 | 0.81 | 4 | 19.9 | 0.19 | -0.8 | -15 | -3.0 | -0.1 | 92 % | 0.1 | 5.4 | 0.07 |
| Toms – Studio Room | fizyczny | 0.83 | 0.82 | 1.01 | 0.89 | 9 | 7.5 | 0.06 | -2.6 | -11 | -2.9 | -4.1 | 98 % | 0.0 | 5.9 | 0.07 |
| Drum Kit – Live Room | fizyczny | 1.11 | 0.61 | 0.96 | 0.90 | 13 | 11.1 | 0.19 | -0.7 | -13 | -2.9 | -9.7 | 97 % | 0.0 | 7.2 | 0.05 |
| Drum Kit – Large Hall | fizyczny | 1.90 | 1.34 | 1.11 | 0.76 | 41 | 3.0 | 0.30 | -1.0 | -2 | -2.9 | -21.4 | 87 % | 0.4 | 4.5 | 0.09 |
| Cymbals – Smooth Space | kreatywny | 1.51 | 1.47 | 0.64 | 0.56 | 17 | 3.8 | 0.08 | -1.4 | -4 | -2.8 | -14.3 | 99 % | 0.4 | 6.6 | 0.07 |
| Percussion – Small Room | fizyczny | 0.67 | 0.69 | 1.01 | 0.92 | 6 | 9.9 | 0.09 | -2.4 | -16 | -2.9 | -0.3 | 83 % | 1.1 | 6.4 | 0.06 |

### Gitary

| Preset | Tryb | T20 [s] | EDT [s] | BR | HF | start [ms] | C80 [dB] | IACC | mono [dB] | Wet [dB] | szczyt [dBFS] | Wet 0 dB [dBFS] | obwiednia | atak [dB] | rez. [dB] | flutter |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Electric Guitar – Studio Room | fizyczny | 0.71 | 0.59 | 0.92 | 1.11 | 7 | 10.2 | 0.07 | -3.0 | -15 | -2.1 | +4.3 | 101 % | - | 6.6 | 0.06 |
| Electric Guitar – Vintage Plate | kreatywny | 1.95 | 1.95 | 0.55 | 0.92 | 15 | 1.5 | 0.05 | -3.0 | -19 | -2.7 | +4.0 | 97 % | - | 6.5 | 0.06 |
| Electric Guitar – Ambient | kreatywny | 3.96 | 3.73 | 0.74 | 0.60 | 54 | -2.5 | 0.03 | -2.7 | -10 | -3.1 | -9.6 | 98 % | - | 3.0 | 0.08 |
| Electric Guitar – Large Hall | fizyczny | 2.10 | 1.05 | 0.81 | 0.54 | 46 | 4.1 | 0.16 | -2.5 | -1 | -2.5 | -14.9 | 98 % | - | 4.2 | 0.09 |
| Electric Guitar – Clean Space | fizyczny | 1.43 | 1.45 | 0.84 | 0.92 | 21 | 3.7 | 0.05 | -3.0 | -12 | -2.4 | -1.3 | 97 % | - | 6.5 | 0.06 |
| Acoustic Guitar – Natural Room | fizyczny | 0.79 | 0.71 | 0.96 | 0.82 | 6 | 9.7 | 0.08 | -2.4 | -16 | -3.1 | -0.1 | 97 % | - | 6.0 | 0.04 |
| Acoustic Guitar – Warm Studio | fizyczny | 0.99 | 0.98 | 1.10 | 0.67 | 9 | 8.1 | 0.08 | -2.7 | -15 | -2.8 | -2.2 | 97 % | - | 6.8 | 0.06 |
| Acoustic Guitar – Wide Hall | fizyczny | 1.92 | 1.48 | 1.05 | 0.80 | 41 | 3.4 | 0.20 | -0.8 | +3 | -2.8 | -24.0 | 100 % | - | 4.7 | 0.10 |
| Guitar Solo – Sustain Space | kreatywny | 2.71 | 2.26 | 0.67 | 0.88 | 56 | -0.1 | 0.03 | -2.1 | -11 | -2.9 | -7.4 | 104 % | - | 4.7 | 0.08 |

### Bas

| Preset | Tryb | T20 [s] | EDT [s] | BR | HF | start [ms] | C80 [dB] | IACC | mono [dB] | Wet [dB] | szczyt [dBFS] | Wet 0 dB [dBFS] | obwiednia | atak [dB] | rez. [dB] | flutter |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Bass – Tight Room | fizyczny | 0.34 | 0.13 | 1.03 | 1.23 | 5 | 22.9 | 0.26 | -2.4 | -14 | -2.6 | -1.0 | 97 % | - | 5.6 | 0.32 |
| Bass – Studio Ambience | fizyczny | 0.67 | 0.20 | 0.76 | 0.85 | 7 | 19.7 | 0.24 | -3.0 | -17 | -2.8 | -2.0 | 100 % | - | 6.6 | 0.23 |
| Bass – Warm Space | fizyczny | 0.55 | 0.38 | 0.92 | 1.06 | 9 | 11.6 | 0.17 | -2.4 | -13 | -2.8 | -2.2 | 98 % | - | 7.4 | 0.05 |
| Synth Bass – Deep Space | kreatywny | 2.35 | 2.16 | 0.40 | 0.69 | 48 | -0.1 | 0.09 | -1.3 | +4 | -2.0 | -17.3 | 101 % | - | 3.5 | 0.06 |

### Klawisze i fortepian

| Preset | Tryb | T20 [s] | EDT [s] | BR | HF | start [ms] | C80 [dB] | IACC | mono [dB] | Wet [dB] | szczyt [dBFS] | Wet 0 dB [dBFS] | obwiednia | atak [dB] | rez. [dB] | flutter |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Piano – Concert Hall | fizyczny | 2.03 | 1.48 | 1.12 | 0.79 | 26 | 4.7 | 0.16 | -1.1 | -3 | -3.0 | -17.4 | 96 % | - | 3.2 | 0.06 |
| Piano – Studio Room | fizyczny | 0.89 | 0.58 | 1.12 | 0.89 | 13 | 10.6 | 0.15 | -2.3 | -8 | -2.8 | -7.4 | 97 % | - | 6.8 | 0.06 |
| Piano – Intimate | fizyczny | 0.67 | 0.42 | 0.78 | 1.09 | 5 | 14.0 | 0.11 | -2.4 | -11 | -2.3 | -2.5 | 100 % | - | 6.1 | 0.08 |
| Electric Piano – Vintage Room | fizyczny | 0.59 | 0.41 | 0.96 | 0.77 | 7 | 16.1 | 0.19 | -2.2 | -10 | -2.6 | -1.6 | 94 % | - | 6.6 | 0.04 |
| Electric Piano – Warm Plate | kreatywny | 1.73 | 1.77 | 0.76 | 0.63 | 11 | 3.9 | 0.08 | -3.0 | -18 | -2.6 | +1.4 | 95 % | - | 6.9 | 0.05 |
| Synthesizer – Wide Space | kreatywny | 1.59 | 1.25 | 0.71 | 0.84 | 27 | 6.5 | 0.04 | -1.1 | -4 | -2.8 | -15.2 | 85 % | - | 2.7 | 0.05 |
| Synth Pad – Dream Space | kreatywny | 5.80 | 4.77 | 1.07 | 0.42 | 57 | -13.0 | 0.38 | -2.7 | -13 | -2.8 | -10.1 | 102 % | - | 2.8 | 0.08 |
| Organ – Large Hall | fizyczny | 3.47 | 3.21 | 1.06 | 0.62 | 45 | 1.5 | 0.12 | -1.7 | -12 | -2.6 | -5.6 | 96 % | - | 3.2 | 0.08 |

### Smyczki i orkiestra

| Preset | Tryb | T20 [s] | EDT [s] | BR | HF | start [ms] | C80 [dB] | IACC | mono [dB] | Wet [dB] | szczyt [dBFS] | Wet 0 dB [dBFS] | obwiednia | atak [dB] | rez. [dB] | flutter |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Violin – Chamber | fizyczny | 1.39 | 0.56 | 1.09 | 0.65 | 17 | 8.7 | 0.05 | -1.0 | -7 | -3.5 | -7.6 | 96 % | - | 4.3 | 0.08 |
| Cello – Warm Hall | fizyczny | 1.90 | 1.30 | 1.35 | 0.69 | 37 | 4.5 | 0.23 | -0.9 | -1 | -1.7 | -10.0 | 96 % | - | 4.0 | 0.08 |
| String Section – Concert Hall | fizyczny | 2.30 | 1.91 | 1.00 | 0.89 | 46 | 2.1 | 0.26 | -0.8 | +1 | -3.4 | -19.6 | 97 % | - | 4.2 | 0.12 |
| Orchestra – Large Hall | fizyczny | 2.26 | 1.81 | 1.05 | 0.74 | 48 | 3.0 | 0.33 | -0.7 | +4 | -3.0 | -24.3 | 94 % | - | 5.1 | 0.12 |
| Choir – Cathedral | fizyczny | 4.42 | 4.07 | 1.17 | 0.51 | 49 | -1.7 | 0.12 | -1.7 | -8 | -2.8 | -13.5 | 97 % | - | 6.1 | 0.07 |

### Efekty specjalne

| Preset | Tryb | T20 [s] | EDT [s] | BR | HF | start [ms] | C80 [dB] | IACC | mono [dB] | Wet [dB] | szczyt [dBFS] | Wet 0 dB [dBFS] | obwiednia | atak [dB] | rez. [dB] | flutter |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Infinite Space | kreatywny | 14.43 | 13.04 | 1.35 | 0.47 | 48 | -5.9 | 0.02 | -2.4 | -13 | -3.2 | -4.4 | 92 % | - | 1.9 | 0.08 |
| Deep Universe | kreatywny | 10.09 | 7.97 | 1.91 | 0.31 | 63 | -11.8 | 0.51 | -1.1 | -11 | -2.7 | -5.5 | 89 % | - | 3.2 | 0.01 |
| Floating Atmosphere | kreatywny | 5.28 | 5.43 | 1.10 | 0.47 | 56 | -5.1 | 0.13 | -2.3 | -17 | -2.7 | +0.1 | 102 % | - | 3.2 | 0.08 |
| Dream Machine | kreatywny | 3.18 | 2.84 | 1.05 | 0.78 | 9 | -0.3 | 0.03 | -2.9 | -17 | -1.8 | +4.8 | 100 % | - | 9.2 | 0.06 |
| Frozen Space | kreatywny | 15.29 | 69.96 | 1.00 | 0.99 | 24 | -14.6 | 0.00 | -2.9 | -23 | -2.8 | +4.1 | 88 % | - | 1.1 | 0.09 |
| Cosmic Reflection | kreatywny | 3.05 | 2.97 | 1.33 | 0.59 | 59 | -1.1 | 0.13 | -2.0 | -7 | -2.8 | -6.0 | 99 % | - | 3.7 | 0.08 |
| Endless Hall | kreatywny | 7.74 | 6.20 | 1.88 | 0.84 | 38 | -3.6 | 0.08 | -2.1 | -8 | -2.9 | -9.3 | 97 % | - | 2.7 | 0.08 |
| Experimental Texture | kreatywny | 3.74 | 2.74 | 1.84 | 0.27 | 57 | 0.6 | 0.15 | -1.1 | +4 | -3.1 | -17.3 | 106 % | - | 3.1 | 0.08 |

## Ograniczenia i obserwacje (zmierzone, nie naprawiane w tym etapie)

- **Brak suwaków pre-delay, filtra (HP/LP) i modulacji** we wtyczce. Pre-delay zastępuje odległość źródła, barwę materiały
  i barwa pochłaniania (tryb KREATYWNY). Filtr górnoprzepustowy na Wet ułatwiłby presety basowe i wokalne.
- **Małe pokoje: dół około 0,35-0,45 s** nawet przy mocnej adaptacji (model modalny poniżej częstotliwości Schroedera).
  W „Male Vocal – Intimate” dół trwa 1,5 × dłużej niż środek; to fizyka małego pokoju, nie błąd.
- **Duże sale z pochłanianiem skupionym na podłodze** (fotele) mają zanik dwuspadkowy i nierówne czasy między pasmami
  (np. dłuższe 1 kHz). Ten sam efekt mają wcześniejsze presety („Duża aula”). Presety sal w tej bibliotece korzystają z kształtu
  „pudełko na buty” lub zaokrąglonych narożników i dyfuzorów, co wyrównało pasma.
- **Bezpośredni dźwięk w torze Wet**: Wet zawiera dźwięk bezpośredni (opóźniony o drogę źródło-mikrofony). Przy bliskim
  źródle i wysokim Wet powstaje lekki filtr grzebieniowy z Dry (do ok. 2,5 dB falowania przy „Intimate”).
- **Poziom Wet przy 0 dB**: kilka gęstych presetów (plate, Dream Machine, Frozen Space) daje na samym torze Wet szczyt
  powyżej 0 dBFS przy materiale −3 dBFS. Przy sugerowanym Wet żaden miks nie przekracza −1,7 dBFS na materiale głównym presetu, a na żadnym z materiałów testowych −0,8 dBFS.
- Materiał nagraniowy ma pasmo do 11 kHz (pliki 22,05 kHz); górę pasma sprawdzano sygnałami syntetycznymi i pomiarem IR.

## Odtworzenie pomiarów

```
cmake --build build/plugin --target SpaceReverbPresetRender
build/.../SpaceReverbPresetRender --out /tmp/ir --filter "Wokal"     # odpowiedzi impulsowe (pełna jakość)
python3 -I tools/presets/analyse.py /tmp/ir --json /tmp/ir/metrics.json
python3 -I tools/presets/material_testowy.py PROBKI /tmp/material  # materiał testowy
SPACE_MATERIAL=/tmp/material python3 -I tools/presets/odsluch.py /tmp/ir /tmp/mix --write
python3 -I tools/presets/report.py /tmp/ir /tmp/mix/mix_metrics.json
```
