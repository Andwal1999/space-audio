# Gazy i próżnia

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
