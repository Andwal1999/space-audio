# Pierwsze kroki

1. Wstaw SPACE REVERB jako efekt na ścieżkę albo szynę (send). Na szynie ustaw **Dry** na −60 dB (sam pogłos).
   W programie samodzielnym wybierz wejście i wyjście w *Options → Audio/MIDI Settings*.
2. Odtwórz nagranie. Domyślnie słyszysz salę 8 × 6 × 3,5 m z płyty gipsowej, drewnianą podłogą i sufitem akustycznym,
   wypełnioną powietrzem o temperaturze 20 °C.
3. Zmień **Długość**, **Szerokość** i **Wysokość** w zakładce POMIESZCZENIE. Po każdej zmianie silnik liczy salę od nowa:
   najpierw szybki **szkic** (po ułamku sekundy), potem **pełną jakość**. Stan widzisz w pasku u góry okna.
   Nowy pogłos wchodzi płynnie (przenikanie 150 ms), bez trzasków.
4. Przeciągnij źródło (pomarańczowe) albo parę mikrofonów w widoku 3D i posłuchaj, jak zmieniają się wczesne odbicia.
5. Zmień materiał ścian na *Beton gładki* (dłuższy, jaśniejszy pogłos) albo na *Panel akustyczny* (krótki, suchy).
6. Wybierz gotową przestrzeń z listy presetów u góry okna, np. *Katedra* albo *Kamienna komora z helem*.
7. W zakładce OŚRODEK wybierz *Hel*: dźwięk biegnie prawie 3 razy szybciej, odbicia przychodzą wcześniej, sala „maleje”.

## Budowa okna

![Okno w trybie ZAAWANSOWANY](img/editor_advanced.png)

- **Pasek presetów** (pod nazwą): lista presetów, przyciski Zapisz..., Usuń, Folder i przełącznik **TRYB** (FIZYCZNY / KREATYWNY).
- **Pasek górny:** nazwa, przełącznik **PODSTAWOWY / ZAAWANSOWANY** i pasek stanu (kubatura V, prędkość dźwięku c,
  czas pogłosu T30 przy 1 kHz, czas obliczeń). Gdy silnik ma uwagi do ustawień (np. wartość poza zakresem normy),
  pojawia się „uwagi: N”: najedź myszą, aby je przeczytać.
- **Widok 3D (środek):** sala w skali, źródło, mikrofony L/P i odbicia lustrzane (kolor = rząd odbicia).
  Sterowanie: przeciągnij źródło lub mikrofon, aby je przesunąć; **Shift + przeciągnij** zmienia wysokość;
  przeciągnij tło, aby obrócić widok; kółko myszy przybliża; dwuklik przywraca widok.
- **Panel ustawień (prawa strona):** zakładki POMIESZCZENIE, MATERIAŁY, OŚRODEK, ŹRÓDŁO, SŁUCHACZ, MIKS i KREATYWNY.
  Pod każdym ustawieniem jest krótki opis, co ono robi fizycznie.
- **Odpowiedź (dół):** obwiednia odpowiedzi impulsowej lewego mikrofonu i krzywa zaniku energii (Schroedera);
  w trybie ZAAWANSOWANY także czasy pogłosu w pasmach oktawowych i mody pomieszczenia.

**PODSTAWOWY** pokazuje tylko najważniejsze ustawienia. **ZAAWANSOWANY** pokazuje wszystkie (każdą ścianę osobno,
domieszki gazów, ciśnienie, wysokość źródła, rozstaw mikrofonów, jakość symulacji) i dodatkowe wykresy.

Wskazówki do suwaków: dwuklik przywraca wartość domyślną; w polu z liczbą można wpisać wartość z klawiatury
(przecinek i kropka działają tak samo). Wszystkie ustawienia są parametrami wtyczki, więc DAW może je automatyzować
i zapisuje je w projekcie.
