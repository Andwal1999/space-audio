# Sekcje i ustawienia

Opis wszystkich ustawień inspektora (prawa strona okna). Kolumna „Tryb” mówi, czy ustawienie widać od razu (P),
czy dopiero po kliknięciu **Więcej (N)** na końcu sekcji albo po włączeniu *Pokaż wszystkie parametry* w ustawieniach (Z).

## KSZTAŁT I WYMIARY

![Inspektor ze wszystkimi parametrami](img/editor_advanced.png)

| Ustawienie | Zakres (domyślnie) | Tryb | Co robi |
| --- | --- | --- | --- |
| Kształt sali | 13 kształtów (Prostopadłościan) | P | Geometria sali. Każdy kształt jest liczony na własnej siatce 3D. |
| Długość | 2–50 m (8 m) | P | Oś X. Z szerokością i wysokością wyznacza kubaturę, czasy dojścia odbić i częstotliwości modów. |
| Szerokość | 2–40 m (6 m) | P | Oś Y, kierunek rozstawu mikrofonów L/P. Wąska sala daje wczesne odbicia boczne. |
| Wysokość | 2–25 m (3,5 m) | P | Oś Z. Niski sufit daje wczesne, mocne odbicie od sufitu. |
| Promień zaokrąglenia narożników | 0–10 m (1,5 m) | P | Tylko „Zaokrąglone narożniki”. Okrągłe narożniki rozpraszają odbicia narożne. |
| Odchylenie ścian bocznych | 0–15° (5°) | P | Tylko „Nieregularny”. Ściany nie są równoległe, więc słabnie echo trzepoczące. |
| Pochylenie sufitu | −15…15° (4°) | P | Tylko „Nieregularny”. Usuwa równoległą parę podłoga–sufit. |
| Wysokość sklepienia / dachu | 0–90 % (35 %) | P | Sala ze sklepieniem, katedra, sala koncertowa, hala, kopuła: część wysokości zajęta przez sklepienie lub dach. |
| Krzywizna sklepienia | 0–100 % (100 %) | P | 0 % = proste (dach dwuspadowy, łuk ostry, stożek), 100 % = okrągłe. Okrągłe sklepienia skupiają odbicia. |

Panel pokazuje tylko suwaki, których używa wybrany kształt (sześcian i kula mają jeden wymiar). Pod suwakami widać
kubaturę i powierzchnię sali obliczone z siatki.

**Kształty** są w trzech rodzinach; w obrębie rodziny suwaki zmieniają salę płynnie, zmiana rodziny to skok:

- **prostopadłościenne:** prostopadłościan, sześcian, nieregularny (ściany nierównoległe, pochylony sufit), zaokrąglone narożniki;
- **sklepione:** sala ze sklepieniem, tunel, katedra (bazylika z nawami bocznymi), sala koncertowa z balkonami,
  hala przemysłowa (dach szedowy);
- **okrągłe:** walec, kopuła, elipsoida, kula.

![Katedra](img/shape_cathedral.png)

![Kopuła](img/shape_dome.png)

Płaskie powierzchnie odbijają jak lustra, zakrzywione są śledzone promieniami, więc słychać skupianie przez sklepienia
i kopuły (kula brzmi długo i „metalicznie”, bo prawie nie rozprasza: to fizyka, nie błąd). Powierzchnie dostają materiał
ścian, podłogi albo sufitu według kierunku, w którym są zwrócone (sklepienia i kopuły: materiał sufitu).
Źródło i mikrofony są automatycznie trzymane wewnątrz bryły. Kształty okrągłe liczą się dłużej (do ok. 5 s w pełnej jakości).

## MATERIAŁY


| Ustawienie | Tryb | Co robi |
| --- | --- | --- |
| Ściany | P | Materiał wszystkich czterech ścian. |
| Ściana przednia / tylna / lewa / prawa | Z | Osobny materiał jednej ściany; „Jak Ściany” = materiał wybrany wyżej. Przednia jest za źródłem, tylna za słuchaczem. |
| Podłoga | P | Materiał podłogi. |
| Sufit | P | Materiał sufitu. |
| Własny absorber: grubość | Z | 5–300 mm. Grubsza warstwa pochłania niższe częstotliwości. |
| Własny absorber: opór przepływu | Z | 1–100 kPa·s/m². Mały = lekka, otwarta wełna; duży = gęsty filc. |
| Własny absorber: szczelina powietrzna | Z | 0–500 mm. Szczelina za warstwą przesuwa pochłanianie w dół pasma. |

Każdy materiał ma pochłanianie i rozpraszanie w 9 pasmach oktawowych (63 Hz – 16 kHz), a jego zachowanie zależy też od kąta
padania fali i od gazu w sali. Biblioteka ma 39 materiałów z literatury (Vorländer, *Auralization*, 2008), m.in.: beton,
cegła, kamień, marmur, drewno, szkło, tynk, płyty gipsowe, metal, wykładziny i dywany, zasłony, tkaniny, panele akustyczne,
wełna mineralna, pianki, dyfuzor QRD, fotele i publiczność. Pełną tabelę wartości znajdziesz w
*Start → SPACE REVERB → Biblioteka SPACE REVERB → materialy.md*. Materiały oznaczone „(szacunek)” lub „model fizyczny” nie
pochodzą z pomiaru.

