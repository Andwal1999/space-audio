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
    {"room_shape", "Room shape", "Kształt sali"},
    {"corner_radius", "Corner radius", "Promień zaokrąglenia narożników"},
    {"wall_splay", "Wall splay", "Odchylenie ścian bocznych"},
    {"ceiling_tilt", "Ceiling slope", "Pochylenie sufitu"},
    {"vault_height", "Vault / roof height", "Wysokość sklepienia / dachu"},
    {"vault_curvature", "Vault curvature", "Krzywizna sklepienia"},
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
    {"help.room_shape",
     "Geometry of the room. Every shape is simulated on its own 3D mesh: reflections, volume and surfaces change with it. Shapes in one family (box-like, vaulted, round) change smoothly with their sliders; a change of family is a jump.",
     "Geometria sali. Każdy kształt jest symulowany na własnej siatce 3D: zmieniają się odbicia, kubatura i powierzchnie. Kształty z jednej rodziny (prostopadłościenne, sklepione, okrągłe) zmieniają się płynnie suwakami; zmiana rodziny to skok."},
    {"help.corner_radius",
     "Radius of the rounded vertical corners. Round corners scatter the corner reflections and soften flutter between walls.",
     "Promień zaokrąglenia pionowych narożników. Zaokrąglone narożniki rozpraszają odbicia narożne i łagodzą echo trzepoczące między ścianami."},
    {"help.wall_splay",
     "Each side wall turns inwards by this angle, so no two side walls are parallel: flutter echo and strong axial modes are reduced.",
     "Każda ściana boczna jest odchylona do środka o ten kąt, więc ściany nie są równoległe: słabnie echo trzepoczące i silne mody osiowe."},
    {"help.ceiling_tilt",
     "Slope of the ceiling along the length (positive: lower towards the back). Removes the parallel floor-ceiling pair.",
     "Nachylenie sufitu wzdłuż długości (dodatnie: niżej z tyłu). Usuwa równoległą parę podłoga–sufit."},
    {"help.vault_height",
     "Share of the total height taken by the vault, roof or dome. The walls are lower by this amount.",
     "Część całkowitej wysokości zajęta przez sklepienie, dach lub kopułę. O tyle niższe są ściany."},
    {"help.vault_curvature",
     "0 % = straight (gable roof, pointed arch, cone), 100 % = round (half circle or ellipse). Round vaults and domes focus reflections.",
     "0 % = proste (dach dwuspadowy, łuk ostry, stożek), 100 % = okrągłe (półkole lub elipsa). Okrągłe sklepienia i kopuły skupiają odbicia."},
    {"help.shape.note",
     "Flat surfaces reflect as mirrors (image sources); curved surfaces are traced with smooth normals, so focusing by vaults and domes is heard. Room modes are exact only for the box; for other shapes they are an approximation (equivalent box of the same volume). Surfaces get the wall, floor or ceiling material by the direction they face (vaults and domes: ceiling).",
     "Płaskie powierzchnie odbijają jak lustra (źródła pozorne); zakrzywione są śledzone promieniami z gładkimi normalnymi, więc słychać skupianie przez sklepienia i kopuły. Mody sali są dokładne tylko dla prostopadłościanu; dla innych kształtów to przybliżenie (równoważny prostopadłościan o tej samej kubaturze). Powierzchnie dostają materiał ścian, podłogi lub sufitu według kierunku, w którym są zwrócone (sklepienia i kopuły: sufit)."},
    {"room.computed", "Volume: %1 m³  ·  surface area: %2 m²", "Kubatura: %1 m³  ·  powierzchnia: %2 m²"},
    {"room.modesApprox", "Room modes: approximation (equivalent box)", "Mody sali: przybliżenie (równoważny prostopadłościan)"},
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
    {"Room modes of this shape are approximated by an equivalent box of the same volume and proportions.",
     "Room modes of this shape are approximated by an equivalent box of the same volume and proportions.",
     "Mody sali tego kształtu są przybliżone równoważnym prostopadłościanem o tej samej kubaturze i proporcjach."},
    {"Some rays left the room mesh through numerical gaps; the late energy may be slightly low.",
     "Some rays left the room mesh through numerical gaps; the late energy may be slightly low.",
     "Część promieni wydostała się przez numeryczne szczeliny siatki: energia pogłosu może być nieco zaniżona."},
    {"The decay is longer than the 15 s impulse-response limit; the tail is cut at 15 s.",
     "The decay is longer than the 15 s impulse-response limit; the tail is cut at 15 s.",
     "Pogłos trwa dłużej niż limit odpowiedzi impulsowej 15 s: ogon jest obcięty na 15 s (nie wybrzmiewa do -60 dB)."},
    {"status.truncated", "REVERB LONGER THAN 15 s: tail cut at 15 s", "POGŁOS DŁUŻSZY NIŻ 15 s: ogon obcięty na 15 s"},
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
    {"resp.modes.approx", "Room modes, APPROXIMATE (equivalent box), below %1 Hz:", "Mody sali, PRZYBLIŻONE (równoważny prostopadłościan), poniżej %1 Hz:"},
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
