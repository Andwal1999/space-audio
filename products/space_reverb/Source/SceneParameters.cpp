#include "SceneParameters.h"
#include "ui/Strings.h"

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

const juce::StringArray& sceneParameterIds() {
    static const juce::StringArray ids{pid::length, pid::width, pid::height, pid::walls, pid::floorMat, pid::ceiling,
                                       pid::medium, pid::temperature, pid::humidity, pid::pressure,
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

    auto room = std::make_unique<AudioProcessorParameterGroup>("room", i18n::tr("tab.room"), "|");
    room->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::length, 1}, i18n::tr(pid::length), NormalisableRange<float>(2.0f, 50.0f, 0.01f, 0.5f), 8.0f, metres));
    room->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::width, 1}, i18n::tr(pid::width), NormalisableRange<float>(2.0f, 40.0f, 0.01f, 0.5f), 6.0f, metres));
    room->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::height, 1}, i18n::tr(pid::height), NormalisableRange<float>(2.0f, 25.0f, 0.01f, 0.5f), 3.5f, metres));

    auto mats = std::make_unique<AudioProcessorParameterGroup>("materials", "MATERIALS", "|");
    mats->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::walls, 1}, "Walls", materialNames(), 0));
    mats->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::floorMat, 1}, "Floor", materialNames(), 1));
    mats->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::ceiling, 1}, "Ceiling", materialNames(), 2));

    auto medium = std::make_unique<AudioProcessorParameterGroup>("medium", "MEDIUM", "|");
    medium->addChild(std::make_unique<AudioParameterChoice>(ParameterID{pid::medium, 1}, "Medium", StringArray{"Air", "Vacuum"}, 0));
    medium->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::temperature, 1}, "Temperature", NormalisableRange<float>(-20.0f, 50.0f, 0.1f), 20.0f, AudioParameterFloatAttributes().withLabel("C")));
    medium->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::humidity, 1}, "Humidity", NormalisableRange<float>(10.0f, 100.0f, 1.0f), 50.0f, AudioParameterFloatAttributes().withLabel("%")));
    medium->addChild(std::make_unique<AudioParameterFloat>(ParameterID{pid::pressure, 1}, "Pressure", NormalisableRange<float>(50.0f, 200.0f, 0.1f), 101.3f, AudioParameterFloatAttributes().withLabel("kPa")));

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

    sc.medium.type = juce::roundToInt(rawValue(s, pid::medium)) == 1 ? space::MediumType::Vacuum : space::MediumType::Air;
    sc.medium.temperatureC = rawValue(s, pid::temperature);
    sc.medium.relativeHumidityPercent = rawValue(s, pid::humidity);
    sc.medium.pressurePa = rawValue(s, pid::pressure) * 1000.0;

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
