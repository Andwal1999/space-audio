#pragma once
#include "space/acoustics/ImageSource.h"
#include "space/acoustics/Modes.h"
#include "space/acoustics/RayTracer.h"
#include "space/acoustics/Scene.h"
#include <string>
#include <vector>

namespace space {

struct ReceiverResult {
    std::string name;
    std::vector<double> early;      ///< image-source part
    std::vector<double> late;       ///< ray-traced, synthesised part
    std::vector<double> ir;         ///< early + late
    std::vector<Arrival> arrivals;
    EnergyHistogram histogram;
};

struct SimulationResult {
    bool silent = false;            ///< true in vacuum: nothing propagates
    bool creativeActive = false;    ///< CREATIVE mode changed the result: it is not a physical prediction
    MediumProperties medium;
    ShoeboxRoom room;               ///< the room with materials resolved for this medium (use for Sabine/Eyring)
    double lengthS = 0;
    std::vector<ReceiverResult> receivers;
    RayTraceStats rayStats;
    double elapsedS = 0;
    std::vector<std::string> warnings;
};

/**
 * The room with every surface material resolved for the given medium. Surfaces without a material
 * keep their explicit coefficients. Notes about estimates are appended to 'notes' (once each).
 */
ShoeboxRoom resolveRoom(const SceneDesc& scene, const MediumProperties& medium, std::vector<std::string>* notes = nullptr);

/** Automatic impulse responses are between these lengths (seconds). */
inline constexpr double kMinIrLengthS = 0.3;
inline constexpr double kMaxIrLengthS = 15.0;

/**
 * Upper bound of the decay time (T60, s) in band b for purely specular sound bouncing along one
 * room axis at normal incidence, the slowest-decaying path of a shoebox. Used to decide how long
 * to trace before the real decay is known.
 */
double axialDecayBoundT60(const ShoeboxRoom& room, const MediumProperties& medium, std::size_t band);

/**
 * Time (s) at which the backward-integrated (Schroeder) energy of the histogram has fallen by
 * levelDb (negative) in every band. -1 if some band does not get there within the histogram.
 */
double decayTimeToLevel(const EnergyHistogram& h, double levelDb);

/** Run the complete stage-2 simulation for a scene. Throws std::runtime_error on invalid scenes. */
SimulationResult simulate(const SceneDesc& scene);

} // namespace space
