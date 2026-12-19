#pragma once
#include "space/acoustics/Scene.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace spacereverb {

/** Parameter IDs. Every parameter changes the simulated scene or the mix; none is decorative. */
namespace pid {
inline constexpr const char* length = "room_length";
inline constexpr const char* width = "room_width";
inline constexpr const char* height = "room_height";
inline constexpr const char* shape = "room_shape";             ///< stage 6: geometry::ShapeKind (same order)
inline constexpr const char* cornerRadius = "corner_radius";   ///< m, rounded corners
inline constexpr const char* splay = "wall_splay";             ///< deg, non-parallel side walls
inline constexpr const char* tilt = "ceiling_tilt";            ///< deg, sloped ceiling
inline constexpr const char* vault = "vault_height";           ///< share of the height taken by the vault / roof / dome
inline constexpr const char* curvature = "vault_curvature";    ///< 0 = straight (gable, cone) .. 1 = round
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
// Liquids (WATER, LIQUEFIED GASES, ACIDS). liquid = 0 keeps the gas of "medium"; otherwise the room is
// filled with the liquid and the gas-only controls (admixture, humidity, gas temperature) do not apply.
inline constexpr const char* liquid = "liquid";                       ///< 0 = none (gas), then liquidKeys() order
inline constexpr const char* liquidTemperature = "liquid_temperature"; ///< % of the liquid range, 50 = typical
inline constexpr const char* salinity = "salinity";                   ///< PSU (g/kg), sea water only
inline constexpr const char* freeSurface = "free_surface";            ///< bool, ceiling = free surface of the liquid
/** % of the room height filled with the liquid; 100 = the whole room (as before). Below 100 the gas selected in
 *  "medium" fills the rest: source and listener can be under, above or on both sides of the surface. */
inline constexpr const char* liquidDepth = "liquid_depth";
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

// PHYSICAL / CREATIVE mode (docs/adr/0007-creative-mode.md). The creative values only act in CREATIVE mode.
inline constexpr const char* mode = "mode";                                  ///< 0 = PHYSICAL, 1 = CREATIVE
inline constexpr const char* crRoomScale = "creative_room_scale";            ///< x, uniform room scale
inline constexpr const char* crDecay = "creative_decay_stretch";             ///< x, decay time multiplier
inline constexpr const char* crAbsorption = "creative_wall_absorption";      ///< x, wall absorption multiplier
inline constexpr const char* crTilt = "creative_absorption_tilt";            ///< -1..1, spectral tilt of wall absorption
inline constexpr const char* crDensity = "creative_reflection_density";     ///< x, diffuse reflection density
inline constexpr const char* crSpeed = "creative_speed_of_sound";            ///< x, speed of sound
inline constexpr const char* crMediumAbs = "creative_medium_absorption";     ///< x, sound absorption of the gas
inline constexpr const char* crStretch = "creative_ir_stretch";              ///< x, time stretch of the response
inline constexpr const char* crFreeze = "creative_freeze";                   ///< bool, tail stops decaying
inline constexpr const char* crFreezeTime = "creative_freeze_time";          ///< ms, freeze moment
} // namespace pid

/** IDs of the creative parameters (they change the sound only in CREATIVE mode). */
const juce::StringArray& creativeParameterIds();
/** True when the plugin is in CREATIVE mode. */
bool isCreativeMode(const juce::AudioProcessorValueTreeState& state);
/** Creative settings from the parameters (enabled = CREATIVE mode). */
space::CreativeSettings buildCreative(const juce::AudioProcessorValueTreeState& state);

/** Stable keys of the "Medium" choices (presets): air, vacuum, helium, ... */
const juce::StringArray& mediumKeys();
/** Stable keys of the admixture choices: none, then the same keys as mediumKeys() without vacuum. */
const juce::StringArray& admixtureKeys();
/** Stable keys of materialNames(): material ids of the library, then custom_porous_absorber. */
const juce::StringArray& materialKeys();

/** Polish display names of the room shapes, in geometry::ShapeKind order. */
const juce::StringArray& shapeNames();
/** Room shape from the current parameter values. */
space::geometry::RoomShape buildShape(const juce::AudioProcessorValueTreeState& state);
/** Dimensions used by the current shape (the cube and the sphere use the length for all three). */
space::Vec3 roomSize(const juce::AudioProcessorValueTreeState& state);
/** True when the parameter applies to the shape (shape-specific controls are hidden otherwise). */
bool shapeUsesParameter(space::geometry::ShapeKind kind, const juce::String& id);
/** Room mesh for a shape (cached, thread-safe); null for the rectangular box. */
std::shared_ptr<const space::geometry::RoomMesh> roomMesh(const space::geometry::RoomShape& shape, const space::Vec3& size);

/**
 * Source, listener and microphone positions in metres from the parameter values. Positions are shares
 * of the room dimensions; in rooms that do not fill their bounding box (dome, sphere ...) a point outside
 * is moved towards the room centre until it is inside, with a small distance to the surfaces.
 */
struct Positions { space::Vec3 source, listener, micL, micR; };
Positions computePositions(const juce::AudioProcessorValueTreeState& state);

/** Parameters that change the scene (a change triggers a new simulation). */
const juce::StringArray& sceneParameterIds();

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Material of each room surface from the current parameter values (ShoeboxRoom surface order). */
std::array<std::optional<space::materials::MaterialDefinition>, 6> buildMaterials(const juce::AudioProcessorValueTreeState& state);

/** Build the scene from the current parameter values (thread-safe: reads atomics only). */
space::SceneDesc buildScene(const juce::AudioProcessorValueTreeState& state, double sampleRate, bool draft);

/** Stable keys of the liquid choices: none, then space::liquid ids (water, sea_water, ...). */
const juce::StringArray& liquidKeys();
/** Polish display names of the liquid choices (index 0 = none), with their group (Woda / Gaz skroplony / Kwas). */
const juce::StringArray& liquidNames();
/** Liquid selected by the parameters, or nullopt for a gas / vacuum. */
std::optional<space::Liquid> selectedLiquid(const juce::AudioProcessorValueTreeState& state);
/**
 * Liquid temperature in C from the liquid_temperature share: 0 % = lowest temperature of the liquid range,
 * 50 % = typical temperature (room temperature or normal boiling point), 100 % = highest.
 */
double liquidTemperatureC(space::Liquid l, double percent);
/** True when a MEDIUM control applies to the current medium (gas-only controls are hidden for liquids and vice versa). */
bool mediumUsesParameter(const juce::AudioProcessorValueTreeState& state, const juce::String& id);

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
