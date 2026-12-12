# Raport etapu 3: biblioteka materiałów

Data: 2026-12-12.

## Co powstało

- **Moduł `engine/materials`** (bez JUCE): definicja materiału, biblioteka, modele fizyczne, przeliczenie materiału
  dla aktualnego ośrodka. Decyzje i ograniczenia: [ADR 0005](../adr/0005-materials.md).
- **Biblioteka 39 materiałów** w 15 kategoriach, z polskimi nazwami i opisami: beton, cegła, kamień, drewno, szkło,
  tynk, gips, metal, dywan, zasłony, tkanina, materiały akustyczne, pianka absorpcyjna, publiczność, twarde powierzchnie.
  Tabela z wartościami i źródłem każdej pozycji: [docs/materials.md](../materials.md).
  - 37 materiałów ma pochłanianie z tabel M. Vorländera (*Auralization*, 2008) w 6–7 pasmach oktawowych (125 Hz – 4/8 kHz).
  - 2 materiały (pianka 50 mm, pianka 50 mm ze szczeliną 100 mm) są liczone z modelu fizycznego (Miki 1990 + warstwy).
  - Każda wartość ma oznaczenie pochodzenia: literatura, ekstrapolacja (63 Hz, 16 kHz), model, szacunek.
- **Fizyka materiału**:
  - pochłanianie zależne od częstotliwości (9 pasm oktawowych) i od **kąta padania** (ściana lokalnie reagująca,
    impedancja dopasowana do danych), używane osobno dla każdego odbicia w źródłach pozornych i w ray tracingu;
  - **zależność od ośrodka**: impedancja ściany jest porównywana z ρc gazu; model warstw porowatych liczy się dla
    ρ i c gazu; rozpraszanie z chropowatości zależy od długości fali w gazie. Gdy wątek gazów doda nowe ośrodki,
    materiały zadziałają z nimi bez zmian w kodzie materiałów;
  - rozpraszanie z pomiaru (dyfuzor QRD, publiczność) lub z szacowanej chropowatości (model Kirchhoffa).
- **Materiały własne**: zapis i odczyt materiałów i całych bibliotek w JSON (tabela pasm albo warstwy fizyczne);
  w scenie JSON materiał można podać nazwą z biblioteki albo jako własny obiekt.
- **Wtyczka**: materiał dla wszystkich ścian naraz, osobny wybór dla każdej z 4 ścian („Jak Ściany” = bez zmiany),
  podłoga, sufit. Nowy materiał „Własny absorber porowaty” ustawiany trzema suwakami: grubość warstwy, opór przepływu
  powietrza, szczelina powietrzna. Nazwy parametrów i materiałów po polsku.
- **spacecli**: `spacecli materials` (tabela biblioteki), raport sceny pokazuje tabelę materiałów każdej powierzchni.
- **Przykładowe sceny**: `examples/scenes/materials_*.json` (ta sama sala 12×8×4 m z betonem, drewnem, zasłonami
  oraz kamienny kościół).

## Wyniki (T30 z symulacji, mikrofon L, oraz Eyring dla porównania, sekundy)

| Scena | 250 Hz | 500 Hz | 1 kHz | 2 kHz | 4 kHz |
| --- | --- | --- | --- | --- | --- |
| Sala 12×8×4 m, beton gładki | 15,4 (Eyring 15,4) | 9,1 (7,6) | 7,0 (7,0) | 5,8 (5,8) | 3,4 (2,2) |
| Ta sama sala, drewno | 1,46 (1,43) | 1,82 (1,83) | 2,00 (2,01) | 2,29 (2,32) | 2,05 (2,06) |
| Ta sama sala, zasłony + dywan + sufit akustyczny | 0,44 (0,38) | 0,30 (0,24) | 0,23 (0,18) | 0,20 (0,14) | 0,15 (0,10) |
| Kamienny kościół 30×14×16 m, bez ławek | 20,0 (20,2) | 13,8 (13,3) | 9,4 (9,3) | 6,9 (6,8) | 4,2 (3,9) |

