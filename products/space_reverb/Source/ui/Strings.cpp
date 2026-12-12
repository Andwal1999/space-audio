#include "Strings.h"
#include <atomic>
#include <cmath>
#include <cstring>

namespace spacereverb::i18n {

namespace {
struct Entry { const char* key; const char* en; const char* pl; };

// Source files are UTF-8 (MSVC builds with /utf-8). Keep every user-visible text here.
const Entry kTable[] = {
    // ---- product, header, modes
    {"title", "SPACE REVERB", "SPACE REVERB"},
    {"subtitle", "physical acoustic simulation", "fizyczna symulacja akustyczna"},
    {"basic", "BASIC", "PODSTAWOWY"},
    {"advanced", "ADVANCED", "ZAAWANSOWANY"},
    {"basic.tip", "Only the most important controls.", "Tylko najważniejsze ustawienia."},
    {"advanced.tip", "All controls, per-band decay times and room modes.", "Wszystkie ustawienia, czasy pogłosu w pasmach i mody pomieszczenia."},

    // ---- panels
    {"tab.room", "ROOM", "POMIESZCZENIE"},
    {"tab.materials", "MATERIALS", "MATERIAŁY"},
    {"tab.medium", "MEDIUM", "OŚRODEK"},
    {"tab.source", "SOURCE", "ŹRÓDŁO"},
    {"tab.listener", "LISTENER", "SŁUCHACZ"},
    {"tab.mix", "MIX", "MIKS"},

    // ---- parameter names (also used as DAW parameter names)
    {"room_length", "Length", "Długość"},
    {"room_width", "Width", "Szerokość"},
    {"room_height", "Height", "Wysokość"},
    {"walls_material", "Walls", "Ściany"},
    {"floor_material", "Floor", "Podłoga"},
    {"ceiling_material", "Ceiling", "Sufit"},
    {"medium", "Medium", "Ośrodek"},
    {"temperature", "Temperature", "Temperatura"},
    {"humidity", "Humidity", "Wilgotność"},
    {"admixture", "Admixture", "Domieszka"},
    {"admixture_fraction", "Admixture share", "Udział domieszki"},
    {"pressure", "Pressure", "Ciśnienie"},
    {"source_x", "Source X (along length)", "Źródło X (wzdłuż długości)"},
    {"source_y", "Source Y (along width)", "Źródło Y (wzdłuż szerokości)"},
    {"source_z", "Source Z (height)", "Źródło Z (wysokość)"},
    {"listener_x", "Listener X (along length)", "Słuchacz X (wzdłuż długości)"},
    {"listener_y", "Listener Y (along width)", "Słuchacz Y (wzdłuż szerokości)"},
    {"listener_z", "Listener Z (height)", "Słuchacz Z (wysokość)"},
    {"mic_spacing", "Mic spacing (AB)", "Rozstaw mikrofonów (AB)"},
    {"dry_level", "Dry", "Dry (sygnał oryginalny)"},
    {"wet_level", "Wet", "Wet (pogłos)"},
    {"quality", "Simulation quality", "Jakość symulacji"},

    // ---- parameter help: what each control does physically
    {"help.room_length",
     "Room length (X axis). With width and height it sets the volume, the arrival times of reflections and the room mode frequencies. A bigger room gives later reflections and usually a longer reverb.",
     "Długość sali (oś X). Razem z szerokością i wysokością wyznacza kubaturę, czasy dojścia odbić i częstotliwości modów. Większa sala to późniejsze odbicia i zwykle dłuższy pogłos."},
    {"help.room_width",
     "Room width (Y axis), the direction in which the left and right microphones are spaced. Narrow rooms give early side reflections.",
     "Szerokość sali (oś Y), czyli kierunek, w którym rozstawione są lewy i prawy mikrofon. Wąska sala daje wczesne odbicia boczne."},
    {"help.room_height",
     "Floor to ceiling distance (Z axis). A low ceiling gives an early, strong ceiling reflection.",
     "Odległość podłoga–sufit (oś Z). Niski sufit daje wczesne, mocne odbicie od sufitu."},
    {"help.floor_material", "Material of the floor, with its own absorption and scattering per band.",
     "Materiał podłogi, z własnym pochłanianiem i rozpraszaniem w każdym paśmie."},
    {"help.ceiling_material", "Material of the ceiling, with its own absorption and scattering per band.",
     "Materiał sufitu, z własnym pochłanianiem i rozpraszaniem w każdym paśmie."},
    {"help.materials.note",
     "Absorption and scattering come from the documented material library (literature data); the custom absorber is computed with the Miki model.",
     "Pochłanianie i rozpraszanie pochodzą z udokumentowanej biblioteki materiałów (dane z literatury); własny absorber jest liczony modelem Mikiego."},
    {"help.walls_material",
     "Material of all four side walls: how much energy they absorb in each band (63 Hz to 16 kHz) and how much they scatter. Harder walls give a longer, brighter reverb. Each wall can be overridden in ADVANCED.",
     "Materiał wszystkich czterech ścian: ile energii pochłaniają w każdym paśmie (od 63 Hz do 16 kHz) i jak mocno rozpraszają odbicia. Twardsze ściany dają dłuższy i jaśniejszy pogłos. W trybie ZAAWANSOWANY każdą ścianę można ustawić osobno."},
    {"help.wall_front_material", "Wall behind the source (x = 0). \"Same as Walls\" uses the material chosen above.",
     "Ściana za źródłem (x = 0). „Jak Ściany” oznacza materiał wybrany wyżej."},
    {"help.wall_back_material", "Wall behind the listener (x = length).", "Ściana za słuchaczem (x = długość)."},
    {"help.wall_left_material", "Wall on the left microphone side.", "Ściana po stronie lewego mikrofonu."},
    {"help.wall_right_material", "Wall on the right microphone side.", "Ściana po stronie prawego mikrofonu."},
    {"help.custom_absorber_thickness",
     "Thickness of the porous layer of the custom absorber (choose \"Custom porous absorber\" as a surface material). Thicker layers absorb lower frequencies.",
     "Grubość warstwy porowatej własnego absorbera (wybierz go jako materiał powierzchni). Grubsza warstwa pochłania niższe częstotliwości."},
    {"help.custom_absorber_flow_resistivity",
     "Airflow resistivity of the porous material: low = open, light wool; high = dense felt. Medium values usually absorb best.",
     "Opór przepływu powietrza przez materiał: mały to lekka, otwarta wełna, duży to gęsty filc. Zwykle najlepiej pochłaniają wartości średnie."},
    {"help.custom_absorber_air_gap",
     "Air gap behind the porous layer. A gap moves absorption towards lower frequencies without a thicker layer.",
     "Szczelina powietrzna za warstwą porowatą. Przesuwa pochłanianie w stronę niskich częstotliwości bez pogrubiania warstwy."},
    {"help.medium",
     "The gas that fills the room: air, vacuum or one of nine gases. The gas sets the speed of sound (reflection times, echo density, room modes) and how strongly the gas itself absorbs high frequencies. Air follows ISO 9613-1; other gases use a physical model (estimated absorption). Vacuum: no propagation, no reflections, no reverb.",
     "Gaz wypełniający salę: powietrze, próżnia albo jeden z dziewięciu gazów. Od gazu zależy prędkość dźwięku (kiedy przychodzą odbicia, jak są gęste, jak wysoko leżą mody sali) i to, jak mocno sam gaz pochłania wysokie tony. Powietrze liczone według normy ISO 9613-1, inne gazy modelem fizycznym (pochłanianie szacowane). Próżnia: dźwięk się nie rozchodzi, nie ma odbić ani pogłosu."},
    {"help.admixture",
     "A second gas mixed into the main one, e.g. helium into air. None = pure gas.",
     "Drugi gaz dodany do głównego, np. hel do powietrza. Brak = czysty gaz."},
    {"help.admixture_fraction",
     "Share of the admixture by volume (mole fraction). 50 % helium in air gives a speed of sound between the two gases.",
     "Udział domieszki w objętości (ułamek molowy). 50 % helu w powietrzu daje prędkość dźwięku pośrednią między tymi gazami."},
    {"help.temperature",
     "Gas temperature, -50 to 100 °C. It changes the speed of sound (about 343 m/s in air at 20 °C), and with it the reflection times and the room modes, as well as the absorption in the gas.",
     "Temperatura gazu, od -50 do 100 °C. Zmienia prędkość dźwięku (w powietrzu około 343 m/s przy 20 °C), a przez nią czasy odbić i mody sali, oraz pochłanianie w gazie."},
    {"help.humidity",
     "Relative humidity: water vapour added to any gas (0 % = perfectly dry). In air it mainly changes the absorption of high frequencies. In CO2 it is decisive: dry CO2 absorbs highs very strongly, a little water vapour removes most of that.",
     "Wilgotność względna: para wodna dodana do każdego gazu (0 % = gaz całkiem suchy). W powietrzu zmienia głównie pochłanianie wysokich tonów. W CO₂ jest decydująca: suchy CO₂ bardzo mocno tłumi górę pasma, odrobina pary wodnej usuwa większość tego efektu."},
    {"help.pressure",
     "Gas pressure, 1 to 1000 kPa (101.3 kPa = sea level). Lower pressure means lower density and impedance and stronger absorption of high frequencies in the gas; the speed of sound barely changes.",
     "Ciśnienie gazu, od 1 do 1000 kPa (101,3 kPa = poziom morza). Niższe ciśnienie to mniejsza gęstość i impedancja oraz mocniejsze pochłanianie wysokich tonów w gazie; prędkość dźwięku prawie się nie zmienia."},
    {"help.source_x", "Source position along the room length, as a share of the length. You can also drag the source in the 3D view.",
     "Położenie źródła wzdłuż długości sali, jako procent długości. Źródło można też przeciągać w widoku 3D."},
    {"help.source_y", "Source position along the room width, as a share of the width.",
     "Położenie źródła wzdłuż szerokości sali, jako procent szerokości."},
    {"help.source_z", "Source height above the floor, as a share of the room height. In the 3D view: Shift + drag.",
     "Wysokość źródła nad podłogą, jako procent wysokości sali. W widoku 3D: Shift + przeciąganie."},
    {"help.listener_x", "Position of the microphone pair along the room length. You can also drag it in the 3D view.",
     "Położenie pary mikrofonów wzdłuż długości sali. Można ją też przeciągać w widoku 3D."},
    {"help.listener_y", "Position of the microphone pair along the room width.",
     "Położenie pary mikrofonów wzdłuż szerokości sali."},
    {"help.listener_z", "Microphone height above the floor. In the 3D view: Shift + drag.",
     "Wysokość mikrofonów nad podłogą. W widoku 3D: Shift + przeciąganie."},
    {"help.mic_spacing",
     "Distance between the left and right omnidirectional microphones (AB pair, along the width). 0 m gives mono; a wider spacing gives a wider stereo image.",
     "Odległość między lewym i prawym mikrofonem dookólnym (para AB, wzdłuż szerokości). 0 m daje mono, większy rozstaw daje szerszą stereofonię."},
    {"help.dry_level", "Level of the original signal. It is outside the simulation, so it stays audible in vacuum.",
     "Poziom sygnału oryginalnego. Jest poza symulacją, więc słychać go także w próżni."},
    {"help.wet_level", "Level of the simulated room: reflections and reverb.",
     "Poziom symulowanej sali: odbić i pogłosu."},
    {"help.quality",
     "Draft: quick preview (4,000 rays, reflections up to order 2). Full: after the draft, the accurate version is computed (30,000 rays, reflections up to order 3).",
     "Szkic: szybki podgląd (4000 promieni, odbicia do 2. rzędu). Pełna: po szkicu liczona jest dokładna wersja (30 000 promieni, odbicia do 3. rzędu)."},

    {"medium.computed", "Computed by the engine for this state:", "Obliczone przez silnik dla tego stanu:"},
    {"medium.attenuation", "Absorption in the gas at 1k / 4k / 16k Hz:", "Pochłanianie w gazie przy 1k / 4k / 16k Hz:"},

    // ---- choice values
    {"Air", "Air", "Powietrze"},
    {"Powietrze", "Air", "Powietrze"},
    {"Próżnia", "Vacuum", "Próżnia"},
    {"Hel", "Helium", "Hel"},
    {"Wodór", "Hydrogen", "Wodór"},
    {"Azot", "Nitrogen", "Azot"},
    {"Tlen", "Oxygen", "Tlen"},
    {"Dwutlenek węgla (CO₂)", "Carbon dioxide (CO₂)", "Dwutlenek węgla (CO₂)"},
    {"Ksenon", "Xenon", "Ksenon"},
    {"Brak", "None", "Brak"},
    {"help.medium.note", "Wall materials keep their measured data; their interaction with the gas goes through its impedance ρc.",
     "Materiały ścian zachowują dane z pomiarów; ich współpraca z gazem uwzględniana jest przez impedancję ρc gazu."},
    {"Vacuum", "Vacuum", "Próżnia"},
    {"Draft", "Draft", "Szkic"},
    {"Full", "Full", "Pełna"},
    {"Treated plaster (illustrative)", "Treated plaster (illustrative)", "Tynk akustyczny (przykładowy)"},
    {"Wooden floor (illustrative)", "Wooden floor (illustrative)", "Podłoga drewniana (przykładowa)"},
    {"Acoustic ceiling (illustrative)", "Acoustic ceiling (illustrative)", "Sufit akustyczny (przykładowy)"},
    {"Wood panelling (illustrative)", "Wood panelling (illustrative)", "Boazeria drewniana (przykładowa)"},
    {"Audience seating (illustrative)", "Audience seating (illustrative)", "Widownia z fotelami (przykładowa)"},
    {"Rough stone (illustrative)", "Rough stone (illustrative)", "Surowy kamień (przykładowy)"},

    // ---- status line
    {"status.starting", "Starting the simulation...", "Uruchamianie symulacji..."},
    {"status.computing", "Computing...", "Obliczanie..."},
    {"status.draft", "Draft ready, computing full quality...", "Szkic gotowy, trwa obliczanie pełnej jakości..."},
    {"status.draftOnly", "Draft quality", "Jakość: szkic"},
    {"status.full", "Full quality", "Jakość: pełna"},
    {"status.error", "Simulation error: %1", "Błąd symulacji: %1"},
    {"status.vacuum", "VACUUM: no acoustic propagation", "PRÓŻNIA: brak propagacji akustycznej"},
    {"status.summary", "V = %1 m³  ·  c = %2 m/s  ·  T30 (1 kHz) = %3 s  ·  computed in %4 ms",
     "V = %1 m³  ·  c = %2 m/s  ·  T30 (1 kHz) = %3 s  ·  obliczono w %4 ms"},
    {"status.warning", "Note: %1", "Uwaga: %1"},

    // ---- engine notes (exact English text from the engine)
    {"Vacuum: sound does not propagate as an acoustic wave. The simulated path is silent.",
     "Vacuum: sound does not propagate as an acoustic wave. The simulated path is silent.",
     "Próżnia: dźwięk nie rozchodzi się jako fala akustyczna. Symulowana ścieżka jest cicha."},
    {"Invalid medium state (non-positive temperature/pressure or humidity outside 0..100 %).",
     "Invalid medium state (non-positive temperature/pressure or humidity outside 0..100 %).",
     "Niepoprawny stan ośrodka (temperatura lub ciśnienie niedodatnie albo wilgotność poza 0..100 %)."},
    {"Temperature outside ISO 9613-1 range (-20..50 C): air absorption is extrapolated.",
     "Temperature outside ISO 9613-1 range (-20..50 C): air absorption is extrapolated.",
     "Temperatura poza zakresem ISO 9613-1 (-20..50 °C): pochłanianie w powietrzu jest ekstrapolowane."},
    {"Relative humidity outside ISO 9613-1 range (10..100 %): air absorption is extrapolated.",
     "Relative humidity outside ISO 9613-1 range (10..100 %): air absorption is extrapolated.",
     "Wilgotność poza zakresem ISO 9613-1 (10..100 %): pochłanianie w powietrzu jest ekstrapolowane."},
    {"Pressure outside 50..200 kPa: values are extrapolated.", "Pressure outside 50..200 kPa: values are extrapolated.",
     "Ciśnienie poza zakresem 50..200 kPa: wartości są ekstrapolowane."},
    {"16 kHz band is above the 10 kHz limit of ISO 9613-1: its air absorption is extrapolated.",
     "16 kHz band is above the 10 kHz limit of ISO 9613-1: its air absorption is extrapolated.",
     "Pasmo 16 kHz leży powyżej granicy 10 kHz normy ISO 9613-1: pochłanianie w nim jest ekstrapolowane."},
    {"Receiver 'L' is closer to a wall than the detector radius; late energy near it is less accurate.",
     "Receiver 'L' is closer to a wall than the detector radius; late energy near it is less accurate.",
     "Mikrofon L jest bliżej ściany niż promień detektora: późny pogłos w tym miejscu jest mniej dokładny."},
    {"Receiver 'R' is closer to a wall than the detector radius; late energy near it is less accurate.",
     "Receiver 'R' is closer to a wall than the detector radius; late energy near it is less accurate.",
     "Mikrofon P jest bliżej ściany niż promień detektora: późny pogłos w tym miejscu jest mniej dokładny."},
    {"status.notes", "%1 note(s), hover for details", "uwagi: %1 (najedź, aby zobaczyć)"},

    // ---- 3D view
    {"view.hint", "Drag source / mic: move  ·  Shift + drag: height  ·  drag background: rotate  ·  wheel: zoom  ·  double-click: reset view",
     "Przeciągnij źródło / mikrofon: przesuń  ·  Shift + przeciągnij: wysokość  ·  przeciągnij tło: obrót  ·  kółko: zoom  ·  dwuklik: reset widoku"},
    {"view.source", "Source", "Źródło"},
    {"view.listener", "Listener (L / R mic)", "Słuchacz (mikrofony L / P)"},
    {"view.paths", "Specular reflections (image sources), order:", "Odbicia lustrzane (źródła pozorne), rząd:"},
    {"view.order.tip", "Show specular reflections up to order %1 (colour = order).", "Pokaż odbicia lustrzane do %1. rzędu (kolor = rząd odbicia)."},
    {"view.updating", "Reflections are being recomputed...", "Odbicia są przeliczane..."},
    {"view.vacuum.title", "VACUUM", "PRÓŻNIA"},
    {"view.vacuum.text",
     "Sound does not propagate as an acoustic wave in vacuum. There are no reflections and no reverb, and none is faked. The Dry signal stays audible because it is outside the simulation.",
     "W próżni dźwięk nie rozchodzi się jako fala akustyczna. Nie ma odbić ani pogłosu i nic nie jest udawane. Sygnał Dry pozostaje słyszalny, bo jest poza symulacją."},
    {"view.dims", "%1 × %2 × %3 m  ·  V = %4 m³", "%1 × %2 × %3 m  ·  V = %4 m³"},

    // ---- PHYSICAL / CREATIVE mode (docs/adr/0007-creative-mode.md)
    {"tab.creative", "CREATIVE", "KREATYWNY"},
    {"on", "on", "włączone"},
    {"mode", "Mode", "Tryb"},
    {"mode.label", "MODE", "TRYB"},
    {"mode.physical", "PHYSICAL", "FIZYCZNY"},
    {"mode.creative", "CREATIVE", "KREATYWNY"},
    {"mode.physical.tip", "Everything follows from physics: geometry, materials, medium, positions. Creative controls are not used.",
     "Wszystko wynika z fizyki: geometria, materiały, ośrodek, położenia. Ustawienia kreatywne nie są używane."},
    {"mode.creative.tip", "Experimental mode: the controls of the CREATIVE tab deliberately break physics.",
     "Tryb eksperymentalny: ustawienia z zakładki KREATYWNY świadomie łamią fizykę."},
    {"legend.physical", "● PHYSICAL parameters: the sound follows from the physics of the space.",
     "● Parametry FIZYCZNE: dźwięk wynika z fizyki przestrzeni."},
    {"legend.creative", "◆ CREATIVE parameters: they deliberately break physics. The result is no longer a prediction of a real space.",
     "◆ Parametry KREATYWNE: świadomie łamią fizykę. Wynik nie jest już przewidywaniem prawdziwej przestrzeni."},
    {"creative.inactive", "The plugin is in PHYSICAL mode: these controls do not change the sound now. Switch the mode to CREATIVE (top right) to use them.",
     "Wtyczka jest w trybie FIZYCZNYM: te ustawienia teraz nie zmieniają dźwięku. Przełącz tryb na KREATYWNY (u góry po prawej), aby ich użyć."},
    {"creative.note", "Each creative control changes an input of the same physical engine (never an extra reverb effect), so reflections, ray tracing, the 3D view and the decay plot stay consistent. Geometry modulation in time is not available yet.",
     "Każde ustawienie kreatywne zmienia dane wejściowe tego samego silnika fizycznego (nigdy nie jest dodatkowym efektem pogłosu), więc odbicia, ray tracing, widok 3D i wykres zaniku pozostają spójne. Modulacja geometrii w czasie nie jest jeszcze dostępna."},
    {"Room modes are too dense for the wave model (very large room): the geometric model is used in all bands.",
     "Room modes are too dense for the wave model (very large room): the geometric model is used in all bands.",
     "Mody są zbyt gęste dla modelu falowego (bardzo duża sala): we wszystkich pasmach działa model geometryczny."},
    {"The decay is longer than the 15 s impulse-response limit; the tail is cut at 15 s.",
     "The decay is longer than the 15 s impulse-response limit; the tail is faded out at 15 s.",
     "Zanik jest dłuższy niż limit 15 s odpowiedzi impulsowej: ogon jest wyciszany w ostatniej sekundzie przed 15 s."},
    {"status.creative", "CREATIVE: not a physical result", "KREATYWNY: wynik niefizyczny"},
    {"view.scale", "creative scale ×%1: simulated %2 × %3 × %4 m", "skala kreatywna ×%1: symulowane %2 × %3 × %4 m"},
    {"creative_room_scale", "Space scale", "Skala przestrzeni"},
    {"creative_decay_stretch", "Decay stretch", "Wydłużenie pogłosu"},
    {"creative_wall_absorption", "Wall absorption", "Pochłanianie ścian"},
    {"creative_absorption_tilt", "Absorption colour", "Barwa pochłaniania"},
    {"creative_reflection_density", "Reflection density", "Gęstość odbić"},
    {"creative_speed_of_sound", "Speed of sound", "Prędkość dźwięku"},
    {"creative_medium_absorption", "Absorption in the medium", "Pochłanianie w ośrodku"},
    {"creative_ir_stretch", "Impulse response stretch", "Rozciągnięcie odpowiedzi impulsowej"},
    {"creative_freeze", "Freeze the tail", "Zamrożenie ogona"},
    {"creative_freeze_time", "Freeze moment", "Moment zamrożenia"},
    {"help.creative_room_scale",
     "Scales the whole room and the source and listener positions together, far beyond real buildings (0.1× to 10×: a 50 m hall becomes 500 m). Reflections arrive later, modes move down, the decay gets longer. The materials stay the same.",
     "Skaluje całą salę razem z położeniami źródła i słuchacza, daleko poza prawdziwe budynki (od 0,1× do 10×: sala 50 m staje się salą 500 m). Odbicia przychodzą później, mody schodzą w dół, zanik się wydłuża. Materiały pozostają te same."},
    {"help.creative_decay_stretch",
     "Multiplies the decay time while keeping its colour: every loss (walls and gas) acts k times more weakly, 1 − (1 − α)^(1/k). Reflection times and the room do not change.",
     "Mnoży czas zaniku, zachowując jego barwę: każda strata (ściany i gaz) działa k razy słabiej, 1 − (1 − α)^(1/k). Czasy odbić i sala się nie zmieniają."},
    {"help.creative_wall_absorption",
     "Multiplies the absorption coefficient of every wall material (the result is limited to 0..1). 0× = perfectly reflecting walls that no real material has; the tail is then limited by the gas and by the 15 s limit.",
     "Mnoży współczynnik pochłaniania każdego materiału ścian (wynik ograniczony do 0..1). 0× = ściany idealnie odbijające, jakich nie ma żaden prawdziwy materiał; ogon ogranicza wtedy tylko gaz i limit 15 s."},
    {"help.creative_absorption_tilt",
     "Unreal materials: changes the absorption of all walls with frequency, up to 4× more at 16 kHz and 4× less at 63 Hz (+1), or the reverse (−1). 0 = real materials.",
     "Nierealne materiały: zmienia pochłanianie wszystkich ścian zależnie od częstotliwości, do 4× więcej przy 16 kHz i 4× mniej przy 63 Hz (+1) albo odwrotnie (−1). 0 = prawdziwe materiały."},
    {"help.creative_reflection_density",
     "Multiplies the number of reflections per second in the diffuse tail. Below 1× the tail becomes sparse and grainy (single echoes audible), above 1× it becomes dense sooner. The early reflections and the decay stay as simulated.",
     "Mnoży liczbę odbić na sekundę w rozproszonym ogonie. Poniżej 1× ogon staje się rzadki i ziarnisty (słychać pojedyncze echa), powyżej 1× szybciej gęstnieje. Wczesne odbicia i zanik pozostają takie, jak w symulacji."},
    {"help.creative_speed_of_sound",
     "Changes only the speed of sound, without changing the gas (impossible in reality, where speed follows from the gas). Slower sound = later reflections, lower modes, more space between echoes.",
     "Zmienia tylko prędkość dźwięku, bez zmiany gazu (w rzeczywistości niemożliwe, bo prędkość wynika z gazu). Wolniejszy dźwięk = późniejsze odbicia, niższe mody, więcej miejsca między echami."},
    {"help.creative_medium_absorption",
     "Multiplies the sound absorption in the gas (mostly high frequencies over long distances). 0× = a lossless gas, 50× = a gas that quickly swallows the highs.",
     "Mnoży pochłanianie dźwięku w gazie (głównie wysokie tony na długich drogach). 0× = gaz bez strat, 50× = gaz, który szybko pochłania wysokie tony."},
    {"help.creative_ir_stretch",
     "Stretches the finished impulse response in time (like slowing down a recording): 2× = twice as long and one octave lower. Anti-aliased, energy preserved. Limited to 15 s.",
     "Rozciąga gotową odpowiedź impulsową w czasie (jak spowolnienie nagrania): 2× = dwa razy dłużej i oktawę niżej. Bez aliasingu, z zachowaniem energii. Limit 15 s."},
    {"help.creative_freeze",
     "From the freeze moment on, the diffuse tail stops decaying: its level and colour stay as at that moment for up to 12 s, then fade out over 2 s.",
     "Od momentu zamrożenia rozproszony ogon przestaje zanikać: jego poziom i barwa pozostają takie jak w tej chwili przez 12 s, potem wygasają przez 2 s."},
    {"help.creative_freeze_time",
     "The moment of the simulated response whose sound is frozen. Early = brighter and denser with the first reflections' colour, late = darker.",
     "Chwila symulowanej odpowiedzi, której brzmienie zostaje zamrożone. Wcześnie = jaśniej i z barwą pierwszych odbić, później = ciemniej."},

    // ---- presets
    {"preset.label", "PRESET", "PRESET"},
    {"preset.none", "(no preset)", "(bez presetu)"},
    {"preset.modified", "%1 (modified)", "%1 (zmieniony)"},
    {"preset.save", "Save...", "Zapisz..."},
    {"preset.delete", "Delete", "Usuń"},
    {"preset.folder", "Folder", "Folder"},
    {"preset.save.tip", "Save the current space (geometry, materials, medium, positions, mode) as your own preset.",
     "Zapisz bieżącą przestrzeń (geometria, materiały, ośrodek, położenia, tryb) jako własny preset."},
    {"preset.delete.tip", "Delete the selected preset of your own (built-in presets cannot be deleted).",
     "Usuń wybrany własny preset (wbudowanych nie można usunąć)."},
    {"preset.folder.tip", "Open the folder with your presets (.spacepreset files can be copied between computers).",
     "Otwórz folder z własnymi presetami (pliki .spacepreset można kopiować między komputerami)."},
    {"preset.combo.tip", "Presets set the space only: Dry, Wet and simulation quality stay as they are.",
     "Presety ustawiają tylko przestrzeń: Dry, Wet i jakość symulacji pozostają bez zmian."},
    {"preset.mine", "My presets", "Moje presety"},
    {"preset.save.title", "Save preset", "Zapisz preset"},
    {"preset.save.prompt", "Name of the preset:", "Nazwa presetu:"},
    {"preset.save.name", "Name", "Nazwa"},
    {"preset.overwrite", "A preset named \"%1\" already exists. Overwrite it?", "Preset o nazwie „%1” już istnieje. Nadpisać go?"},
    {"preset.delete.confirm", "Delete the preset \"%1\"?", "Usunąć preset „%1”?"},
    {"preset.error", "Preset", "Preset"},
    {"ok", "OK", "OK"},
    {"cancel", "Cancel", "Anuluj"},
    {"yes", "Yes", "Tak"},
    {"no", "No", "Nie"},
    {"Pomieszczenia", "Rooms", "Pomieszczenia"},
    {"Eksperymentalne gazy", "Experimental gases", "Eksperymentalne gazy"},
    {"Kreatywne", "Creative", "Kreatywne"},
    {"Fizyczny", "Physical", "Fizyczny"},
    {"Kreatywny", "Creative", "Kreatywny"},

    // ---- response panel
    {"resp.title", "Impulse response (left mic) and energy decay", "Odpowiedź impulsowa (lewy mikrofon) i zanik energii"},
    {"resp.ir", "impulse response envelope", "obwiednia odpowiedzi impulsowej"},
    {"resp.edc", "energy decay curve (Schroeder)", "krzywa zaniku energii (Schroedera)"},
    {"resp.time", "time [s]", "czas [s]"},
    {"resp.empty", "No impulse response yet.", "Brak odpowiedzi impulsowej."},
    {"resp.vacuum", "Vacuum: the simulated path is silent (no impulse response).", "Próżnia: symulowana ścieżka jest cicha (brak odpowiedzi impulsowej)."},
    {"resp.bands", "Decay times per band, computed from the model", "Czasy zaniku w pasmach, obliczone z modelu"},
    {"resp.band", "Band [Hz]", "Pasmo [Hz]"},
    {"resp.modes", "Room modes in the sound (wave model below %1 Hz):", "Mody sali w dźwięku (model falowy poniżej %1 Hz):"},
    {"resp.schroeder", "Schroeder frequency ≈ %1 Hz", "Częstotliwość Schroedera ≈ %1 Hz"},
};

std::atomic<Language> gLanguage{Language::Polish};

const Entry* find(const char* key) {
    for (const auto& e : kTable)
        if (std::strcmp(e.key, key) == 0) return &e;
    return nullptr;
}
} // namespace

void setLanguage(Language l) { gLanguage = l; }
Language language() { return gLanguage.load(); }

juce::String tr(const char* key) {
    if (const auto* e = find(key)) return juce::String::fromUTF8(gLanguage.load() == Language::Polish ? e->pl : e->en);
    return juce::String::fromUTF8(key);
}

juce::String trf(const char* key, std::initializer_list<juce::String> args) {
    auto s = tr(key);
    int i = 1;
    for (const auto& a : args) s = s.replace("%" + juce::String(i++), a);
    return s;
}

juce::String number(double v, int decimals) {
    if (!std::isfinite(v)) return juce::String::fromUTF8("–");
    // juce::String(v, 0) would mean "all digits", so round explicitly.
    auto s = decimals > 0 ? juce::String(v, decimals) : juce::String(juce::roundToInt(v));
    return gLanguage.load() == Language::Polish ? s.replaceCharacter('.', ',') : s;
}

juce::String trName(const juce::String& englishName) {
    return tr(englishName.toRawUTF8());
}

} // namespace spacereverb::i18n
