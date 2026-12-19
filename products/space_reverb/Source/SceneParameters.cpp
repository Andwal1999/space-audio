#include "SceneParameters.h"
#include "ui/Strings.h"
#include "wave/WaveParameters.h"
#include "eq/EqParameters.h"
#include "space/materials/MaterialLibrary.h"
#include <mutex>

namespace spacereverb {

namespace {

using space::materials::MaterialDefinition;
using space::materials::MaterialLibrary;

juce::String pl(const char* utf8) { return juce::String::fromUTF8(utf8); }

const std::vector<MaterialDefinition>& library() { return MaterialLibrary::builtin().all(); }

int defaultMaterial(const char* id) { return juce::jmax(0, MaterialLibrary::builtin().indexOf(id)); }

// Order of the "Medium" choice. Indices 0 and 1 keep the stage-2 meaning (air, vacuum).
struct MediumChoice { const char* namePl; space::Gas gas; bool vacuum; const char* key; };
const MediumChoice kMediumChoices[] = {
    {"Powietrze", space::Gas::Air, false, "air"},
    {"Próżnia", space::Gas::Air, true, "vacuum"},
    {"Hel", space::Gas::Helium, false, "helium"},
    {"Wodór", space::Gas::Hydrogen, false, "hydrogen"},
    {"Azot", space::Gas::Nitrogen, false, "nitrogen"},
    {"Tlen", space::Gas::Oxygen, false, "oxygen"},
    {"Dwutlenek węgla (CO₂)", space::Gas::CarbonDioxide, false, "carbon_dioxide"},
    {"Argon", space::Gas::Argon, false, "argon"},
    {"Neon", space::Gas::Neon, false, "neon"},
    {"Krypton", space::Gas::Krypton, false, "krypton"},
    {"Ksenon", space::Gas::Xenon, false, "xenon"},
};
constexpr int kNumMediumChoices = static_cast<int>(sizeof(kMediumChoices) / sizeof(kMediumChoices[0]));

float rawValue(const juce::AudioProcessorValueTreeState& s, const char* id) {
    return s.getRawParameterValue(id)->load();
}
} // namespace

const juce::StringArray& materialNames() {
    static const juce::StringArray names = [] {
        juce::StringArray a;
        for (const auto& m : library()) a.add(juce::String::fromUTF8(m.namePl.c_str()));
        a.add(pl("Własny absorber porowaty (ustawiany suwakami)"));
        return a;
    }();
    return names;
}

const juce::StringArray& materialKeys() {
    static const juce::StringArray keys = [] {
        juce::StringArray a;
        for (const auto& m : library()) a.add(juce::String(m.id));
        a.add("custom_porous_absorber");
        return a;
    }();
    return keys;
}

const juce::StringArray& mediumKeys() {
    static const juce::StringArray keys = [] {
        juce::StringArray a;
        for (const auto& m : kMediumChoices) a.add(m.key);
        return a;
    }();
    return keys;
}

const juce::StringArray& admixtureKeys() {
    static const juce::StringArray keys = [] {
        juce::StringArray a;
        a.add("none");
        for (const auto& m : kMediumChoices) if (!m.vacuum) a.add(m.key);
        return a;
    }();
    return keys;
}

const juce::StringArray& mediumNames() {
    static const juce::StringArray names = [] {
        juce::StringArray a;
        for (const auto& m : kMediumChoices) a.add(juce::String::fromUTF8(m.namePl));
        return a;
    }();
    return names;
}

const juce::StringArray& admixtureNames() {
    static const juce::StringArray names = [] {
        juce::StringArray a;
        a.add("Brak");
        for (const auto& m : kMediumChoices) if (!m.vacuum) a.add(juce::String::fromUTF8(m.namePl));
        return a;
    }();
    return names;
}

namespace {
// Same order as space::Liquid (after index 0 = none). Polish names with their group.
const char* const kLiquidNamesPl[] = {
    "Woda: słodka", "Woda: morska", "Woda: ciężka (D₂O)",
    "Gaz skroplony: azot", "Gaz skroplony: tlen", "Gaz skroplony: argon", "Gaz skroplony: hel",
    "Gaz skroplony: wodór", "Gaz skroplony: LNG (metan)", "Gaz skroplony: LPG (propan)",
    "Gaz skroplony: dwutlenek węgla (CO₂)", "Gaz skroplony: amoniak",
    "Kwas: siarkowy 85 %", "Kwas: octowy lodowaty",
};
static_assert(sizeof(kLiquidNamesPl) / sizeof(kLiquidNamesPl[0]) == space::kNumLiquids);
} // namespace

const juce::StringArray& liquidKeys() {
    static const juce::StringArray keys = [] {
        juce::StringArray a;
        a.add("none");
        for (int i = 0; i < space::kNumLiquids; ++i) a.add(juce::String(space::liquid::id(static_cast<space::Liquid>(i))));
        return a;
    }();
    return keys;
}

const juce::StringArray& liquidNames() {
    static const juce::StringArray names = [] {
        juce::StringArray a;
        a.add(pl("Brak (gaz wybrany wyżej)"));
        for (const char* n : kLiquidNamesPl) a.add(pl(n));
        return a;
    }();
    return names;
}

std::optional<space::Liquid> selectedLiquid(const juce::AudioProcessorValueTreeState& s) {
    const int i = juce::jlimit(0, space::kNumLiquids, juce::roundToInt(rawValue(s, pid::liquid)));
    if (i == 0) return std::nullopt;
    return static_cast<space::Liquid>(i - 1);
}

double liquidTemperatureC(space::Liquid l, double percent) {
    const auto& inf = space::liquid::info(l);
    const double x = juce::jlimit(0.0, 100.0, percent) / 100.0;
    if (x <= 0.5) return inf.minTemperatureC + (inf.typicalTemperatureC - inf.minTemperatureC) * (x / 0.5);
    return inf.typicalTemperatureC + (inf.maxTemperatureC - inf.typicalTemperatureC) * ((x - 0.5) / 0.5);
}

bool liquidFillsRoom(const juce::AudioProcessorValueTreeState& s) {
    return selectedLiquid(s).has_value() && rawValue(s, pid::liquidDepth) >= 99.95f;
}

bool mediumUsesParameter(const juce::AudioProcessorValueTreeState& s, const juce::String& id) {
    const auto lq = selectedLiquid(s);
    // With a partly filled room the gas above the liquid is a real medium again.
    if (id == pid::admixture || id == pid::admixtureFraction || id == pid::temperature || id == pid::humidity) return !liquidFillsRoom(s);
    if (id == pid::liquidTemperature || id == pid::liquidDepth) return lq.has_value();
    if (id == pid::freeSurface) return liquidFillsRoom(s);
    if (id == pid::salinity) return lq == space::Liquid::SeaWater;
    return true;
}

space::MediumState buildLiquidMedium(const juce::AudioProcessorValueTreeState& s, space::Liquid lq) {
    space::MediumState st = space::MediumState::ofLiquid(lq);
    st.temperatureC = liquidTemperatureC(lq, rawValue(s, pid::liquidTemperature));
    st.pressurePa = rawValue(s, pid::pressure) * 1000.0;
    st.salinityPsu = rawValue(s, pid::salinity);
    st.freeSurface = rawValue(s, pid::freeSurface) > 0.5f;
    return st;
}

space::MediumState buildMedium(const juce::AudioProcessorValueTreeState& s) {
    if (const auto lq = selectedLiquid(s); lq && liquidFillsRoom(s)) return buildLiquidMedium(s, *lq);
    space::MediumState st;
    const auto& main = kMediumChoices[juce::jlimit(0, kNumMediumChoices - 1, juce::roundToInt(rawValue(s, pid::medium)))];
    const int adm = juce::roundToInt(rawValue(s, pid::admixture)); // 0 = none, k = k-th non-vacuum choice
    const double frac = juce::jlimit(0.0, 1.0, static_cast<double>(rawValue(s, pid::admixtureFraction)) / 100.0);
    st.temperatureC = rawValue(s, pid::temperature);
    st.relativeHumidityPercent = rawValue(s, pid::humidity);
    st.pressurePa = rawValue(s, pid::pressure) * 1000.0;
    if (main.vacuum) { st.type = space::MediumType::Vacuum; return st; }

    space::Gas second = space::Gas::Air;
    bool hasSecond = false;
    for (int i = 0, k = 0; i < kNumMediumChoices; ++i) {
        if (kMediumChoices[i].vacuum) continue;
        if (++k == adm) { second = kMediumChoices[i].gas; hasSecond = true; }
    }
    if (!hasSecond || frac <= 0.0 || second == main.gas) {
        if (main.gas == space::Gas::Air) { st.type = space::MediumType::Air; return st; }
        st.type = space::MediumType::Mixture;
        st.composition = {{main.gas, 1.0}};
        return st;
    }
    st.type = space::MediumType::Mixture;
    st.composition = {{main.gas, 1.0 - frac}, {second, frac}};
    return st;
}

juce::String mediumNotePl(const std::string& key) {
    static const std::pair<const char*, const char*> kNotes[] = {
        {"medium.vacuum", "Próżnia: dźwięk nie rozchodzi się jako fala akustyczna. Tor symulacji jest cichy (sygnał Dry jest poza symulacją)."},
        {"medium.invalid_state", "Niepoprawny stan ośrodka (temperatura lub ciśnienie nie są dodatnie albo wilgotność poza 0..100 %)."},
        {"medium.invalid_composition", "Niepoprawny skład mieszaniny gazów."},
        {"medium.boiling", "Ciśnienie pary wodnej przekracza ciśnienie gazu (woda by wrzała): wilgotność została ograniczona."},
        {"medium.condensed", "Przy tej temperaturze i ciśnieniu substancja nie jest gazem."},
        {"medium.condensation", "Przy tej temperaturze i ciśnieniu składnik gazu by się skroplił. Wartości nie są fizyczne."},
        {"medium.near_condensation", "Blisko skraplania: efekty gazu rzeczywistego są większe, niż zakłada model."},
        {"medium.temperature_range", "Temperatura poza zakresem 200..450 K: właściwości gazu są ekstrapolowane."},
        {"medium.pressure_range", "Wysokie ciśnienie, silne efekty gazu rzeczywistego: wartości przybliżone."},
        {"medium.low_pressure", "Bardzo niskie ciśnienie (< 1 kPa): bardzo silne pochłanianie; straty w warstwie przyściennej nie są modelowane."},
        {"medium.co2_partner", "Relaksacja CO₂ z tym gazem domieszki jest oszacowana (Millikan-White), nie zmierzona."},
        {"medium.estimated_absorption", "Pochłanianie w gazie z modelu fizycznego (klasyczne + relaksacja molekularna), nie z normy: wartość szacowana, zwykle w granicach 20-30 %."},
        {"air.temperature_range", "Temperatura poza zakresem normy ISO 9613-1 (-20..50 °C): pochłanianie powietrza ekstrapolowane."},
        {"air.humidity_range", "Wilgotność poza zakresem normy ISO 9613-1 (10..100 %): pochłanianie powietrza ekstrapolowane."},
        {"air.pressure_range", "Ciśnienie poza zakresem 50..200 kPa: pochłanianie powietrza ekstrapolowane."},
        {"air.band_16k", "Pasmo 16 kHz leży powyżej granicy 10 kHz normy ISO 9613-1: tłumienie ekstrapolowane."},
        {"liquid.temperature_clamped", "Temperatura poza zakresem, w którym ta ciecz jest modelowana: użyto najbliższej granicy zakresu."},
        {"liquid.pressure_raised", "Ciśnienie niższe od ciśnienia wrzenia (ciecz by wrzała): obliczenia dla zamkniętego zbiornika pod ciśnieniem pary nasyconej."},
        {"liquid.helium", "Ciekły hel I (powyżej 2,17 K). Nadciekły hel II i jego „drugi dźwięk” nie są modelowane."},
        {"liquid.fixed_data", "Kwas: jeden opublikowany pomiar w temperaturze pokojowej; zależność od temperatury i ciśnienia nie jest modelowana (szacunek)."},
        {"liquid.seawater", "Woda morska: prędkość dźwięku i gęstość wg UNESCO 1983, pochłanianie wg Francois-Garrison (zasolenie, pH 8)."},
        {"liquid.walls", "Ciecz: ściany odbijają zgodnie z impedancją materiału ściany (gęstość, prędkości fal) względem cieczy; tabele pochłaniania zmierzone w powietrzu nie są używane."},
        {"liquid.free_surface", "Sufit jest lustrem cieczy (powierzchnią swobodną): odbicie prawie całkowite, z odwróconą fazą."},
    };
    for (const auto& [k, t] : kNotes)
        if (key == k) return juce::String::fromUTF8(t);
    return {};
}

juce::String mediumSummaryPl(const space::MediumProperties& m) {
    if (!m.propagates) return juce::String::fromUTF8("Brak propagacji dźwięku");
    juce::String s;
    if (m.liquid) {
        s << "c = " << juce::String(m.speedOfSound.value, 1) << " m/s"
          << juce::String::fromUTF8(", ρ = ") << juce::String(m.density.value, 1) << juce::String::fromUTF8(" kg/m³")
          << juce::String::fromUTF8(", T = ") << juce::String(m.temperatureC, 1) << juce::String::fromUTF8(" °C")
          << ", p = " << juce::String(m.pressurePa / 1000.0, 1) << " kPa";
        return s;
    }
    s << "c = " << juce::String(m.speedOfSound.value, 1) << " m/s"
      << juce::String::fromUTF8(", ρ = ") << juce::String(m.density.value, 3) << juce::String::fromUTF8(" kg/m³")
      << juce::String::fromUTF8(", tłumienie 1 kHz: ") << juce::String(m.attenuationDbPerMAt(1000.0) * 1000.0, 1)
      << " dB/km, 8 kHz: " << juce::String(m.attenuationDbPerMAt(8000.0) * 1000.0, 0) << " dB/km";
    return s;
}

int customMaterialIndex() { return static_cast<int>(library().size()); }

const juce::StringArray& shapeNames() {
    static const juce::StringArray names = [] {
        // Same order as space::geometry::ShapeKind.
        const char* n[] = {"Prostopadłościan", "Sześcian", "Nieregularny (ściany nierównoległe)", "Zaokrąglone narożniki",
                           "Sala ze sklepieniem", "Tunel", "Katedra (bazylika z nawami bocznymi)", "Sala koncertowa (z balkonami)",
                           "Hala przemysłowa (dach szedowy)", "Walec", "Kopuła", "Elipsoida", "Kula"};
        juce::StringArray a;
        for (const char* x : n) a.add(juce::String::fromUTF8(x));
        jassert(a.size() == space::geometry::kNumShapeKinds);
        return a;
    }();
    return names;
}

space::geometry::RoomShape buildShape(const juce::AudioProcessorValueTreeState& s) {
    space::geometry::RoomShape sh;
    sh.kind = static_cast<space::geometry::ShapeKind>(juce::jlimit(0, space::geometry::kNumShapeKinds - 1, juce::roundToInt(rawValue(s, pid::shape))));
    sh.cornerRadiusM = rawValue(s, pid::cornerRadius);
    sh.splayDeg = rawValue(s, pid::splay);
    sh.ceilingTiltDeg = rawValue(s, pid::tilt);
    sh.vaultFraction = rawValue(s, pid::vault) / 100.0;
    sh.curvature = rawValue(s, pid::curvature) / 100.0;
    return sh;
}

space::Vec3 roomSize(const juce::AudioProcessorValueTreeState& s) {
    const space::Vec3 L{rawValue(s, pid::length), rawValue(s, pid::width), rawValue(s, pid::height)};
    return space::geometry::effectiveSize(buildShape(s).kind, L);
}

bool shapeUsesParameter(space::geometry::ShapeKind k, const juce::String& id) {
    using K = space::geometry::ShapeKind;
    if (id == pid::width || id == pid::height) return k != K::Cube && k != K::Sphere;
    if (id == pid::cornerRadius) return k == K::RoundedBox;
    if (id == pid::splay || id == pid::tilt) return k == K::Irregular;
    if (id == pid::vault) return k == K::VaultedHall || k == K::Cathedral || k == K::ConcertHall || k == K::IndustrialHall || k == K::Dome;
    if (id == pid::curvature) return k == K::VaultedHall || k == K::Tunnel || k == K::Cathedral || k == K::ConcertHall || k == K::Dome;
    return true;
}

std::shared_ptr<const space::geometry::RoomMesh> roomMesh(const space::geometry::RoomShape& sh, const space::Vec3& size) {
    if (space::geometry::isRectangular(sh)) return nullptr;
    // Building a mesh takes a few milliseconds: keep the last few (editor and worker ask for the same one).
    struct Item { space::geometry::RoomShape shape; space::Vec3 size; std::shared_ptr<const space::geometry::RoomMesh> mesh; };
    static std::mutex m;
    static std::vector<Item> cache;
    auto same = [&](const Item& it) {
        return it.shape.kind == sh.kind && it.shape.cornerRadiusM == sh.cornerRadiusM && it.shape.splayDeg == sh.splayDeg &&
               it.shape.ceilingTiltDeg == sh.ceilingTiltDeg && it.shape.vaultFraction == sh.vaultFraction &&
               it.shape.curvature == sh.curvature && it.size.x == size.x && it.size.y == size.y && it.size.z == size.z;
    };
    {
        const std::lock_guard<std::mutex> lock(m);
        for (const auto& it : cache) if (same(it)) return it.mesh;
    }
    auto mesh = space::geometry::buildRoomMesh(sh, size);
    const std::lock_guard<std::mutex> lock(m);
    cache.push_back({sh, size, mesh});
    if (cache.size() > 4) cache.erase(cache.begin());
    return mesh;
}

Positions computePositions(const juce::AudioProcessorValueTreeState& s) {
    const auto L = roomSize(s);
    const auto mesh = roomMesh(buildShape(s), L);
    Positions p;
    p.source = {rawValue(s, pid::srcX) * L.x, rawValue(s, pid::srcY) * L.y, rawValue(s, pid::srcZ) * L.z};
    p.listener = {rawValue(s, pid::lisX) * L.x, rawValue(s, pid::lisY) * L.y, rawValue(s, pid::lisZ) * L.z};
    const double half = 0.5 * rawValue(s, pid::spacing);
    if (!mesh) {
        // AB pair along the width, kept inside the room.
        auto clampY = [&](double y) { return juce::jlimit(0.05 * L.y, 0.95 * L.y, y); };
        p.micL = {p.listener.x, clampY(p.listener.y + half), p.listener.z};
        p.micR = {p.listener.x, clampY(p.listener.y - half), p.listener.z};
        return p;
    }
    const double margin = juce::jlimit(0.1, 0.5, 0.1 * std::min({L.x, L.y, L.z}));
    p.source = mesh->placeInside(p.source, margin);
    p.listener = mesh->placeInside(p.listener, margin);
    p.micL = mesh->placeInside(p.listener + space::Vec3{0, half, 0}, 0.5 * margin);
    p.micR = mesh->placeInside(p.listener - space::Vec3{0, half, 0}, 0.5 * margin);
    return p;
}

const juce::StringArray& sceneParameterIds() {
    static const juce::StringArray ids{pid::length, pid::width, pid::height, pid::shape, pid::cornerRadius, pid::splay, pid::tilt,
                                       pid::vault, pid::curvature, pid::walls, pid::wallFront, pid::wallBack,
                                       pid::wallLeft, pid::wallRight, pid::floorMat, pid::ceiling,
                                       pid::customThickness, pid::customFlow, pid::customGap,
                                       pid::medium, pid::admixture, pid::admixtureFraction, pid::temperature, pid::humidity, pid::pressure,
                                       pid::liquid, pid::liquidTemperature, pid::salinity, pid::freeSurface, pid::liquidDepth,
                                       pid::srcX, pid::srcY, pid::srcZ, pid::lisX, pid::lisY, pid::lisZ,
                                       pid::spacing, pid::quality, pid::mode,
                                       pid::crRoomScale, pid::crDecay, pid::crAbsorption, pid::crTilt, pid::crDensity,
                                       pid::crSpeed, pid::crMediumAbs, pid::crStretch, pid::crFreeze, pid::crFreezeTime};
    return ids;
}

const juce::StringArray& creativeParameterIds() {
    static const juce::StringArray ids{pid::crRoomScale, pid::crDecay, pid::crAbsorption, pid::crTilt, pid::crDensity,
                                       pid::crSpeed, pid::crMediumAbs, pid::crStretch, pid::crFreeze, pid::crFreezeTime};
    return ids;
}

bool isCreativeMode(const juce::AudioProcessorValueTreeState& s) { return juce::roundToInt(rawValue(s, pid::mode)) == 1; }

space::CreativeSettings buildCreative(const juce::AudioProcessorValueTreeState& s) {
    space::CreativeSettings c;
    c.enabled = isCreativeMode(s);
    if (!c.enabled) return c;
    c.roomScale = rawValue(s, pid::crRoomScale);
    c.decayStretch = rawValue(s, pid::crDecay);
    c.absorptionScale = rawValue(s, pid::crAbsorption);
    c.absorptionTilt = rawValue(s, pid::crTilt);
    c.reflectionDensity = rawValue(s, pid::crDensity);
    c.speedOfSoundScale = rawValue(s, pid::crSpeed);
    c.mediumAbsorptionScale = rawValue(s, pid::crMediumAbs);
    c.irStretch = rawValue(s, pid::crStretch);
    c.freeze = rawValue(s, pid::crFreeze) > 0.5f;
    c.freezeTimeS = rawValue(s, pid::crFreezeTime) / 1000.0;
    return c;
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto metres = AudioParameterFloatAttributes().withLabel("m");
    auto frac = AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(
        [](float v, int) { return String(juce::roundToInt(v * 100.0f)); });

    auto room = std::make_unique<AudioProcessorParameterGroup>("room", i18n::tr("tab.room"), "|");
    room->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::length, 1}, i18n::tr(pid::length), NormalisableRange<float>(2.0f, 50.0f, 0.01f, 0.5f), 8.0f, metres));
    room->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::width, 1}, i18n::tr(pid::width), NormalisableRange<float>(2.0f, 40.0f, 0.01f, 0.5f), 6.0f, metres));
    room->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::height, 1}, i18n::tr(pid::height), NormalisableRange<float>(2.0f, 25.0f, 0.01f, 0.5f), 3.5f, metres));
    // Stage 6: room shape. Every value changes the mesh the simulation runs on.
    auto deg = AudioParameterFloatAttributes().withLabel(String::fromUTF8("°"));
    auto pct = AudioParameterFloatAttributes().withLabel("%");
    room->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::shape, 1}, i18n::tr(pid::shape), shapeNames(), 0));
    room->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::cornerRadius, 1}, i18n::tr(pid::cornerRadius), NormalisableRange<float>(0.0f, 10.0f, 0.01f, 0.5f), 1.5f, metres));
    room->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::splay, 1}, i18n::tr(pid::splay), NormalisableRange<float>(0.0f, 15.0f, 0.1f), 5.0f, deg));
    room->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::tilt, 1}, i18n::tr(pid::tilt), NormalisableRange<float>(-15.0f, 15.0f, 0.1f), 4.0f, deg));
    room->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::vault, 1}, i18n::tr(pid::vault), NormalisableRange<float>(0.0f, 90.0f, 0.1f), 35.0f, pct));
    room->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::curvature, 1}, i18n::tr(pid::curvature), NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f, pct));

    // Materials: one choice for all walls, optional override per wall, floor, ceiling, and the
    // layer of the custom porous absorber. Display names are Polish (UTF-8).
    auto mats = std::make_unique<AudioProcessorParameterGroup>("materials", pl("MATERIAŁY"), "|");
    StringArray wallChoices{pl("Jak „Ściany”")};
    wallChoices.addArray(materialNames());
    mats->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::walls, 2}, pl("Ściany (wszystkie)"), materialNames(), defaultMaterial("gypsum_board")));
    mats->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::wallFront, 2}, pl("Ściana przednia (za źródłem)"), wallChoices, 0));
    mats->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::wallBack, 2}, pl("Ściana tylna (za słuchaczem)"), wallChoices, 0));
    mats->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::wallLeft, 2}, pl("Ściana lewa"), wallChoices, 0));
    mats->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::wallRight, 2}, pl("Ściana prawa"), wallChoices, 0));
    mats->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::floorMat, 2}, pl("Podłoga"), materialNames(), defaultMaterial("wood_stage_floor")));
    mats->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::ceiling, 2}, pl("Sufit"), materialNames(), defaultMaterial("acoustic_ceiling_tile")));
    mats->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::customThickness, 1}, pl("Własny absorber: grubość"),
        NormalisableRange<float>(5.0f, 300.0f, 1.0f, 0.5f), 50.0f, AudioParameterFloatAttributes().withLabel("mm")));
    mats->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::customFlow, 1}, pl("Własny absorber: opór przepływu"),
        NormalisableRange<float>(1.0f, 100.0f, 0.1f, 0.4f), 10.0f, AudioParameterFloatAttributes().withLabel(pl("kPa·s/m²"))));
    mats->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::customGap, 1}, pl("Własny absorber: szczelina powietrzna"),
        NormalisableRange<float>(0.0f, 500.0f, 1.0f, 0.5f), 0.0f, AudioParameterFloatAttributes().withLabel("mm")));

    // MEDIUM: every value changes the physics (speed of sound, density, absorption). Polish names.
    auto pl = [](const char* t) { return String::fromUTF8(t); };
    auto medium = std::make_unique<AudioProcessorParameterGroup>("medium", pl("OŚRODEK"), "|");
    medium->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::medium, 1}, pl("Ośrodek"), mediumNames(), 0));
    medium->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::admixture, 1}, pl("Domieszka"), admixtureNames(), 0));
    medium->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::admixtureFraction, 1}, pl("Udział domieszki"),
        NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withLabel("%")));
    medium->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::temperature, 1}, pl("Temperatura"),
        NormalisableRange<float>(-50.0f, 100.0f, 0.1f), 20.0f, AudioParameterFloatAttributes().withLabel(pl("°C"))));
    medium->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::humidity, 1}, pl("Wilgotność"),
        NormalisableRange<float>(0.0f, 100.0f, 1.0f), 50.0f, AudioParameterFloatAttributes().withLabel("%")));
    {
        // 1..1000 kPa, logarithmic so that 1 atm sits near the middle.
        NormalisableRange<float> pr(1.0f, 1000.0f,
            [](float a, float b, float v) { return a * std::pow(b / a, v); },
            [](float a, float b, float x) { return std::log(x / a) / std::log(b / a); },
            [](float, float, float x) { return x < 10.0f ? std::round(x * 100.0f) / 100.0f : std::round(x * 10.0f) / 10.0f; });
        medium->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::pressure, 1}, pl("Ciśnienie"), pr, 101.3f,
            AudioParameterFloatAttributes().withLabel("kPa")));
    }
    // Liquids. New parameters only: every existing parameter, preset and automation keeps its meaning.
    medium->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::liquid, 1}, pl("Ciecz"), liquidNames(), 0));
    medium->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::liquidTemperature, 1}, pl("Temperatura cieczy"),
        NormalisableRange<float>(0.0f, 100.0f, 0.1f), 50.0f, AudioParameterFloatAttributes().withLabel(pl("% zakresu"))));
    medium->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::salinity, 1}, pl("Zasolenie"),
        NormalisableRange<float>(0.0f, 42.0f, 0.1f), 35.0f, AudioParameterFloatAttributes().withLabel("PSU")));
    medium->addChild(std::make_unique<AudioParameterBool>(ParameterID{pid::freeSurface, 1}, pl("Lustro cieczy u góry"), false));
    // Audit 2026-12: partly filled rooms (pool, tank, bath). 100 % = the whole room is liquid, as before.
    medium->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::liquidDepth, 1}, pl("Poziom cieczy"),
        NormalisableRange<float>(5.0f, 100.0f, 0.1f), 100.0f, AudioParameterFloatAttributes().withLabel(pl("% wysokości"))));

    auto src = std::make_unique<AudioProcessorParameterGroup>("source", i18n::tr("tab.source"), "|");
    src->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::srcX, 1}, i18n::tr(pid::srcX), NormalisableRange<float>(0.05f, 0.95f, 0.001f), 0.25f, frac));
    src->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::srcY, 1}, i18n::tr(pid::srcY), NormalisableRange<float>(0.05f, 0.95f, 0.001f), 0.5f, frac));
    src->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::srcZ, 1}, i18n::tr(pid::srcZ), NormalisableRange<float>(0.05f, 0.95f, 0.001f), 0.45f, frac));

    auto lis = std::make_unique<AudioProcessorParameterGroup>("listener", i18n::tr("tab.listener"), "|");
    lis->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::lisX, 1}, i18n::tr(pid::lisX), NormalisableRange<float>(0.05f, 0.95f, 0.001f), 0.7f, frac));
    lis->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::lisY, 1}, i18n::tr(pid::lisY), NormalisableRange<float>(0.05f, 0.95f, 0.001f), 0.5f, frac));
    lis->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::lisZ, 1}, i18n::tr(pid::lisZ), NormalisableRange<float>(0.05f, 0.95f, 0.001f), 0.45f, frac));
    lis->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::spacing, 1}, i18n::tr(pid::spacing), NormalisableRange<float>(0.0f, 2.0f, 0.01f), 0.4f, metres));

    auto mix = std::make_unique<AudioProcessorParameterGroup>("mix", i18n::tr("tab.mix"), "|");
    auto db = AudioParameterFloatAttributes().withLabel("dB");
    mix->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::dry, 1}, i18n::tr(pid::dry), NormalisableRange<float>(-60.0f, 0.0f, 0.1f), 0.0f, db));
    mix->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::wet, 1}, i18n::tr(pid::wet), NormalisableRange<float>(-60.0f, 12.0f, 0.1f), -6.0f, db));
    mix->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::quality, 1}, i18n::tr(pid::quality), StringArray{i18n::tr("Draft"), i18n::tr("Full")}, 1));

    // PHYSICAL / CREATIVE. Every creative value is neutral by default, so switching the mode alone
    // never changes the sound; in PHYSICAL mode they are not used at all.
    auto creative = std::make_unique<AudioProcessorParameterGroup>("creative", pl("KREATYWNY"), "|");
    creative->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::mode, 1}, pl("Tryb"),
        StringArray{pl("Fizyczny"), pl("Kreatywny")}, 0));
    auto times = [](float a, float b, float centre) { NormalisableRange<float> r(a, b, 0.0f); r.setSkewForCentre(centre); return r; };
    auto x = AudioParameterFloatAttributes().withLabel(pl("×"));
    creative->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::crRoomScale, 1}, pl("Skala przestrzeni"), times(0.1f, 10.0f, 1.0f), 1.0f, x));
    creative->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::crDecay, 1}, pl("Wydłużenie pogłosu"), times(0.25f, 8.0f, 1.0f), 1.0f, x));
    creative->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::crAbsorption, 1}, pl("Pochłanianie ścian"), times(0.0f, 4.0f, 1.0f), 1.0f, x));
    creative->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::crTilt, 1}, pl("Barwa pochłaniania"), NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 0.0f));
    creative->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::crDensity, 1}, pl("Gęstość odbić"), times(0.01f, 10.0f, 1.0f), 1.0f, x));
    creative->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::crSpeed, 1}, pl("Prędkość dźwięku"), times(0.1f, 5.0f, 1.0f), 1.0f, x));
    creative->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::crMediumAbs, 1}, pl("Pochłanianie w ośrodku"), times(0.0f, 50.0f, 1.0f), 1.0f, x));
    creative->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::crStretch, 1}, pl("Rozciągnięcie odpowiedzi impulsowej"), times(0.25f, 4.0f, 1.0f), 1.0f, x));
    creative->addChild(std::make_unique<AudioParameterBool>(ParameterID{pid::crFreeze, 1}, pl("Zamrożenie ogona"), false));
    creative->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::crFreezeTime, 1}, pl("Moment zamrożenia"), times(20.0f, 2000.0f, 200.0f), 200.0f,
        AudioParameterFloatAttributes().withLabel("ms")));

    l.add(std::move(room), std::move(mats), std::move(medium), std::move(src), std::move(lis), std::move(mix), std::move(creative));
    // LIQUID WAVE GENERATOR (real-time modulation, never a new simulation).
    addWaveParameters(l);
    eq::addParameters(l);  // input and reverb equalizers (never restart the simulation)
    return l;
}

