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
 *
 * Liquids (MediumProperties::liquid): air-measured tables do not describe a wall under a liquid
 * (they are dominated by pores, panel vibration and roughness at air impedance). The wall is an
 * elastic half-space with the properties of elasticProperties(): reflection by impedance mismatch,
 * critical angles and conversion into shear waves (SurfaceMaterial::HalfSpace). Scattering is kept.
 */
/**
 * Elastic properties of a wall material, used when the room is filled with a liquid (the wall is
 * then treated as an elastic half-space, SurfaceMaterial::HalfSpace). Values are typical literature
 * values for the material family (estimates; real materials vary by +-20 % or more).
 * Porous and soft materials (textiles, foams, mineral wool, carpets, audience, perforated boards)
 * fill with the liquid and become nearly transparent to sound: the wall behind them (concrete) reflects.
 */
struct ElasticWall {
    double density = 2300.0;      ///< kg/m^3
    double longitudinal = 3700.0; ///< longitudinal (compressional) wave speed, m/s
    double shear = 2200.0;        ///< shear wave speed, m/s
    bool saturatedPorous = false; ///< material soaked with the liquid: the backing wall is used
    const char* family = "concrete";
};
ElasticWall elasticProperties(const MaterialDefinition& def);

SurfaceMaterial resolve(const MaterialDefinition& def, const MediumProperties& medium, ResolvedInfo* info = nullptr);

} // namespace space::materials
