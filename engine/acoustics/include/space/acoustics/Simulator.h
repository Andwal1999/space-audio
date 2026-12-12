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
    MediumProperties medium;
    double lengthS = 0;
    std::vector<ReceiverResult> receivers;
    RayTraceStats rayStats;
    double elapsedS = 0;
    std::vector<std::string> warnings;
};

/** Run the complete stage-2 simulation for a scene. Throws std::runtime_error on invalid scenes. */
SimulationResult simulate(const SceneDesc& scene);

} // namespace space
