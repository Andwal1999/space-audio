#pragma once
#include <stdexcept>
#include "space/acoustics/ImageSource.h"
#include "space/acoustics/ModalModel.h"
#include "space/acoustics/RayTracer.h"
#include "space/acoustics/Scene.h"
#include <memory>
#include <string>
#include <vector>

namespace space {

struct ReceiverResult {
    std::string name;
    std::vector<double> modal;      ///< wave model (room modes), low-passed at the crossover; empty without the wave model
    std::vector<double> early;      ///< image-source part (high-passed at the crossover when the wave model is on)
    std::vector<double> late;       ///< ray-traced, synthesised part (high-passed likewise)
    std::vector<double> ir;         ///< modal + early + late
    std::vector<Arrival> arrivals;
    EnergyHistogram histogram;
};

/** Thrown by simulate() when SimulationSettings::cancel was raised. */
struct SimulationCancelled : std::runtime_error {
    SimulationCancelled() : std::runtime_error("simulation cancelled") {}
};

struct SimulationResult {
    bool silent = false;            ///< true in vacuum: nothing propagates
    bool creativeActive = false;    ///< CREATIVE mode changed the result: it is not a physical prediction
    MediumProperties medium;
    ShoeboxRoom room;               ///< the room with materials resolved for this medium (use for Sabine/Eyring)
    double lengthS = 0;
    std::vector<ReceiverResult> receivers;
    RayTraceStats rayStats;
    double crossoverHz = 0;         ///< wave/geometric crossover used; 0 = geometric model only
    double maxModeHz = 0;           ///< highest mode frequency included in the mode sum
    std::vector<DampedMode> modes;  ///< modes used (with damping), sorted by frequency
    double elapsedS = 0;
    /** Wall-clock time of the stages (s), for diagnostics and the preset-switch benchmark. */
    struct StageTimes { double trace = 0, early = 0, late = 0, modal = 0, finish = 0; } stageTimes;
    std::vector<std::string> warnings;

    // Stage 6: room shape.
    std::shared_ptr<const geometry::RoomMesh> mesh; ///< room mesh used; null for the rectangular (shoebox) model
    double volume = 0;              ///< m^3, of the simulated shape
    double surfaceArea = 0;         ///< m^2
    bool modesApproximate = false;  ///< modes of an equivalent box (shapes other than the box)
};

/**
 * The room with every surface material resolved for the given medium. Surfaces without a material
 * keep their explicit coefficients. Notes about estimates are appended to 'notes' (once each).
 */
ShoeboxRoom resolveRoom(const SceneDesc& scene, const MediumProperties& medium, std::vector<std::string>* notes = nullptr);

/** Automatic impulse responses are between these lengths (seconds). */
inline constexpr double kMinIrLengthS = 0.3;
inline constexpr double kMaxIrLengthS = 15.0;
/** Above this many (mode, frequency) pairs below the crossover the wave model is skipped (diffuse field anyway). */
inline constexpr double kMaxModalPairs = 2e8;

/**
 * Upper bound of the decay time (T60, s) in band b for purely specular sound bouncing along one
 * room axis at normal incidence, the slowest-decaying path of a shoebox. Used to decide how long
 * to trace before the real decay is known.
 */
double axialDecayBoundT60(const ShoeboxRoom& room, const MediumProperties& medium, std::size_t band);

/**
 * Time (s) at which the backward-integrated (Schroeder) energy of the histogram has fallen by
 * levelDb (negative) in every band. -1 if some band does not get there within the histogram.
 * The energy after the end of the histogram (extrapolated from its decay, energyBeyondEnd) is
 * part of the total, so a histogram cut before the decay ends does not "reach" the level.
 */
double decayTimeToLevel(const EnergyHistogram& h, double levelDb);
/**
 * Causality of a rendered response: zero everything more than a few samples (the fractional-delay kernel)
 * before the first arrival at sample position firstArrival, with a short raised-cosine edge.
 */
void applyCausalWindow(std::vector<double>& v, double firstArrivalSample);
/** Energy in band b after the end of the histogram, from the decay of its last 40 % (0 if it cannot be estimated). */
double energyBeyondEnd(const EnergyHistogram& h, std::size_t band);
/** Longest decay time (T60, s) over the bands, from the decay rate at the end of the histogram; 0 if unknown. */
double tailDecayT60(const EnergyHistogram& h);

/** Run the complete stage-2 simulation for a scene. Throws std::runtime_error on invalid scenes. */
SimulationResult simulate(const SceneDesc& scene);

} // namespace space
