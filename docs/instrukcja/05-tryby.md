# Tryb fizyczny i kreatywny

Przełącznik trybu (w pasku górnym, po prawej stronie) ma dwie pozycje:

- **FIZYCZNY** (domyślnie): wszystko, co słyszysz, wynika z ustawionej sali, materiałów i ośrodka. Ustawienia fizyczne
  są oznaczone kolorem zielonym. Sekcja KREATYWNE jest wtedy ukryta, a ustawienia kreatywne nie zmieniają dźwięku.
- **KREATYWNY**: świadomie łamiesz fizykę: sala 500-metrowa, ściany bez żadnych strat, zamrożony ogon pogłosu.
  W inspektorze pojawia się różowa sekcja KREATYWNE, a na dole pokrętła WYDŁUŻENIE i GĘSTOŚĆ, a pasek stanu pokazuje „KREATYWNY: wynik niefizyczny”.

Samo przełączenie trybu nie zmienia dźwięku: wszystkie wartości kreatywne są domyślnie neutralne (1× albo 0).
Każde ustawienie kreatywne zmienia **wejście tego samego silnika** (a nie dokłada osobnego efektu), więc odbicia,
widok 3D i wykres zaniku pozostają ze sobą zgodne.

![Tryb KREATYWNY: sekcja KREATYWNE i różowe pokrętła](img/editor_creative.png)

## Sekcja KREATYWNE

Widoczna w inspektorze tylko w trybie KREATYWNYM. Pierwsze sześć ustawień widać od razu, resztę pod **Więcej**.

| Ustawienie | Zakres (domyślnie) | Co robi |
| --- | --- | --- |
| Skala przestrzeni | 0,1–10× (1×) | Skaluje całą salę razem ze źródłem i słuchaczem (sala 50 m staje się salą 500 m). Odbicia przychodzą później, mody schodzą w dół, zanik się wydłuża. |
| Wydłużenie pogłosu | 0,25–8× (1×) | Mnoży czas zaniku z zachowaniem jego barwy; czasy odbić się nie zmieniają. |
| Pochłanianie ścian | 0–4× (1×) | Mnoży pochłanianie wszystkich materiałów. 0× = ściany idealnie odbijające, jakich nie ma w naturze. |
| Barwa pochłaniania | −1…+1 (0) | Nierealne materiały: +1 = do 4× więcej pochłaniania przy 16 kHz i 4× mniej przy 63 Hz (ciemniej), −1 odwrotnie. |
| Gęstość odbić | 0,01–10× (1×) | Liczba odbić na sekundę w ogonie. Poniżej 1× ogon jest rzadki i ziarnisty (słychać pojedyncze echa). |
| Prędkość dźwięku | 0,1–5× (1×) | Zmienia tylko prędkość dźwięku, bez zmiany gazu. Wolniej = późniejsze odbicia i niższe mody. |
| Pochłanianie w ośrodku | 0–50× (1×) | Mnoży tłumienie wysokich tonów przez gaz. 0× = gaz bez strat. |
| Rozciągnięcie odpowiedzi impulsowej | 0,25–4× (1×) | Jak spowolnienie nagrania: 2× = dwa razy dłużej i oktawę niżej. |
| Zamrożenie ogona | wył. / wł. | Od chwili zamrożenia ogon przestaje zanikać przez 12 s (barwa i poziom zostają), potem wygasa w 2 s. |
| Moment zamrożenia | 20–2000 ms (200 ms) | Która chwila pogłosu zostaje zamrożona: wcześniej = jaśniej, później = ciemniej. |

Wszystkie te ustawienia są parametrami wtyczki, więc można je automatyzować w DAW (także sam przełącznik trybu).

Ograniczenia: zamrożony ogon trwa 12 s (nie nieskończenie), a odpowiedź impulsowa ma najwyżej 15 s. Zmiany geometrii
w czasie (modulacja sali) nie są jeszcze dostępne.

# Presety

Preset to pełny opis przestrzeni: kształt i wymiary sali, materiały, ośrodek, położenie źródła i mikrofonów, tryb
i wartości kreatywne. Presety **nie zmieniają** Dry, Wet ani jakości symulacji (to ustawienia sesji).

Pasek presetów jest u góry okna:

- **lista presetów**: ma dwie rozwijane grupy, **Instrumenty** i **Pomieszczenia**; najedź na grupę, potem na kategorię
  i kliknij preset. Własne presety są w grupie **Moje presety**. Po zmianie dowolnego ustawienia przestrzeni nazwa dostaje dopisek „(zmieniony)”;
- **Zapisz...**: zapisuje bieżącą przestrzeń jako Twój preset (pyta o nazwę);
- **Usuń**: usuwa wybrany własny preset (wbudowanych nie można usunąć);
- **Folder**: otwiera folder z Twoimi presetami.

Wbudowane presety (80). Grupa **Pomieszczenia** (25):

- **Sale i pokoje:** Małe studio, Kabina wokalna, Salon, Studio nagrań, Sala koncertowa, Katedra, Kamienna komora,
  Hala przemysłowa, Duża aula, Drewniany pokój, Tunel, Próżnia.
- **Eksperymentalne gazy:** Kamienna komora z helem, Sala koncertowa w ksenonie, Studio w wodorze, Heliox 80/20,
  Piwnica z suchym CO₂, Rozrzedzone powietrze (10 kPa), Sprężone powietrze (1 MPa).
- **Kreatywne** (włączają tryb KREATYWNY): Przestrzeń nieskończona, Zamrożona katedra, Rozciągnięty drewniany pokój,
  Gigantyczna kamienna komora, Lustrzana sala, Ciemne ściany.

Grupa **Instrumenty** (55 presetów do produkcji muzycznej, nazwy angielskie):

- **Wokal męski** i **Wokal żeński** (po 6, strojone osobno): Studio, Intimate, Warm Plate, Modern Pop, Large Hall /
  Dream Hall, Deep Space / Air.
- **Perkusja** (9): werbel, stopa, tomy, cały zestaw, talerze, perkusjonalia.
- **Gitary** (9): elektryczna, akustyczna, solo.
- **Bas** (4), **Klawisze i fortepian** (8), **Smyczki i orkiestra** (5), **Efekty specjalne** (8).

Po najechaniu na preset podpowiedź pokazuje opis, przeznaczenie i **sugerowany poziom Wet** (przy Dry 0 dB). Preset nie
zmienia Wet sam, bo to ustawienie sesji; ustaw je ręcznie według podpowiedzi. Wtyczka nie ma osobnego pre-delay:
opóźnienie startu pogłosu wynika z odległości źródła od mikrofonów, którą ustawia preset.

Własne presety są zapisywane jako pliki `.spacepreset` w folderze `%APPDATA%\SPACE\SPACE REVERB\Presety`
(np. `C:\Users\<Ty>\AppData\Roaming\SPACE\SPACE REVERB\Presety`). Pliki można kopiować na inny komputer.
Odinstalowanie programu **nie usuwa** Twoich presetów. Nazwa wybranego presetu zapisuje się w projekcie DAW.
