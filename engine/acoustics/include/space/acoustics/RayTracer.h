#pragma once
#include "space/acoustics/Scene.h"
#include <vector>

namespace space {

/** Energy arriving at a receiver per time bin and band (same normalisation as Arrival::amplitude^2). */
struct EnergyHistogram {
    double binWidthS = 0.001;
    std::vector<BandArray> bins;
};

struct RayTraceStats {
    long long reflections = 0;
    long long detections = 0;
    double receiverRadiusM = 0;
};

/**
 * Stochastic ray tracing in a shoebox room with per-band absorption, scattering
 * (Lambert, importance-weighted per band) and air attenuation. Purely specular paths of
 * order <= excludeSpecularUpToOrder are not recorded: the image-source method renders them,
 * so the energy is never counted twice.
 */
std::vector<EnergyHistogram> traceRays(const SceneDesc& scene, const MediumProperties& medium,
                                       double maxTimeS, double receiverRadiusM, int excludeSpecularUpToOrder,
                                       RayTraceStats* stats = nullptr);

/** Default detector radius for a given room volume and ray count. */
double automaticReceiverRadius(double volume, int rayCount);

} // namespace space
