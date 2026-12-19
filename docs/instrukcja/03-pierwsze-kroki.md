# Pierwsze kroki

1. Wstaw SPACE REVERB jako efekt na ścieżkę albo szynę (send). Na szynie ustaw **Dry** na −60 dB (sam pogłos).
   W programie samodzielnym wybierz wejście i wyjście w *Options → Audio/MIDI Settings*.
2. Odtwórz nagranie. Domyślnie słyszysz salę 8 × 6 × 3,5 m z płyty gipsowej, drewnianą podłogą i sufitem akustycznym,
   wypełnioną powietrzem o temperaturze 20 °C.
3. Zmień **Długość**, **Szerokość** i **Wysokość** w sekcji KSZTAŁT I WYMIARY (albo pokrętłem WIELKOŚĆ). Po każdej zmianie silnik liczy salę od nowa:
   najpierw szybki **szkic** (po ułamku sekundy), potem **pełną jakość**. Stan widzisz w łańcuchu sygnału, po prawej.
   Nowy pogłos wchodzi płynnie (przenikanie 150 ms), bez trzasków.
4. Przeciągnij źródło (pomarańczowe) albo parę mikrofonów w widoku 3D i posłuchaj, jak zmieniają się wczesne odbicia.
5. Zmień materiał ścian na *Beton gładki* (dłuższy, jaśniejszy pogłos) albo na *Panel akustyczny* (krótki, suchy).
6. Wybierz gotową przestrzeń z listy presetów u góry okna, np. *Katedra* albo *Kamienna komora z helem*.
7. W sekcji OŚRODEK wybierz *Hel*: dźwięk biegnie prawie 3 razy szybciej, odbicia przychodzą wcześniej, sala „maleje”.

## Budowa okna

![Okno SPACE REVERB](img/editor_basic.png)

Okno ma pięć pasów, od góry:

- **Pasek górny:** strzałki **‹ ›** i lista presetów, **Zapisz...**, przycisk **•••** (usuwanie własnego presetu, folder
  presetów), porównanie **A / B**, **Cofnij / Ponów**, przełącznik trybu **FIZYCZNY / KREATYWNY**, przycisk **?**
  (tryb nauki) i **ustawienia** (koło zębate).
- **Łańcuch sygnału:** moduły w kolejności, w jakiej płynie dźwięk: KOREKCJA WEJŚCIA → PRZESTRZEŃ → FALE →
  KOREKCJA POGŁOSU → MIKS. Kliknięcie bloku otwiera go w oknie. Okrągły przełącznik na bloku włącza lub wyłącza moduł
  (zielony = włączony). Po prawej stronie jest stan symulacji (szkic / pełna jakość, uwagi silnika).
- **Środek:** dla PRZESTRZENI widok 3D sali, a po prawej **inspektor** z ustawieniami w rozwijanych sekcjach
  (KSZTAŁT I WYMIARY, MATERIAŁY, OŚRODEK, POZYCJE, w trybie KREATYWNYM także KREATYWNE). Kliknij nagłówek sekcji,
  aby ją zwinąć lub rozwinąć; zwinięta sekcja pokazuje skrót wartości. Rzadziej używane ustawienia są pod
  **Więcej (N)** na końcu sekcji. Pod widokiem 3D jest pasek **Analiza** (T30, EDT, kubatura, prędkość dźwięku):
  kliknij go, aby rozwinąć wykres odpowiedzi impulsowej i zaniku energii.
- **Pokrętła makro:** WIELKOŚĆ (skaluje długość, szerokość i wysokość naraz), ODLEGŁOŚĆ (przesuwa słuchacza bliżej
  lub dalej od źródła), STEREO (rozstaw mikrofonów), SUCHY i MOKRY. W trybie KREATYWNYM dochodzą WYDŁUŻENIE i GĘSTOŚĆ.
  Pokrętła tylko przestawiają zwykłe ustawienia wtyczki, nie dodają żadnego efektu.
- **Pasek pomocy:** opis kontrolki, nad którą jest mysz. Przycisk **?** włącza tryb nauki: pełne opisy pod każdą kontrolką.

Widok 3D: przeciągnij źródło lub mikrofon, aby je przesunąć; **Shift + przeciągnij** zmienia wysokość; przeciągnij tło,
aby obrócić widok; kółko myszy przybliża; dwuklik przywraca widok.

**Ustawienia** (koło zębate): jakość symulacji (szkic / pełna), rozmiar okna (85–150 %), **Pokaż wszystkie parametry**
(rozwija „Więcej” we wszystkich sekcjach i pokazuje tabelę czasów pogłosu w pasmach oraz mody pomieszczenia) i tryb nauki.

**A / B:** dwa niezależne ustawienia do porównania. Pierwsze kliknięcie B kopiuje do niego bieżące ustawienia;
potem zmieniaj B i przełączaj się między A i B. Oba są pamiętane, dopóki wtyczka jest otwarta; w projekcie DAW zapisuje
się to, które jest aktywne. **Cofnij / Ponów** działa dla wszystkich zmian ustawień (także zmiany presetu).

Wskazówki do suwaków: dwuklik przywraca wartość domyślną; w polu z liczbą można wpisać wartość z klawiatury
(przecinek i kropka działają tak samo). Położenia źródła i słuchacza są pokazane w metrach (wpisz „%”, aby podać
procent wymiaru sali). Wszystkie ustawienia są parametrami wtyczki, więc DAW może je automatyzować i zapisuje je w projekcie.
