#pragma once
#include "space/acoustics/Scene.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace spacereverb {

/** Parameter IDs. Every parameter changes the simulated scene or the mix; none is decorative. */
namespace pid {
inline constexpr const char* length = "room_length";
inline constexpr const char* width = "room_width";
inline constexpr const char* height = "room_height";
inline constexpr const char* walls = "walls_material";        ///< all four walls
inline constexpr const char* wallFront = "wall_front_material"; ///< x = 0 (behind the source); "same as walls" by default
inline constexpr const char* wallBack = "wall_back_material";   ///< x = length (behind the listener)
inline constexpr const char* wallLeft = "wall_left_material";   ///< y = width (left microphone side)
inline constexpr const char* wallRight = "wall_right_material"; ///< y = 0 (right microphone side)
inline constexpr const char* floorMat = "floor_material";
inline constexpr const char* ceiling = "ceiling_material";
inline constexpr const char* customThickness = "custom_absorber_thickness"; ///< mm, porous layer of the custom absorber
inline constexpr const char* customFlow = "custom_absorber_flow_resistivity"; ///< kPa s/m^2
inline constexpr const char* customGap = "custom_absorber_air_gap";       ///< mm, cavity behind the layer
inline constexpr const char* medium = "medium";
inline constexpr const char* admixture = "admixture";
inline constexpr const char* admixtureFraction = "admixture_fraction";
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

/** Material of each room surface from the current parameter values (ShoeboxRoom surface order). */
std::array<std::optional<space::materials::MaterialDefinition>, 6> buildMaterials(const juce::AudioProcessorValueTreeState& state);

/** Build the scene from the current parameter values (thread-safe: reads atomics only). */
space::SceneDesc buildScene(const juce::AudioProcessorValueTreeState& state, double sampleRate, bool draft);

/** Polish display names of the "Medium" choices; index 0 = air, 1 = vacuum, then pure gases. */
const juce::StringArray& mediumNames();
/** Polish display names of the admixture choices; index 0 = none. */
const juce::StringArray& admixtureNames();
/** Medium state described by the current parameter values. */
space::MediumState buildMedium(const juce::AudioProcessorValueTreeState& state);
/** Polish text for an engine medium note key (space::MediumProperties::noteKeys); empty if unknown. */
juce::String mediumNotePl(const std::string& key);
/** One-line Polish summary of the computed medium (gas, c, rho, absorption at 1 kHz and 8 kHz). */
juce::String mediumSummaryPl(const space::MediumProperties& m);

/**
 * Polish display names of the selectable materials: the built-in library (engine/materials,
 * data/materials/builtin.json) followed by the custom porous absorber, whose layer is set with
 * the custom_absorber_* parameters.
 */
const juce::StringArray& materialNames();

/** Index of the custom porous absorber in materialNames(). */
int customMaterialIndex();

} // namespace spacereverb
