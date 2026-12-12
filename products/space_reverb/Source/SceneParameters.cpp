#include "SceneParameters.h"
#include "ui/Strings.h"
#include "space/materials/MaterialLibrary.h"

namespace spacereverb {

namespace {

using space::materials::MaterialDefinition;
using space::materials::MaterialLibrary;

juce::String pl(const char* utf8) { return juce::String::fromUTF8(utf8); }

const std::vector<MaterialDefinition>& library() { return MaterialLibrary::builtin().all(); }

int defaultMaterial(const char* id) { return juce::jmax(0, MaterialLibrary::builtin().indexOf(id)); }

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

int customMaterialIndex() { return static_cast<int>(library().size()); }

const juce::StringArray& sceneParameterIds() {
    static const juce::StringArray ids{pid::length, pid::width, pid::height, pid::walls, pid::wallFront, pid::wallBack,
                                       pid::wallLeft, pid::wallRight, pid::floorMat, pid::ceiling,
                                       pid::customThickness, pid::customFlow, pid::customGap,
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

space::SceneDesc buildScene(const juce::AudioProcessorValueTreeState& s, double sampleRate, bool draft) {
    space::SceneDesc sc;
    sc.name = "plugin";
    sc.sampleRate = sampleRate;
    const space::Vec3 L{rawValue(s, pid::length), rawValue(s, pid::width), rawValue(s, pid::height)};
    sc.room.size = L;
    sc.materials = buildMaterials(s);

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