namespace {
MaterialDefinition customAbsorber(const juce::AudioProcessorValueTreeState& s) {
    MaterialDefinition m;
    m.id = "custom_porous_absorber";
    m.category = "Własne";
    m.namePl = "Własny absorber porowaty";
    m.nameEn = "Custom porous absorber";
    m.userDefined = true;
    m.absorptionSource = "Model Miki (1990), parametry użytkownika";
    m.absorption.kind = space::materials::AbsorptionSpec::Kind::Layers;
    m.absorption.layers.push_back({space::materials::Layer::Type::Porous, rawValue(s, pid::customThickness) / 1000.0,
                                   rawValue(s, pid::customFlow) * 1000.0});
    const double gap = rawValue(s, pid::customGap) / 1000.0;
    if (gap > 0.0) m.absorption.layers.push_back({space::materials::Layer::Type::Gas, gap, 0.0});
    m.scattering.kind = space::materials::ScatteringSpec::Kind::Roughness;
    m.scattering.rmsRoughnessM = 0.002;
    return m;
}

MaterialDefinition materialAt(const juce::AudioProcessorValueTreeState& s, int index) {
    if (index >= customMaterialIndex()) return customAbsorber(s);
    return library()[static_cast<std::size_t>(juce::jmax(0, index))];
}

int choiceIndex(const juce::AudioProcessorValueTreeState& s, const char* id, int count) {
    return juce::jlimit(0, count - 1, juce::roundToInt(rawValue(s, id)));
}
} // namespace

