#pragma once
#include "space/materials/Material.h"
#include "space/physics/Medium.h"
#include "space/physics/ShoeboxRoom.h"
#include <string>
#include <vector>

namespace space::materials {

/** Medium in which literature absorption tables were measured: air, 20 C, 101.325 kPa, 50 % RH. */
MediumState referenceMedium();

/** Per-band documentation of a resolved material (for reports and the UI). */
struct ResolvedInfo {
    std::array<DataOrigin, kNumBands> absorptionOrigin{};
    std::array<DataOrigin, kNumBands> scatteringOrigin{};
    std::vector<std::string> notes;
};

/**
 * Turn a material definition into the acoustic data the simulation uses, for a given medium:
 * diffuse-field absorption, scattering and absorption as a function of the angle of incidence.
 *
 * Table materials: in each band an equivalent real wall impedance Z_w is fitted so that the
 * diffuse-field absorption in the reference medium equals the table value. In another medium the
 * same wall impedance is compared with that medium's rho c (zeta' = Z_w / (rho c)'), which changes
 * how much the wall absorbs and how this depends on the angle (estimate; locally reacting wall).
 * In the reference medium the diffuse-field absorption reproduces the table value exactly.
 *
 * Layer materials: computed directly from the porous-layer model for the medium.
 */
SurfaceMaterial resolve(const MaterialDefinition& def, const MediumProperties& medium, ResolvedInfo* info = nullptr);

} // namespace space::materials
