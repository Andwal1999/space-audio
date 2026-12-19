#include "WaveParameters.h"
#include "../ui/Strings.h"
#include <cmath>

namespace spacereverb {

using namespace space::modulation;

juce::String wpid::source(int index, const char* field) { return "wave" + juce::String(index + 1) + "_" + field; }

const juce::StringArray& waveTypeNames() {
    static const juce::StringArray names = [] {
        juce::StringArray a;
        for (const char* k : {"wave.type.sine", "wave.type.circular", "wave.type.ripple", "wave.type.shockwave",
                              "wave.type.interference", "wave.type.turbulence", "wave.type.vortex"})
            a.add(i18n::tr(k));
        return a;
    }();
    return names;
}

const juce::StringArray& waveMixNames() {
    static const juce::StringArray names = [] {
        juce::StringArray a;
        for (const char* k : {"wave.mix.sum", "wave.mix.product", "wave.mix.strongest"}) a.add(i18n::tr(k));
        return a;
    }();
    return names;
}

bool isWaveParameter(const juce::String& id) { return id.startsWith("wave"); }

namespace {
juce::NormalisableRange<float> logRange(float lo, float hi) {
    return {lo, hi,
            [](float a, float b, float v) { return a * std::pow(b / a, v); },
            [](float a, float b, float x) { return std::log(x / a) / std::log(b / a); },
            [](float, float, float x) { return x < 1.0f ? std::round(x * 1000.0f) / 1000.0f : std::round(x * 100.0f) / 100.0f; }};
}

struct SourceDefaults { bool on; WaveType type; float freq, amp, speed, x, y; };
// Defaults (audit 2026-12, docs/reports/audit-2026-12.md): with the earlier ones (probe 0.9 from source 1,
// damping 20 %, level 4 dB, position 30 %) the wave at the probe reached only +-0.28 and switching the
// generator on changed the default mix by 0.6 dB peak-to-peak, below the just-noticeable level change.
// Now: probe 0.6 from source 1, damping 10 %, level 8 dB, colour 3 dB, width 30 %, position 50 %.
const SourceDefaults kDefaults[kMaxWaveSources] = {
    {true, WaveType::Circular, 0.5f, 80.0f, 0.5f, -0.55f, 0.0f},
    {false, WaveType::Ripple, 1.2f, 70.0f, 0.6f, 0.5f, 0.55f},
    {false, WaveType::Vortex, 0.25f, 70.0f, 0.4f, 0.1f, -0.6f},
    {false, WaveType::Interference, 2.0f, 60.0f, 0.8f, -0.6f, -0.6f},
};
} // namespace

void addWaveParameters(juce::AudioProcessorValueTreeState::ParameterLayout& layout) {
    using namespace juce;
    auto group = std::make_unique<AudioProcessorParameterGroup>("waves", i18n::tr("wave.group"), "|");
    auto pct = AudioParameterFloatAttributes().withLabel("%");
    auto pos = NormalisableRange<float>(-1.0f, 1.0f, 0.001f);
    group->addChild(std::make_unique<AudioParameterBool>(ParameterID{wpid::enabled, 1}, i18n::tr(wpid::enabled), false));
    group->addChild(std::make_unique<AudioParameterChoice>(ParameterID{wpid::mix, 1}, i18n::tr(wpid::mix), waveMixNames(), 0));
    group->addChild(std::make_unique<AudioParameterFloat>(ParameterID{wpid::probeX, 1}, i18n::tr(wpid::probeX), pos, 0.05f));
    group->addChild(std::make_unique<AudioParameterFloat>(ParameterID{wpid::probeY, 1}, i18n::tr(wpid::probeY), pos, -0.05f));
    group->addChild(std::make_unique<AudioParameterFloat>(ParameterID{wpid::modWet, 1}, i18n::tr(wpid::modWet),
        NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 8.0f, AudioParameterFloatAttributes().withLabel("dB")));
    group->addChild(std::make_unique<AudioParameterFloat>(ParameterID{wpid::modBrightness, 1}, i18n::tr(wpid::modBrightness),
        NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 3.0f, AudioParameterFloatAttributes().withLabel("dB")));
    group->addChild(std::make_unique<AudioParameterFloat>(ParameterID{wpid::modWidth, 1}, i18n::tr(wpid::modWidth),
        NormalisableRange<float>(-100.0f, 100.0f, 1.0f), 30.0f, pct));
    group->addChild(std::make_unique<AudioParameterFloat>(ParameterID{wpid::modPan, 1}, i18n::tr(wpid::modPan),
        NormalisableRange<float>(-100.0f, 100.0f, 1.0f), 50.0f, pct));
    group->addChild(std::make_unique<AudioParameterFloat>(ParameterID{wpid::modDelay, 1}, i18n::tr(wpid::modDelay),
        NormalisableRange<float>(0.0f, WaveModulator::kMaxDelayMs, 0.1f, 0.6f), 0.0f, AudioParameterFloatAttributes().withLabel("ms")));

    for (int i = 0; i < kMaxWaveSources; ++i) {
        const auto& d = kDefaults[i];
        auto name = [i](const char* field) { return i18n::trf((juce::String("wave.src.") + field).toRawUTF8(), {juce::String(i + 1)}); };
        auto id = [i](const char* field) { return ParameterID{wpid::source(i, field), 1}; };
        auto sub = std::make_unique<AudioProcessorParameterGroup>("wave" + juce::String(i + 1), i18n::trf("wave.src", {juce::String(i + 1)}), "|");
        sub->addChild(std::make_unique<AudioParameterBool>(id("enabled"), name("enabled"), d.on));
        sub->addChild(std::make_unique<AudioParameterChoice>(id("type"), name("type"), waveTypeNames(), static_cast<int>(d.type)));
        sub->addChild(std::make_unique<AudioParameterFloat>(id("freq"), name("freq"), logRange(0.01f, 20.0f), d.freq, AudioParameterFloatAttributes().withLabel("Hz")));
        sub->addChild(std::make_unique<AudioParameterFloat>(id("amp"), name("amp"), NormalisableRange<float>(0.0f, 100.0f, 0.1f), d.amp, pct));
        sub->addChild(std::make_unique<AudioParameterFloat>(id("speed"), name("speed"), logRange(0.05f, 5.0f), d.speed,
            AudioParameterFloatAttributes().withLabel(i18n::tr("wave.unit.speed"))));
        sub->addChild(std::make_unique<AudioParameterFloat>(id("phase"), name("phase"), NormalisableRange<float>(0.0f, 360.0f, 0.1f), 0.0f,
            AudioParameterFloatAttributes().withLabel(juce::String::fromUTF8("°"))));
        sub->addChild(std::make_unique<AudioParameterFloat>(id("damping"), name("damping"), NormalisableRange<float>(0.0f, 100.0f, 0.1f), 10.0f, pct));
        sub->addChild(std::make_unique<AudioParameterFloat>(id("turbulence"), name("turbulence"), NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f, pct));
        sub->addChild(std::make_unique<AudioParameterFloat>(id("x"), name("x"), pos, d.x));
        sub->addChild(std::make_unique<AudioParameterFloat>(id("y"), name("y"), pos, d.y));
        group->addChild(std::move(sub));
    }
    layout.add(std::move(group));
}

WaveParameterReader::WaveParameterReader(juce::AudioProcessorValueTreeState& state) {
    auto get = [&state](const juce::String& id) {
        auto* p = state.getRawParameterValue(id);
        jassert(p != nullptr);
        return p;
    };
    enabled = get(wpid::enabled);
    mix = get(wpid::mix);
    probe[0] = get(wpid::probeX);
    probe[1] = get(wpid::probeY);
    const char* depths[] = {wpid::modWet, wpid::modBrightness, wpid::modWidth, wpid::modPan, wpid::modDelay};
    for (int k = 0; k < 5; ++k) depth[k] = get(depths[k]);
    for (int i = 0; i < kMaxWaveSources; ++i)
        for (int f = 0; f < 10; ++f) src[static_cast<std::size_t>(i)].f[f] = get(wpid::source(i, wpid::kSourceFields[f]));
}

void WaveParameterReader::read(WaveSettings& s, ModulationDepths& d) const {
    s.enabled = enabled->load() > 0.5f;
    s.mix = static_cast<MixMode>(juce::jlimit(0, kNumMixModes - 1, juce::roundToInt(mix->load())));
    s.probeX = probe[0]->load();
    s.probeY = probe[1]->load();
    d.wetDb = depth[0]->load();
    d.brightnessDb = depth[1]->load();
    d.width = depth[2]->load() / 100.0f;
    d.pan = depth[3]->load() / 100.0f;
    d.delayMs = depth[4]->load();
    for (int i = 0; i < kMaxWaveSources; ++i) {
        const auto& p = src[static_cast<std::size_t>(i)];
        auto& o = s.sources[static_cast<std::size_t>(i)];
        o.enabled = p.f[0]->load() > 0.5f;
        o.type = static_cast<WaveType>(juce::jlimit(0, kNumWaveTypes - 1, juce::roundToInt(p.f[1]->load())));
        o.frequencyHz = p.f[2]->load();
        o.amplitude = p.f[3]->load() / 100.0f;
        o.speed = p.f[4]->load();
        o.phase = p.f[5]->load() / 360.0f;
        o.damping = p.f[6]->load() / 100.0f;
        o.turbulence = p.f[7]->load() / 100.0f;
        o.x = p.f[8]->load();
        o.y = p.f[9]->load();
    }
}

} // namespace spacereverb