Materiał zmienia czas pogłosu w tej samej sali od 0,2 s do kilkunastu sekund i zmienia barwę (drewno pochłania basy,
zasłony i dywan wysokie tony). Sala z samego betonu to praktycznie komora pogłosowa: wartości z tabel dla gładkiego
betonu są bardzo małe, a prawdziwe sale mają drzwi, okna i wyposażenie.

## Testy

38 testów silnika przechodzi (17 438 asercji), w tym 15 nowych dla materiałów:
biblioteka kompletna i poprawna fizycznie, odtworzenie wartości z tabel w powietrzu odniesienia, średnia Parisa
zgodna z pochłanianiem w polu rozproszonym, wzór zamknięty i odwrócenie impedancji, zależność od kąta (zero przy
padaniu stycznym, maksimum przy cos θ = 1/ζ), model warstw (szczelina bez strat nie pochłania, rezonans
ćwierćfalowy, pianka pochłania wysokie tony, szczelina dodaje basy), zgodność modelu Miki z Delany–Bazley,
wpływ ośrodka (hel), JSON materiałów i scen, symulacja kontra Sabine/Eyring, słyszalna zmiana pogłosu,
źródła pozorne z kątem odbicia. Test dymny wtyczki: beton daje ponad 100 razy więcej energii późnego pogłosu niż wełna
mineralna, grubszy własny absorber pochłania więcej, próżnia nadal daje dokładną ciszę.

## Ważne obserwacje

1. **Sabine i Eyring nie działają, gdy pochłanianie jest nierówno rozłożone, a ściany są gładkie.** Przykład: chłonna
   podłoga i sufit, gładkie ściany. Symulacja daje wtedy pogłos ok. 2 razy dłuższy niż Eyring, bo dźwięk biegnący
   poziomo między ścianami prawie nie trafia na pochłaniacze. To znane zjawisko (nie błąd); rozpraszanie na
   powierzchniach skraca ten pogłos (jest test, który to pokazuje).
2. **Analiza T30 w paśmie oktawowym** potrafi wskazać dłuższy czas, gdy sąsiednie pasmo ma dużo dłuższy pogłos (np.
   beton: 250 Hz ma 15 s, a 500 Hz 7,6 s). Wynika to z łagodnego przejścia między pasmami przy budowie odpowiedzi
   impulsowej (etap 2). Krzywa energii z ray tracingu w samym paśmie zgadza się z Eyringiem. Do poprawy w etapie
   modelu hybrydowego.
3. Odpowiedź impulsowa ma najwyżej 15 s; bardzo twarde i duże sale (beton, kościół w niskich pasmach) są ucinane
   (raport sceny ostrzega o tym).
4. **Poprawka po scaleniu:** długość odpowiedzi impulsowej liczono z Eyringa (1,4 × T60 + 0,1 s). W sali domyślnej
   wtyczki (8×6×3,5 m, płyta g-k, sufit akustyczny) Eyring daje 0,7 s, a symulacja 2,2 s, więc ogon był ucinany po 1,1 s.
   Teraz promienie są śledzone do górnej granicy zaniku (droga osiowa między dwiema ścianami), a odpowiedź kończy się
   10 % + 50 ms po spadku energii z symulacji o 60 dB we wszystkich pasmach (w tej sali: 2,4 s). Test to sprawdza.

## Czego jeszcze nie ma

- Zapis własnych materiałów z poziomu wtyczki i edycja pasm wymaga interfejsu (etap GUI). Silnik i format pliku są gotowe.
- Warstwy z tabel (np. tynk na cegle) nie są składane; składać można tylko warstwy modelu fizycznego.
- Membrany, płyty perforowane i rezonatory jako modele fizyczne: na razie tylko jako dane z tabel.