std::array<std::optional<MaterialDefinition>, 6> buildMaterials(const juce::AudioProcessorValueTreeState& s) {
    const int n = materialNames().size();
    const int walls = choiceIndex(s, pid::walls, n);
    // Surface order of ShoeboxRoom: x0 (front), x1 (back), y0 (right), y1 (left), floor, ceiling.
    const char* wallIds[4] = {pid::wallFront, pid::wallBack, pid::wallRight, pid::wallLeft};
    std::array<std::optional<MaterialDefinition>, 6> out;
    for (int k = 0; k < 4; ++k) {
        const int own = choiceIndex(s, wallIds[k], n + 1); // 0 = same as "walls"
        out[static_cast<std::size_t>(k)] = materialAt(s, own == 0 ? walls : own - 1);
    }
    out[4] = materialAt(s, choiceIndex(s, pid::floorMat, n));
    out[5] = materialAt(s, choiceIndex(s, pid::ceiling, n));
    return out;
}

namespace {
/** Above this (bounding-box) volume the quick preview leaves out the room-mode model. */
constexpr double kDraftModalMaxVolumeM3 = 4000.0;
} // namespace

space::SceneDesc buildScene(const juce::AudioProcessorValueTreeState& s, double sampleRate, bool draft) {
    space::SceneDesc sc;
    sc.name = "plugin";
    sc.sampleRate = sampleRate;
    sc.shape = buildShape(s);
    sc.room.size = roomSize(s);
    sc.materials = buildMaterials(s);

    sc.medium = buildMedium(s);
    if (const auto lq = selectedLiquid(s); lq && !liquidFillsRoom(s)) {
        // Partly filled room: the gas above, the liquid below its surface (engine: space::LiquidLayer).
        sc.liquidLayer.enabled = true;
        sc.liquidLayer.liquid = buildLiquidMedium(s, *lq);
        sc.liquidLayer.depthM = sc.room.size.z * rawValue(s, pid::liquidDepth) / 100.0;
    }

    const auto pos = computePositions(s);
    sc.source.position = pos.source;
    sc.receivers = {space::ReceiverDesc{"L", pos.micL}, space::ReceiverDesc{"R", pos.micR}};

    sc.simulation.imageSourceOrder = draft ? 2 : 3;
    sc.simulation.rayCount = draft ? 4000 : 30000;
    // Quick preview (audit 2026-12): in large rooms the room-mode sum is the slowest stage of the preview
    // (1-1.6 s for a cathedral) while its range is small (crossover ~60-90 Hz, dense modes): the preview uses
    // the geometric model in all bands; the full-quality response that follows has the modes.
    if (draft && sc.room.size.x * sc.room.size.y * sc.room.size.z > kDraftModalMaxVolumeM3) sc.simulation.waveModel = false;
    sc.simulation.seed = 1;
    sc.simulation.threads = juce::jmax(1, juce::SystemStats::getNumCpus() - 1); // leave one core for audio
    sc.creative = buildCreative(s);
    return sc;
}

} // namespace spacereverb
