# Korekcja (EQ) i analizator widma

W łańcuchu sygnału są dwa bloki korekcji: **KOREKCJA WEJŚCIA** (pierwszy) i **KOREKCJA POGŁOSU** (czwarty).
Kliknięcie bloku otwiera korektor, a okrągły przełącznik na bloku go włącza lub wyłącza. To dwa niezależne korektory parametryczne:

- **WEJŚCIE** – koryguje sygnał wejściowy przed wszystkim. Zmianę słychać w sygnale suchym (Dry)
  i w tym, co trafia do symulowanej sali (np. filtr górnoprzepustowy usuwa dudnienie z pogłosu i z oryginału).
- **POGŁOS** – koryguje tylko pogłos (Wet). Sygnał suchy zostaje nietknięty.

![Korekcja wejścia z analizatorem widma](img/editor_eq_input.png)

## Pasma

Każdy korektor ma 6 pasm. Każde pasmo ma:

| Ustawienie | Zakres | Co robi |
| --- | --- | --- |
| Włączone (numer pasma) | wł. / wył. | Włączenie i wyłączenie jest płynne (10 ms), bez trzasku. |
| Rodzaj | Dzwonowy (Bell), Półka niska (Low Shelf), Półka wysoka (High Shelf), Górnoprzepustowy (High Pass), Dolnoprzepustowy (Low Pass), Wycinający (Notch) | Kształt filtra. |
| Częst. | 20 Hz – 20 kHz | Częstotliwość środkowa (dzwon, notch) lub graniczna (półki, HP, LP). |
| Wzm. | −24 … +24 dB | Podbicie lub tłumienie. Działa w filtrze dzwonowym i półkach. |
| Q | 0,10 – 18 | Dzwon i notch: szerokość (większe Q = węższe pasmo). HP / LP: rezonans przy częstotliwości granicznej (0,71 = bez podbicia). Półki: stromość przejścia. |
| Nachyl. | 12 / 24 / 36 / 48 dB/okt | Tylko HP i LP: stromość filtra. |

Nad pasmami: **Korekcja … włączona** (cały korektor) i **Wyjście** (−24 … +24 dB, poziom za korektorem,
np. do wyrównania głośności po podbiciach). Wyłączony korektor przepuszcza sygnał **bez żadnej zmiany**
(bit w bit), więc jego wyłączenie nigdy nie zmienia głośności.

Domyślnie oba korektory i wszystkie pasma są wyłączone. Wszystkie ustawienia korekcji można automatyzować w DAW.
Wbudowane presety nie zmieniają korekcji; własne presety (Zapisz) zapisują ją i przywracają.

## Edycja krzywej myszą

- **Przeciągnij punkt**: zmienia częstotliwość (w poziomie) i wzmocnienie (w pionie). Punkt pusty w środku
  to pasmo wyłączone; przeciągnięcie go włącza pasmo.
- **Kółko myszy** nad punktem (albo nad wybranym pasmem): zmienia Q.
- **Dwuklik na punkcie**: włącza / wyłącza pasmo. **Dwuklik w pustym miejscu**: pierwsze wolne pasmo staje się
  filtrem dzwonowym w tym miejscu.
- **Prawy klik na punkcie**: menu z rodzajem filtra, nachyleniem (HP / LP) i włączaniem pasma.

Biała linia to wypadkowa charakterystyka korektora (z wyjściem), kolorowe pola to poszczególne pasma.
Krzywa jest liczona z tych samych współczynników, które przetwarzają dźwięk.

![Korekcja pogłosu](img/editor_eq_reverb.png)

## Analizator widma

Przełącznik **Analizator widma** pokazuje widmo na żywo: **szare pole** – przed korekcją, **niebieska linia** – po korekcji
(w zakładce WEJŚCIE: sygnał wejściowy, w zakładce POGŁOS: sam pogłos). Skala analizatora: 0 dB na górze, −96 dB na dole,
z nachyleniem +3 dB/okt (szum różowy wygląda płasko). Analizator liczy się poza wątkiem audio i działa tylko wtedy,
gdy widok korekcji jest otwarty, więc nie obciąża dźwięku.
