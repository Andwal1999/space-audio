#include "EqParameters.h"
#include "../ui/Strings.h"
#include <cmath>

namespace spacereverb::eq {

using space::render::EqBandSettings;
using space::render::EqFilterType;

namespace {

// Gains move in 0.1 dB steps. JUCE snaps a parameter to its step as start + step * n in float; where the
// compiler fuses that into one multiply-add (Apple Silicon) "0.0 dB" comes out as 3.6e-7 dB, so a flat
// band would no longer be bit-exact. Snapping again here in double gives exactly 0 on every platform.
double snapGainDb(float db) { return std::round(static_cast<double>(db) * 10.0) / 10.0; }

const char* prefix(Target t) { return t == Target::Input ? "eq_in_" : "eq_wet_"; }

struct BandDefault { EqFilterType type; float freq; float q; int slopeIndex; };
// A sensible starting layout (like a console EQ): HP, low shelf, two bells, high shelf, LP. All off.
const BandDefault kDefaults[kBands] = {
    {EqFilterType::HighPass, 30.0f, 0.707f, 1},  {EqFilterType::LowShelf, 120.0f, 0.707f, 0},
    {EqFilterType::Bell, 400.0f, 1.0f, 0},       {EqFilterType::Bell, 2500.0f, 1.0f, 0},
    {EqFilterType::HighShelf, 8000.0f, 0.707f, 0}, {EqFilterType::LowPass, 16000.0f, 0.707f, 1},
};

juce::NormalisableRange<float> logRange(float lo, float hi) {
    return {lo, hi,
            [](float a, float b, float v) { return a * std::pow(b / a, v); },
            [](float a, float b, float x) { return std::log(x / a) / std::log(b / a); },
            [](float, float, float x) { return x; }};
}

juce::String hz(float v) {
    return v >= 1000.0f ? i18n::number(v / 1000.0, v >= 10000.0f ? 1 : 2) + " kHz" : i18n::number(v, v < 100.0f ? 1 : 0) + " Hz";
}

} // namespace

juce::String id(Target t, int band, const char* field) {
    juce::String s(prefix(t));
    if (band >= 0) s << "b" << (band + 1) << "_";
    return s + field;
}

bool isEqParameter(const juce::String& pid) { return pid.startsWith("eq_in_") || pid.startsWith("eq_wet_"); }

const juce::StringArray& typeNames() {
    static const juce::StringArray names{i18n::tr("eq.type.bell"),     i18n::tr("eq.type.lowShelf"), i18n::tr("eq.type.highShelf"),
                                         i18n::tr("eq.type.highPass"), i18n::tr("eq.type.lowPass"),  i18n::tr("eq.type.notch")};
    return names;
}

void addParameters(juce::AudioProcessorValueTreeState::ParameterLayout& layout) {
    using namespace juce;
    using L = space::render::EqLimits;
    for (auto t : {Target::Input, Target::Reverb}) {
        const auto section = i18n::tr(t == Target::Input ? "eq.section.input" : "eq.section.reverb");
        auto group = std::make_unique<AudioProcessorParameterGroup>(prefix(t) + String("group"), section.toUpperCase(), "|");
        auto dbAttr = AudioParameterFloatAttributes().withLabel("dB").withStringFromValueFunction(
            [](float v, int) { return (v > 0.04f ? "+" : "") + i18n::number(v, 1); });
        group->addChild(std::make_unique<AudioParameterBool>(ParameterID{id(t, -1, "on"), 1}, i18n::trf("eq.param.on", {section}), false));
        group->addChild(std::make_unique<AudioParameterFloat>(ParameterID{id(t, -1, "gain"), 1}, i18n::trf("eq.param.output", {section}),
                                                              NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f, dbAttr));
        StringArray slopes;
        for (int s : kSlopes) slopes.add(String(s) + " dB/okt");
        for (int b = 0; b < kBands; ++b) {
            const auto& d = kDefaults[b];
            auto name = [&](const char* field) { return i18n::trf("eq.param.band", {section, String(b + 1), i18n::tr(field)}); };
            group->addChild(std::make_unique<AudioParameterBool>(ParameterID{id(t, b, "on"), 1}, name("eq.field.on"), false));
            group->addChild(std::make_unique<AudioParameterChoice>(ParameterID{id(t, b, "type"), 1}, name("eq.field.type"), typeNames(),
                                                                   static_cast<int>(d.type)));
            group->addChild(std::make_unique<AudioParameterFloat>(
                ParameterID{id(t, b, "freq"), 1}, name("eq.field.freq"), logRange(20.0f, 20000.0f), d.freq,
                AudioParameterFloatAttributes().withLabel("").withStringFromValueFunction([](float v, int) { return hz(v); })
                    .withValueFromStringFunction([](const String& s) {
                        const auto v = s.replaceCharacter(',', '.').retainCharacters("0123456789.").getFloatValue();
                        return s.containsIgnoreCase("k") ? v * 1000.0f : v;
                    })));
            group->addChild(std::make_unique<AudioParameterFloat>(ParameterID{id(t, b, "gain"), 1}, name("eq.field.gain"),
                                                                  NormalisableRange<float>(static_cast<float>(L::minGainDb), static_cast<float>(L::maxGainDb), 0.1f),
                                                                  0.0f, dbAttr));
            group->addChild(std::make_unique<AudioParameterFloat>(
                ParameterID{id(t, b, "q"), 1}, name("eq.field.q"), logRange(static_cast<float>(L::minQ), static_cast<float>(L::maxQ)), d.q,
                AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return i18n::number(v, v < 10.0f ? 2 : 1); })));
            group->addChild(std::make_unique<AudioParameterChoice>(ParameterID{id(t, b, "slope"), 1}, name("eq.field.slope"), slopes, d.slopeIndex));
        }
        layout.add(std::move(group));
    }
}

