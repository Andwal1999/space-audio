# Generator fal Liquid Wave

Blok **FALE** w łańcuchu sygnału (między PRZESTRZENIĄ a KOREKCJĄ POGŁOSU) otwiera generator fal. Na powierzchni cieczy („basenie”) do czterech źródeł wytwarza
fale, a pogłos odczytuje powierzchnię w jednym miejscu, **punkcie odczytu** (biały celownik). Wysokość fali w tym
punkcie, od −1 (dolina) do +1 (grzbiet), na bieżąco zmienia wybrane cechy pogłosu. Okrągły przełącznik na bloku FALE włącza
generator (zielony = działa) i widać go także, gdy oglądasz salę albo korekcję.

![Generator fal: cztery źródła, powierzchnia cieczy i sygnał modulacji](img/waves_on.png)

## Jak zacząć

1. Kliknij blok **FALE** i włącz jego okrągły przełącznik (albo zaznacz **Generator fal: włączone**).
2. Domyślnie działa jedno źródło (FALA 1, fala koncentryczna 0,5 Hz). Fale zmieniają poziom pogłosu (±8 dB),
   jego jasność (±3 dB), szerokość (30 %) i położenie (50 %). Średnia głośność pogłosu zostaje taka sama jak bez fal.
   Ponieważ fale działają tylko na pogłos, przy głośnym sygnale suchym efekt jest słabszy; najlepiej słychać go
   przy ściszonym Dry albo z większą głębokością.
3. Przeciągaj myszą numerowane źródła i punkt odczytu. Im dalej punkt odczytu od źródła, tym później i słabiej
   dociera do niego fala.
4. W sekcji **CO MODULUJĄ FALE** ustaw, jak mocno fale działają na pogłos. 0 = bez wpływu.

## Rodzaje fal

- **Sinusoida (fala płaska):** równe fale przechodzące przez cały basen od źródła w stronę środka.
- **Fala koncentryczna:** pierścienie rozchodzące się od źródła i słabnące z odległością.
- **Zmarszczki (krople):** krople spadają z tempem równym częstotliwości; każda wysyła krótki pakiet drobnych fal.
- **Fala uderzeniowa:** ostre czoło z szybkim zanikiem i małym podciśnieniem za nim (kształt Friedlandera);
  w pogłosie daje rytmiczne „uderzenia”.
- **Interferencja:** dwa zgodne źródła obok siebie; ich fale wzmacniają się w jednych miejscach i wygaszają w innych.
- **Turbulencja:** nieregularna, płynąca powierzchnia (szum fraktalny niesiony prądem).
- **Wir:** dwa ramiona spirali obracające się wokół źródła.

## Ustawienia źródła (FALA 1–4)

- **Częstotliwość** (0,01–20 Hz): drgania na sekundę; dla zmarszczek i fal uderzeniowych liczba kropli / uderzeń na sekundę.
- **Amplituda:** udział źródła w modulacji.
- **Prędkość** (j/s, basen ma 2 jednostki szerokości): jak szybko fala biegnie po powierzchni. Razem z częstotliwością
  wyznacza długość fali.
- **Faza:** przesunięcie fali w czasie; dwa źródła o różnej fazie mogą się wzmacniać albo wygaszać.
- **Tłumienie:** jak szybko fale słabną z odległością (zmarszczki i uderzenia także z czasem).
- **Turbulencja:** nieregularne zaburzenie cieczy, fale stają się niespokojne.
- **Położenie X / Y** (ustawienia → *Pokaż wszystkie parametry*): to samo, co przeciąganie kropki w widoku.

**Mieszanie fal:** *Suma* (fale nakładają się jak na wodzie), *Iloczyn* (fale modulują się nawzajem, rytmicznie)
albo *Przewaga najsilniejszej fali*.

## Co modulują fale

| Ustawienie | Co się dzieje na grzbiecie fali (wartość dodatnia) |
|---|---|
| Fale → poziom pogłosu (±24 dB) | pogłos głośniej, w dolinie ciszej |
| Fale → jasność pogłosu (±12 dB) | więcej wysokich tonów powyżej 1,5 kHz, w dolinie ciemniej |
| Fale → szerokość stereo (±100 %) | przy 100 %: od mono (dolina) do dwa razy szerszego (grzbiet) |
| Fale → położenie pogłosu (±100 %) | pogłos w prawo, w dolinie w lewo (stała moc, głośność bez zmian) |
| Fale → opóźnienie pogłosu (0–50 ms) | dźwięk wchodzi do pogłosu później; pogłos „płynie” i lekko faluje wysokością (najwyżej ±10 %) |

Wartość ujemna odwraca kierunek. Wykres na dole strony pokazuje sygnał fali z ostatnich 4 sekund i aktualną wartość
każdego celu.

## Ważne

- Fale działają w czasie rzeczywistym, próbka po próbce, bez trzasków. **Nie** uruchamiają nowej symulacji sali,
  więc wymiary, materiały i ośrodek pozostają takie, jak je ustawisz.
- Wyłączony generator nie zmienia dźwięku w ogóle (sprawdzone testem co do bitu). Bypass i Dry działają jak dotąd:
  fale zmieniają tylko pogłos (Wet), nigdy sygnał Dry.
- Presety przestrzeni nie zmieniają ustawień generatora. Ustawienia generatora zapisują się w projekcie DAW
  i można je automatyzować (grupa parametrów „FALE”).
- Gdy generator jest wyłączony albo DAW nie przetwarza dźwięku, widok i tak pokazuje ruch fal (podgląd), z napisem,
  że nie modulują one pogłosu.
