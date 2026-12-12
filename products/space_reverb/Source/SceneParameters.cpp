#include "SceneParameters.h"

namespace spacereverb {

namespace {
struct MaterialDef { const char* name; space::BandArray absorption; space::BandArray scattering; };

// Illustrative values only (same as the stage-2 example scenes). Stage 3 brings measured data with sources.
const MaterialDef kMaterials[] = {
    {"Treated plaster (illustrative)", {0.15, 0.20, 0.30, 0.40, 0.45, 0.45, 0.45, 0.45, 0.45}, space::filledBands(0.30)},
    {"Wooden floor (illustrative)",    {0.15, 0.11, 0.10, 0.07, 0.06, 0.07, 0.07, 0.07, 0.07}, space::filledBands(0.10)},
    {"Acoustic ceiling (illustrative)",{0.30, 0.50, 0.70, 0.85, 0.90, 0.90, 0.85, 0.80, 0.80}, space::filledBands(0.20)},
    {"Wood panelling (illustrative)",  {0.14, 0.12, 0.10, 0.08, 0.07, 0.07, 0.07, 0.07, 0.07}, {0.10, 0.20, 0.30, 0.40, 0.50, 0.60, 0.60, 0.60, 0.60}},
    {"Audience seating (illustrative)",{0.40, 0.55, 0.70, 0.80, 0.85, 0.85, 0.85, 0.85, 0.85}, space::filledBands(0.70)},
    {"Rough stone (illustrative)",     {0.02, 0.02, 0.03, 0.04, 0.05, 0.05, 0.05, 0.05, 0.05}, {0.10, 0.15, 0.25, 0.40, 0.50, 0.60, 0.60, 0.60, 0.60}},
};

// Order of the "Medium" choice. Indices 0 and 1 keep the stage-2 meaning (air, vacuum).
struct MediumChoice { const char* namePl; space::Gas gas; bool vacuum; };
const MediumChoice kMediumChoices[] = {
    {"Powietrze", space::Gas::Air, false},
    {"Próżnia", space::Gas::Air, true},
    {"Hel", space::Gas::Helium, false},
    {"Wodór", space::Gas::Hydrogen, false},
    {"Azot", space::Gas::Nitrogen, false},
    {"Tlen", space::Gas::Oxygen, false},
    {"Dwutlenek węgla (CO₂)", space::Gas::CarbonDioxide, false},
    {"Argon", space::Gas::Argon, false},
    {"Neon", space::Gas::Neon, false},
    {"Krypton", space::Gas::Krypton, false},
    {"Ksenon", space::Gas::Xenon, false},
};
constexpr int kNumMediumChoices = static_cast<int>(sizeof(kMediumChoices) / sizeof(kMediumChoices[0]));

float rawValue(const juce::AudioProcessorValueTreeState& s, const char* id) {
    return s.getRawParameterValue(id)->load();
}
} // namespace

const juce::StringArray& materialNames() {
    static const juce::StringArray names = [] {
        juce::StringArray a;
        for (const auto& m : kMaterials) a.add(m.name);
        return a;
    }();
    return names;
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

space::MediumState buildMedium(const juce::AudioProcessorValueTreeState& s) {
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
    };
    for (const auto& [k, t] : kNotes)
        if (key == k) return juce::String::fromUTF8(t);
    return {};
}

juce::String mediumSummaryPl(const space::MediumProperties& m) {
    if (!m.propagates) return juce::String::fromUTF8("Brak propagacji dźwięku");
    juce::String s;
    s << "c = " << juce::String(m.speedOfSound.value, 1) << " m/s"
      << juce::String::fromUTF8(", ρ = ") << juce::String(m.density.value, 3) << juce::String::fromUTF8(" kg/m³")
      << juce::String::fromUTF8(", tłumienie 1 kHz: ") << juce::String(m.attenuationDbPerMAt(1000.0) * 1000.0, 1)
      << " dB/km, 8 kHz: " << juce::String(m.attenuationDbPerMAt(8000.0) * 1000.0, 0) << " dB/km";
    return s;
}

const juce::StringArray& sceneParameterIds() {
    static const juce::StringArray ids{pid::length, pid::width, pid::height, pid::walls, pid::floorMat, pid::ceiling,
                                       pid::medium, pid::admixture, pid::admixtureFraction, pid::temperature, pid::humidity, pid::pressure,
                                       pid::srcX, pid::srcY, pid::srcZ, pid::lisX, pid::lisY, pid::lisZ,
                                       pid::spacing, pid::quality};
    return ids;
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto metres = AudioParameterFloatAttributes().withLabel("m");
    auto frac = AudioParameterFloatAttributes().withLabel("%").withStringFromValueFunction(
        [](float v, int) { return String(juce::roundToInt(v * 100.0f)); });

    auto room = std::make_unique<AudioProcessorParameterGroup>("room", "ROOM", "|");
    room->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::length, 1}, "Length", NormalisableRange<float>(2.0f, 50.0f, 0.01f, 0.5f), 8.0f, metres));
    room->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::width, 1}, "Width", NormalisableRange<float>(2.0f, 40.0f, 0.01f, 0.5f), 6.0f, metres));
    room->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::height, 1}, "Height", NormalisableRange<float>(2.0f, 25.0f, 0.01f, 0.5f), 3.5f, metres));

    auto mats = std::make_unique<AudioProcessorParameterGroup>("materials", "MATERIALS", "|");
    mats->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::walls, 1}, "Walls", materialNames(), 0));
    mats->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::floorMat, 1}, "Floor", materialNames(), 1));
    mats->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::ceiling, 1}, "Ceiling", materialNames(), 2));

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

    auto src = std::make_unique<AudioProcessorParameterGroup>("source", "SOURCE", "|");
    src->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::srcX, 1}, "Source X", NormalisableRange<float>(0.05f, 0.95f, 0.001f), 0.25f, frac));
    src->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::srcY, 1}, "Source Y", NormalisableRange<float>(0.05f, 0.95f, 0.001f), 0.5f, frac));
    src->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::srcZ, 1}, "Source Z", NormalisableRange<float>(0.05f, 0.95f, 0.001f), 0.45f, frac));

    auto lis = std::make_unique<AudioProcessorParameterGroup>("listener", "LISTENER", "|");
    lis->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::lisX, 1}, "Listener X", NormalisableRange<float>(0.05f, 0.95f, 0.001f), 0.7f, frac));
    lis->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::lisY, 1}, "Listener Y", NormalisableRange<float>(0.05f, 0.95f, 0.001f), 0.5f, frac));
    lis->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::lisZ, 1}, "Listener Z", NormalisableRange<float>(0.05f, 0.95f, 0.001f), 0.45f, frac));
    lis->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::spacing, 1}, "Mic spacing (AB)", NormalisableRange<float>(0.0f, 2.0f, 0.01f), 0.4f, metres));

    auto mix = std::make_unique<AudioProcessorParameterGroup>("mix", "MIX", "|");
    auto db = AudioParameterFloatAttributes().withLabel("dB");
    mix->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::dry, 1}, "Dry", NormalisableRange<float>(-60.0f, 0.0f, 0.1f), 0.0f, db));
    mix->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::wet, 1}, "Wet", NormalisableRange<float>(-60.0f, 12.0f, 0.1f), -6.0f, db));
    mix->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::quality, 1}, "Simulation quality", StringArray{"Draft", "Full"}, 1));

    l.add(std::move(room), std::move(mats), std::move(medium), std::move(src), std::move(lis), std::move(mix));
    return l;
}

