# Zakładki i ustawienia

Opis wszystkich ustawień. Kolumna „Tryb” mówi, czy ustawienie widać już w trybie PODSTAWOWY (P),
czy tylko w ZAAWANSOWANY (Z).

## POMIESZCZENIE

| Ustawienie | Zakres (domyślnie) | Tryb | Co robi |
| --- | --- | --- | --- |
| Długość | 2–50 m (8 m) | P | Oś X. Z szerokością i wysokością wyznacza kubaturę, czasy dojścia odbić i częstotliwości modów. |
| Szerokość | 2–40 m (6 m) | P | Oś Y, kierunek rozstawu mikrofonów L/P. Wąska sala daje wczesne odbicia boczne. |
| Wysokość | 2–25 m (3,5 m) | P | Oś Z. Niski sufit daje wczesne, mocne odbicie od sufitu. |

Większa sala to późniejsze odbicia i zwykle dłuższy pogłos. Kubaturę V widać w pasku stanu i w widoku 3D.

> **W przygotowaniu:** inne kształty niż prostopadłościan (kopuła, tunel, cylinder, katedra…). Obecna wersja liczy salę prostopadłościenną.

## MATERIAŁY

![Zakładka MATERIAŁY](img/editor_tab1.png)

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

![Zakładka OŚRODEK](img/editor_tab2.png)

| Ustawienie | Zakres (domyślnie) | Tryb | Co robi |
| --- | --- | --- | --- |
| Ośrodek | Powietrze, Próżnia, Hel, Wodór, Azot, Tlen, CO₂, Argon, Neon, Krypton, Ksenon | P | Gaz wypełniający salę. |
| Domieszka | Brak lub drugi gaz | Z | Drugi gaz zmieszany z głównym, np. hel w powietrzu. |
| Udział domieszki | 0–100 % (0 %) | Z | Udział objętościowy drugiego gazu. |
| Temperatura | −50…100 °C (20 °C) | P | Zmienia prędkość dźwięku i pochłanianie w gazie. |
| Wilgotność | 0–100 % (50 %) | Z | Para wodna w gazie. W powietrzu zmienia wysokie tony, w CO₂ działa bardzo mocno. |
| Ciśnienie | 1–1000 kPa (101,3 kPa) | Z | Niższe ciśnienie: mniejsza gęstość, mocniejsze tłumienie góry pasma. Prędkość dźwięku prawie się nie zmienia. |

Pod ustawieniami silnik wypisuje obliczone wielkości: prędkość dźwięku c, gęstość ρ, impedancję Z, wykładnik γ
(w trybie ZAAWANSOWANY także pochłanianie w gazie przy 1, 4 i 16 kHz). Więcej w rozdziale „Gazy i próżnia”.

## ŹRÓDŁO i SŁUCHACZ

![Zakładka ŹRÓDŁO](img/editor_tab3.png)

| Ustawienie | Zakres (domyślnie) | Tryb | Co robi |
| --- | --- | --- | --- |
| Źródło X / Y | 5–95 % (25 % / 50 %) | P | Położenie źródła wzdłuż długości / szerokości, jako procent wymiaru (obok w metrach). |
| Źródło Z | 5–95 % (45 %) | Z | Wysokość źródła nad podłogą. |
| Słuchacz X / Y | 5–95 % (70 % / 50 %) | P | Położenie pary mikrofonów. |
| Słuchacz Z | 5–95 % (45 %) | Z | Wysokość mikrofonów. |
| Rozstaw mikrofonów (AB) | 0–2 m (0,4 m) | Z | Odległość lewego i prawego mikrofonu dookólnego. 0 m = mono, więcej = szersza stereofonia. |

Położenia podaje się w procentach, więc przy zmianie wymiarów sali źródło i mikrofony zostają w tym samym miejscu
względem ścian. Najwygodniej przesuwać je myszą w widoku 3D.

![Zakładka SŁUCHACZ](img/editor_tab4.png)

## MIKS

![Zakładka MIKS](img/editor_tab5.png)

| Ustawienie | Zakres (domyślnie) | Tryb | Co robi |
| --- | --- | --- | --- |
| Dry (sygnał oryginalny) | −60…0 dB (0 dB) | P | Poziom sygnału wejściowego. Jest poza symulacją, więc słychać go także w próżni. |
| Wet (pogłos) | −60…+12 dB (−6 dB) | P | Poziom symulowanej sali (odbicia i pogłos). |
| Jakość symulacji | Szkic / Pełna (Pełna) | Z | Szkic: szybki podgląd (4000 promieni, odbicia do 2. rzędu). Pełna: po szkicu liczona jest dokładna wersja (30 000 promieni, odbicia do 3. rzędu). |

Przy dużych salach i pełnej jakości obliczenia trwają dłużej (do kilku sekund). Dźwięk w tym czasie nie zatrzymuje się:
gra poprzednia wersja sali, aż gotowa będzie nowa.
