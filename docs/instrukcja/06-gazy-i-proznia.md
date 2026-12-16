# Gazy, próżnia i ciecze

Gaz zmienia brzmienie sali na trzy sposoby:

1. **Prędkość dźwięku.** W helu (ok. 1000 m/s) odbicia przychodzą prawie 3 razy wcześniej niż w powietrzu (343 m/s),
   są gęstsze, a mody sali leżą wyżej: sala brzmi jak dużo mniejsza. W ksenonie (ok. 175 m/s) jest odwrotnie.
2. **Pochłanianie w samym gazie.** Gaz tłumi wysokie tony tym mocniej, im dłuższa droga dźwięku. Bardzo silnie robi to
   suchy CO₂ i powietrze pod niskim ciśnieniem; lekka wilgotność w CO₂ usuwa większość tego efektu.
3. **Impedancja ρc.** Od niej zależy, jak gaz współpracuje z materiałami ścian.

![Hel z domieszką powietrza](img/editor_gas.png)

Skąd biorą się liczby:

- **Powietrze** liczone jest według normy **ISO 9613-1** (temperatura −20…50 °C, wilgotność 10…100 %, ciśnienie
  50…200 kPa, pasma do 10 kHz). Poza tym zakresem wartości są ekstrapolowane i program pokazuje uwagę.
- **Pozostałe gazy i mieszaniny** liczone są modelem fizycznym (klasyczne pochłanianie + relaksacja molekularna).
  Prędkość dźwięku i gęstość są dokładne, pochłanianie jest **szacowane** (zwykle z dokładnością 20–30 %).
- Przy skrajnych ustawieniach (np. bardzo niska temperatura, wysokie ciśnienie) program ostrzega, że gaz by się skroplił
  albo że model jest poza zakresem.

## Próżnia

![Tryb próżni](img/editor_vacuum.png)

W próżni dźwięk **nie rozchodzi się** jako fala akustyczna. SPACE REVERB niczego tu nie udaje: nie ma odbić, nie ma
pogłosu, symulowany tor jest cichy, a widok 3D pokazuje napis PRÓŻNIA. Słychać tylko sygnał **Dry**, bo jest on
poza symulacją (to sygnał, który wszedł do wtyczki). Ustaw Dry na −60 dB, aby usłyszeć pełną ciszę.

## Ciecze

W zakładce **OŚRODEK**, w polu **Ciecz**, można wypełnić salę cieczą zamiast gazu. Są trzy grupy:

| Grupa | Ciecze | Skąd dane |
| --- | --- | --- |
| **WODA** | słodka, morska (zasolenie), ciężka (D₂O) | woda i D₂O: równania stanu IAPWS (program CoolProp); woda morska: wzory UNESCO 1983 i model pochłaniania Francois-Garrison |
| **GAZY SKROPLONE** | azot, tlen, argon, hel, wodór, LNG (metan), LPG (propan), CO₂, amoniak | równania stanu z programu CoolProp (te same, których używa przemysł i NIST) |
| **KWASY** | siarkowy 85 %, octowy lodowaty | po jednym opublikowanym pomiarze w temperaturze pokojowej (szacunek) |

![Sala wypełniona wodą słodką, z lustrem cieczy u góry](img/editor_liquid_water.png)

![Ta sama sala wypełniona ciekłym azotem](img/editor_liquid_nitrogen.png)

### Co ciecz zmienia w brzmieniu

1. **Prędkość dźwięku.** W wodzie ok. 1480 m/s, ponad 4 razy szybciej niż w powietrzu. Odbicia przychodzą dużo
   wcześniej i są dużo gęstsze, mody sali leżą ponad 4 razy wyżej: ta sama sala brzmi jak znacznie mniejsza.
   W ciekłym helu dźwięk biegnie tylko ok. 180 m/s, w ciekłym amoniaku ok. 1740 m/s.
2. **Ściany.** W powietrzu prawie każda twarda ściana odbija prawie wszystko. Ciecz ma impedancję (ρc) setki
   i tysiące razy większą niż powietrze, więc część dźwięku **przechodzi w ścianę** i ginie. Silnik liczy to z
   gęstości i prędkości fal w materiale ściany (fala podłużna i poprzeczna) i z kąta padania: fale padające
   ukośnie, powyżej kąta krytycznego, odbijają się całkowicie. Dlatego basen z płytkami brzmi krótko i gęsto, a
   zbiornik stalowy z ciekłym azotem dzwoni bardzo długo (stal ma ogromną impedancję w porównaniu z azotem).
