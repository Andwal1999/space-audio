#pragma once
#include "space/render/ParametricEq.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <memory>

namespace spacereverb::eq {

/**
 * The two equalizers of the plugin: INPUT corrects the signal before everything (dry path and
 * reverb feed), REVERB corrects only the wet signal. Each has kBands bands plus on/off and an
 * output gain. Parameter IDs: eq_in_on, eq_in_gain, eq_in_b1_on, eq_in_b1_type, eq_in_b1_freq,
 * eq_in_b1_gain, eq_in_b1_q, eq_in_b1_slope ... and the same with eq_wet_.
 *
 * Everything is off by default: a new instance and every old session sound exactly as before.
 * The EQ parameters never restart the simulation (they are not scene parameters).
 */
enum class Target { Input = 0, Reverb = 1 };
inline constexpr int kBands = 6;
inline constexpr int kSlopes[] = {12, 24, 36, 48};

/** Parameter ID, e.g. id(Target::Input, 2, "freq") = "eq_in_b3_freq"; band < 0 = section-wide ("on", "gain"). */
juce::String id(Target t, int band, const char* field);
/** True for every parameter of either equalizer. */
bool isEqParameter(const juce::String& id);

/** Adds both parameter groups ("KOREKCJA WEJŚCIA", "KOREKCJA POGŁOSU") to the layout. */
void addParameters(juce::AudioProcessorValueTreeState::ParameterLayout& layout);

/** Band settings from the current parameter values (thread-safe, reads atomics only). */
struct BandRefs { std::atomic<float>* on; std::atomic<float>* type; std::atomic<float>* freq; std::atomic<float>* gain; std::atomic<float>* q; std::atomic<float>* slope; };
struct EqRefs {
    std::atomic<float>* on = nullptr;
    std::atomic<float>* gain = nullptr;
    std::array<BandRefs, kBands> bands{};
    void bind(juce::AudioProcessorValueTreeState& state, Target t);
    /** Audio thread: push the current values into the equalizer (cheap when nothing changed). */
    void apply(space::render::ParametricEq& eq) const;
    space::render::EqBandSettings band(int b) const;
    bool sectionOn() const { return on->load() > 0.5f; }
    double outputGainDb() const;   // snapped to the 0.1 dB grid (exactly 0 for "0.0 dB")
};

/** Polish display names of the filter shapes (in space::render::EqFilterType order). */
const juce::StringArray& typeNames();

} // namespace spacereverb::eq
