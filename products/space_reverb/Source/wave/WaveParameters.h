#pragma once
#include "space/modulation/WaveModulator.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace spacereverb {

/**
 * Parameters of the LIQUID WAVE GENERATOR (docs/adr/0009-liquid-wave-generator.md).
 * None of them changes the simulated room: they never start a new simulation. They are not part
 * of space presets either (like Dry / Wet), so choosing a preset keeps the waves as they are.
 */
namespace wpid {
inline constexpr const char* enabled = "wave_enabled";
inline constexpr const char* mix = "wave_mix";
inline constexpr const char* probeX = "wave_probe_x";
inline constexpr const char* probeY = "wave_probe_y";
inline constexpr const char* modWet = "wave_mod_wet";
inline constexpr const char* modBrightness = "wave_mod_brightness";
inline constexpr const char* modWidth = "wave_mod_width";
inline constexpr const char* modPan = "wave_mod_pan";
inline constexpr const char* modDelay = "wave_mod_delay";
/** Per-source parameter: wave<n>_<field>, n = 1..4. Fields: enabled type freq amp speed phase damping turbulence x y */
juce::String source(int index, const char* field);
inline constexpr const char* kSourceFields[] = {"enabled", "type", "freq", "amp", "speed", "phase", "damping", "turbulence", "x", "y"};
} // namespace wpid

/** Polish names of the wave types (space::modulation::WaveType order) and of the mix modes. */
const juce::StringArray& waveTypeNames();
const juce::StringArray& waveMixNames();

/** True for the generator's parameters (excluded from presets, no simulation restart). */
bool isWaveParameter(const juce::String& id);

/** Adds the generator's parameter group to the plugin layout. */
void addWaveParameters(juce::AudioProcessorValueTreeState::ParameterLayout& layout);

/** Raw parameter pointers looked up once; read() is real-time safe (atomic loads only). */
class WaveParameterReader {
public:
    explicit WaveParameterReader(juce::AudioProcessorValueTreeState& state);
    void read(space::modulation::WaveSettings& s, space::modulation::ModulationDepths& d) const;

private:
    struct SourcePtrs { std::atomic<float>* f[10]; };
    std::atomic<float>* enabled;
    std::atomic<float>* mix;
    std::atomic<float>* probe[2];
    std::atomic<float>* depth[5];
    std::array<SourcePtrs, space::modulation::kMaxWaveSources> src{};
};

} // namespace spacereverb