3. **Lustro cieczy.** Gdy włączysz **Lustro cieczy u góry**, sufit staje się powierzchnią cieczy, nad którą jest
   gaz. Odbija prawie wszystko, ale z **odwróconą fazą** (ciśnienie zmienia znak), a pionowe mody sali stają się
   ćwierćfalowe (najniższy ma częstotliwość c / 4H zamiast c / 2H). To zmienia barwę niskich tonów.
4. **Pochłanianie w samej cieczy** jest w paśmie akustycznym bardzo małe (w wodzie morskiej przy 10 kHz ok. 1 dB na
   kilometr). Słychać je dopiero w dużych zbiornikach i przy wysokich tonach. Woda morska ma dodatkowe
   pochłanianie przez kwas borowy (okolice 1 kHz) i siarczan magnezu (okolice 100 kHz).

Materiały porowate i miękkie (wełna, pianki, tkaniny, wykładziny, publiczność) w cieczy nasiąkają i stają się prawie
przezroczyste: odbija ściana za nimi (przyjmujemy beton). Twarde materiały (beton, cegła, kamień, płytki, szkło,
drewno, gips, stal) mają w programie typowe gęstości i prędkości fal; to wartości szacunkowe, prawdziwe materiały
różnią się o ±20 % i więcej.

### Temperatura i ciśnienie cieczy

Każda ciecz istnieje tylko w pewnym zakresie temperatur. Suwak **Temperatura cieczy** działa w procentach tego
zakresu: 0 % to punkt topnienia, 50 % temperatura typowa (dla wody 20 °C, dla ciekłego azotu −195,8 °C, czyli wrzenie
przy ciśnieniu atmosferycznym), 100 % górna granica (gdzie ciśnienie pary dochodzi do 1000 kPa). Obok procentów
widać wartość w °C.

Jeśli ustawione **Ciśnienie** jest niższe niż ciśnienie wrzenia w tej temperaturze (np. LPG w 20 °C potrzebuje
ok. 836 kPa), ciecz by wrzała. Program liczy wtedy ciecz w **zamkniętym zbiorniku pod ciśnieniem pary nasyconej** i
pokazuje to w uwagach oraz w wypisanych wartościach. Na same właściwości cieczy ciśnienie wpływa bardzo słabo.

### Czego model cieczy nie uwzględnia (uczciwie)

- **Ściany jako półprzestrzeń.** Ściana jest traktowana jak bardzo gruba warstwa materiału. Cienkie ścianki (np. blacha
  zbiornika z powietrzem na zewnątrz) drgają jak membrany i przy niskich tonach zachowują się inaczej; tego nie
  modelujemy. Model najlepiej pasuje do basenu w gruncie albo grubościennego zbiornika.
- **Chropowatość i drobne straty.** Gładkie, sztywne ściany przy cieczach lekkich (hel, wodór) odbijają prawie całą
  energię, więc pogłos bywa bardzo długi (do limitu 15 s). W rzeczywistości dochodzą straty, których nie znamy
  dokładnie (pory, drgania konstrukcji). W trybie KREATYWNYM można skrócić pogłos suwakiem **Wydłużenie pogłosu**.
- **Mody a ściany w cieczy.** Tłumienie modów (niskie tony) liczone jest z pochłaniania uśrednionego po kątach, a
  dalszy pogłos z pochłaniania zależnego od kąta. W cieczach niskie tony mogą więc wybrzmiewać krócej niż średnie.
- **Kwasy** mają stałe właściwości zmierzone w ok. 20 °C; ich zmiany z temperaturą i ciśnieniem nie są modelowane,
  dlatego zakres temperatur jest wąski.
- **Hel** jest liczony jako ciecz zwykła (hel I, powyżej 2,17 K). Nadciekły hel II i jego „drugi dźwięk” nie są
  modelowane.
- **Źródło dźwięku** ma zawsze to samo ciśnienie w odległości 1 m. Prawdziwy głośnik w wodzie wypromieniowałby
  dużo większe ciśnienie niż w powietrzu; tego sprzężenia nie stosujemy, żeby poziom pogłosu był porównywalny.
- Ciecz wypełnia całą salę jednorodnie (bez warstw, pęcherzyków gazu, prądów).