Własny absorber porowaty liczony jest modelem Mikiego. Aby go użyć, wybierz go jako materiał wybranej powierzchni,
a potem ustaw jego parametry.

Twarde ściany (beton, kamień, szkło) dają długi i jasny pogłos, miękkie (zasłony, pianka, wełna) krótki i ciemny.
Gładkie ściany przy pochłaniającym suficie mogą dać pogłos „dwuetapowy” (szybki początek, długi ogon): to prawdziwe
zjawisko fizyczne, a nie błąd.

## OŚRODEK

![Sekcja OŚRODEK z cieczą](img/editor_liquid_water.png)

| Ustawienie | Zakres (domyślnie) | Tryb | Co robi |
| --- | --- | --- | --- |
| Ośrodek | Powietrze, Próżnia, Hel, Wodór, Azot, Tlen, CO₂, Argon, Neon, Krypton, Ksenon | P | Gaz wypełniający salę. |
| Domieszka | Brak lub drugi gaz | Z | Drugi gaz zmieszany z głównym, np. hel w powietrzu. |
| Udział domieszki | 0–100 % (0 %) | Z | Udział objętościowy drugiego gazu. |
| Temperatura | −50…100 °C (20 °C) | P | Zmienia prędkość dźwięku i pochłanianie w gazie. |
| Wilgotność | 0–100 % (50 %) | Z | Para wodna w gazie. W powietrzu zmienia wysokie tony, w CO₂ działa bardzo mocno. |
| Ciśnienie | 1–1000 kPa (101,3 kPa) | Z | Niższe ciśnienie: mniejsza gęstość, mocniejsze tłumienie góry pasma. Prędkość dźwięku prawie się nie zmienia. |
| Ciecz | Brak, 3 rodzaje wody, 9 gazów skroplonych, 2 kwasy (Brak) | P | Wypełnia salę cieczą zamiast gazu. Gdy wybrana jest ciecz, ustawienia gazu (domieszka, temperatura gazu, wilgotność) są ukryte. |
| Temperatura cieczy | 0–100 % zakresu cieczy (50 % = typowa) | P | 0 % = punkt topnienia, 50 % = temperatura typowa (pokojowa albo wrzenie przy 1 atm), 100 % = górna granica. Obok widać °C. |
| Zasolenie | 0–42 PSU (35) | P | Tylko woda morska. Ocean ≈ 35, Bałtyk ≈ 7. |
| Lustro cieczy u góry | wył./wł. (wył.) | P | Sufit staje się powierzchnią cieczy (nad nią gaz), jak w basenie lub zbiorniku. |

Pod ustawieniami silnik wypisuje obliczone wielkości: prędkość dźwięku c, gęstość ρ, impedancję Z, wykładnik γ
(po rozwinięciu „Więcej” także pochłanianie w gazie przy 1, 4 i 16 kHz). Dla cieczy wypisuje też temperaturę i ciśnienie
naprawdę użyte w obliczeniach. Więcej w rozdziale „Gazy, próżnia i ciecze”.

## POZYCJE (źródło i słuchacz)

| Ustawienie | Zakres (domyślnie) | Tryb | Co robi |
| --- | --- | --- | --- |
| Źródło X / Y | 5–95 % (25 % / 50 %) | P | Położenie źródła wzdłuż długości / szerokości (pokazane w metrach; wpisz „%”, aby podać procent wymiaru). |
| Źródło Z | 5–95 % (45 %) | Z | Wysokość źródła nad podłogą. |
| Słuchacz X / Y | 5–95 % (70 % / 50 %) | P | Położenie pary mikrofonów. |
| Słuchacz Z | 5–95 % (45 %) | Z | Wysokość mikrofonów. |
| Rozstaw mikrofonów (AB) | 0–2 m (0,4 m) | Z (i pokrętło STEREO) | Odległość lewego i prawego mikrofonu dookólnego. 0 m = mono, więcej = szersza stereofonia. |

Położenia są zapisane jako procent wymiaru sali, więc przy zmianie wymiarów sali źródło i mikrofony zostają w tym samym miejscu
względem ścian. Najwygodniej przesuwać je myszą w widoku 3D albo pokrętłem ODLEGŁOŚĆ.

## MIKS

Blok **MIKS** w łańcuchu sygnału otwiera tę sekcję. Suchy i Mokry są też zawsze pod ręką jako pokrętła na dole okna,
a jakość symulacji w ustawieniach (koło zębate).

![Sekcja MIKS](img/editor_mix.png)

| Ustawienie | Zakres (domyślnie) | Tryb | Co robi |
| --- | --- | --- | --- |
| Suchy (Dry) | −60…0 dB (0 dB) | P | Poziom sygnału wejściowego. Jest poza symulacją, więc słychać go także w próżni. |
| Mokry (Wet) | −60…+12 dB (−6 dB) | P | Poziom symulowanej sali (odbicia i pogłos). |
| Jakość symulacji | Szkic / Pełna (Pełna) | P | Szkic: szybki podgląd (4000 promieni, odbicia do 2. rzędu). Pełna: po szkicu liczona jest dokładna wersja (30 000 promieni, odbicia do 3. rzędu). |

Przy dużych salach i pełnej jakości obliczenia trwają dłużej (do kilku sekund). Dźwięk w tym czasie nie zatrzymuje się:
gra poprzednia wersja sali, aż gotowa będzie nowa.