void EqRefs::bind(juce::AudioProcessorValueTreeState& state, Target t) {
    on = state.getRawParameterValue(id(t, -1, "on"));
    gain = state.getRawParameterValue(id(t, -1, "gain"));
    for (int b = 0; b < kBands; ++b) {
        auto& r = bands[static_cast<std::size_t>(b)];
        r.on = state.getRawParameterValue(id(t, b, "on"));
        r.type = state.getRawParameterValue(id(t, b, "type"));
        r.freq = state.getRawParameterValue(id(t, b, "freq"));
        r.gain = state.getRawParameterValue(id(t, b, "gain"));
        r.q = state.getRawParameterValue(id(t, b, "q"));
        r.slope = state.getRawParameterValue(id(t, b, "slope"));
        jassert(r.on && r.type && r.freq && r.gain && r.q && r.slope);
    }
    jassert(on && gain);
}

EqBandSettings EqRefs::band(int b) const {
    const auto& r = bands[static_cast<std::size_t>(b)];
    EqBandSettings s;
    s.enabled = r.on->load() > 0.5f;
    s.type = static_cast<EqFilterType>(juce::jlimit(0, space::render::kNumEqFilterTypes - 1, juce::roundToInt(r.type->load())));
    s.frequencyHz = r.freq->load();
    s.gainDb = snapGainDb(r.gain->load());
    s.q = r.q->load();
    s.slopeDbPerOct = kSlopes[juce::jlimit(0, 3, juce::roundToInt(r.slope->load()))];
    return s;
}

void EqRefs::apply(space::render::ParametricEq& eq) const {
    // Section off = every band off and 0 dB out: the equalizer fades to its bit-exact bypass.
    const bool active = sectionOn();
    for (int b = 0; b < kBands; ++b) {
        auto s = band(b);
        s.enabled = s.enabled && active;
        eq.setBand(b, s);
    }
    eq.setOutputGainDb(active ? outputGainDb() : 0.0);
}

double EqRefs::outputGainDb() const { return snapGainDb(gain->load()); }

} // namespace spacereverb::eq
