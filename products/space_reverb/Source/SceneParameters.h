#pragma once
#include "space/acoustics/Scene.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace spacereverb {

/** Parameter IDs. Every parameter changes the simulated scene or the mix; none is decorative. */
namespace pid {
inline constexpr const char* length = "room_length";
inline constexpr const char* width = "room_width";
inline constexpr const char* height = "room_height";
inline constexpr const char* walls = "walls_material";
inline constexpr const char* floorMat = "floor_material";
inline constexpr const char* ceiling = "ceiling_material";
inline constexpr const char* medium = "medium";
inline constexpr const char* temperature = "temperature";
inline constexpr const char* humidity = "humidity";
inline constexpr const char* pressure = "pressure";
inline constexpr const char* srcX = "source_x";
inline constexpr const char* srcY = "source_y";
inline constexpr const char* srcZ = "source_z";
inline constexpr const char* lisX = "listener_x";
inline constexpr const char* lisY = "listener_y";
inline constexpr const char* lisZ = "listener_z";
inline constexpr const char* spacing = "mic_spacing";
inline constexpr const char* dry = "dry_level";
inline constexpr const char* wet = "wet_level";
inline constexpr const char* quality = "quality";
} // namespace pid

/** Parameters that change the scene (a change triggers a new simulation). */
const juce::StringArray& sceneParameterIds();

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Build the scene from the current parameter values (thread-safe: reads atomics only). */
space::SceneDesc buildScene(const juce::AudioProcessorValueTreeState& state, double sampleRate, bool draft);

/** Names of the illustrative built-in materials (stage 3 replaces them with a documented library). */
const juce::StringArray& materialNames();

} // namespace spacereverb