space::SceneDesc buildScene(const juce::AudioProcessorValueTreeState& s, double sampleRate, bool draft) {
    space::SceneDesc sc;
    sc.name = "plugin";
    sc.sampleRate = sampleRate;
    const space::Vec3 L{rawValue(s, pid::length), rawValue(s, pid::width), rawValue(s, pid::height)};
    sc.room.size = L;
    auto mat = [&](const char* id) { return kMaterials[juce::jlimit(0, materialNames().size() - 1, juce::roundToInt(rawValue(s, id)))]; };
    for (int k = 0; k < 4; ++k) { const auto m = mat(pid::walls); sc.room.surfaces[k] = {m.name, m.absorption, m.scattering}; }
    { const auto m = mat(pid::floorMat); sc.room.surfaces[4] = {m.name, m.absorption, m.scattering}; }
    { const auto m = mat(pid::ceiling); sc.room.surfaces[5] = {m.name, m.absorption, m.scattering}; }

    sc.medium = buildMedium(s);

    sc.source.position = {rawValue(s, pid::srcX) * L.x, rawValue(s, pid::srcY) * L.y, rawValue(s, pid::srcZ) * L.z};
    const space::Vec3 lis{rawValue(s, pid::lisX) * L.x, rawValue(s, pid::lisY) * L.y, rawValue(s, pid::lisZ) * L.z};
    const double half = 0.5 * rawValue(s, pid::spacing);
    auto clampY = [&](double y) { return juce::jlimit(0.05 * L.y, 0.95 * L.y, y); };
    sc.receivers = {space::ReceiverDesc{"L", {lis.x, clampY(lis.y + half), lis.z}},
                    space::ReceiverDesc{"R", {lis.x, clampY(lis.y - half), lis.z}}};

    sc.simulation.imageSourceOrder = draft ? 2 : 3;
    sc.simulation.rayCount = draft ? 4000 : 30000;
    sc.simulation.seed = 1;
    sc.simulation.threads = juce::jmax(1, juce::SystemStats::getNumCpus() - 1); // leave one core for audio
    return sc;
}

} // namespace spacereverb
