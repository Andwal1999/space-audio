#pragma once
#include "space/acoustics/ImageSource.h"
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
    long long lostRays = 0;   ///< mesh rooms: rays that slipped through the surface (numerical), should be ~0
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

/**
 * Same method in a room mesh (stage 6). Specular reflections use the smooth normal of curved faces.
 * A path is left out only when it is purely specular, of order <= excludeSpecularUpToOrder and touches
 * planar faces only: exactly the paths computeMeshImageSources renders. `scene.room.surfaces` are the
 * material slots of the mesh triangles.
 *
 * Purely specular paths of order <= excludeSpecularUpToOrder that touched a curved face (reflections from
 * vaults and domes, including their focusing) are coherent echoes, not diffuse sound. When curvedSpecular
 * is given they are returned there, per receiver, as discrete arrivals (detected energy summed in 0.25 ms
 * windows, at the energy-weighted mean time, amplitude = sqrt(energy)) instead of entering the histogram
 * that is rendered as noise.
 */
std::vector<EnergyHistogram> traceRaysMesh(const SceneDesc& scene, const geometry::RoomMesh& mesh,
                                           const MediumProperties& medium, double maxTimeS, double receiverRadiusM,
                                           int excludeSpecularUpToOrder, RayTraceStats* stats = nullptr,
                                           std::vector<std::vector<Arrival>>* curvedSpecular = nullptr);

/** Default detector radius for a given room volume and ray count. */
double automaticReceiverRadius(double volume, int rayCount);

} // namespace space
