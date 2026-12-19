#pragma once
#include <atomic>
#include "space/core/Vec3.h"
#include "space/acoustics/Creative.h"
#include "space/physics/Medium.h"
#include "space/materials/Material.h"
#include "space/physics/ShoeboxRoom.h"
#include "space/geometry/RoomShape.h"
#include <array>
#include <optional>
#include <cstdint>
#include <string>
#include <vector>

namespace space {

struct SourceDesc {
    Vec3 position{2.0, 2.0, 1.5};
    // Stage 2: omnidirectional. Directivity per band arrives with the source model in a later stage.
};

struct ReceiverDesc {
    std::string name = "mono";
    Vec3 position{4.0, 2.0, 1.5};
    // Stage 2: omnidirectional pressure microphone.
};

struct SimulationSettings {
    int imageSourceOrder = 3;      ///< specular reflections up to this order come from the image-source method
    int rayCount = 40000;          ///< rays for the late (diffuse) part
    double maxTimeS = 0.0;         ///< IR length; 0 = automatic from the Eyring estimate
    double receiverRadiusM = 0.0;  ///< ray-tracing detector radius; 0 = automatic
    double histogramBinS = 0.001;  ///< time resolution of the energy histogram
    std::uint64_t seed = 1;        ///< same seed -> identical IR
    int threads = 0;               ///< 0 = hardware concurrency
    bool waveModel = true;         ///< stage 5: room modes below the crossover (hybrid model); false = geometric only
    double crossoverHz = 0.0;      ///< wave/geometric crossover; 0 = automatic (twice the Schroeder frequency, 60..250 Hz)
    /**
     * Optional, not part of the scene (never saved): when it becomes true the simulation stops as soon as
     * possible and simulate() throws SimulationCancelled. Lets a plug-in drop a result nobody wants any more
     * (e.g. a full-quality run of a preset the user has already left).
     */
    const std::atomic<bool>* cancel = nullptr;
    bool cancelled() const { return cancel != nullptr && cancel->load(std::memory_order_relaxed); }
};

/**
 * A liquid filling the room from the floor up to depthM, with the medium of the scene (a gas, or vacuum)
 * above it (docs/medium-model.md, "Liquid layer"). Rectangular rooms only. The source and the listener can
 * each be above or below the surface; three physically different cases follow:
 *  - both in the liquid: a liquid room whose ceiling is the surface (pressure release, R ~ -1);
 *  - both in the gas: a gas room whose floor is the liquid surface (almost rigid, R ~ +1);
 *  - one on each side: the sound crosses the surface (refraction, transmission T(theta), critical angle).
 */
struct LiquidLayer {
    bool enabled = false;
    double depthM = 1.0;
    MediumState liquid = MediumState::ofLiquid(Liquid::Water); ///< type Liquid; its pressure is the scene's
};

/**
 * Complete, immutable description of the acoustic scene. This is the only input of the
 * simulation and the unit of preset/state storage. See docs/architecture.md.
 */
struct SceneDesc {
    std::string name = "untitled";
    double sampleRate = 48000.0;
    /**
     * room.size holds the bounding dimensions (length x, width y, total height z) and room.surfaces the
     * six material slots. For shapes other than the box (stage 6, `shape`), the slots are assigned to the
     * triangles of the room mesh by the direction of their inward normal: floor, ceiling (also vaults,
     * domes, soffits) and the four wall directions (space/geometry/RoomMesh.h).
     */
    ShoeboxRoom room;
    geometry::RoomShape shape;
    /**
     * Material of each surface (same order as ShoeboxRoom::surfaces). When set, it replaces the
     * explicit coefficients in room.surfaces: the simulation resolves it for the current medium
     * (absorption vs frequency and angle, scattering). When empty, room.surfaces is used as given.
     */
    std::array<std::optional<materials::MaterialDefinition>, 6> materials{};
    MediumState medium;
    SourceDesc source;
    std::vector<ReceiverDesc> receivers{ReceiverDesc{}};
    SimulationSettings simulation;
    /** CREATIVE mode values; ignored unless creative.enabled (PHYSICAL mode = exact physics). */
    CreativeSettings creative;
    LiquidLayer liquidLayer;
    /**
     * Internal (not saved): surfaces fixed by the simulation itself, applied after the materials are resolved
     * (the liquid surface of a LiquidLayer seen from one side).
     */
    std::array<std::optional<SurfaceMaterial>, 6> fixedSurfaces{};
};

/** Parse a scene from JSON text. Throws std::runtime_error with a readable message on errors. */
SceneDesc sceneFromJson(const std::string& jsonText);
/** Serialise a scene to JSON text (pretty-printed). */
std::string sceneToJson(const SceneDesc& scene);

} // namespace space
