#pragma once
#include "space/core/Bands.h"
#include "space/core/Confidence.h"
#include <array>
#include <string>
#include <vector>

namespace space::materials {

/**
 * Where a band value comes from. Shown to the user next to every material, so that literature
 * data, model results and our own estimates are never presented the same way.
 */
enum class DataOrigin {
    Literature,    ///< taken from a published table (source given in MaterialDefinition::absorptionSource)
    Extrapolated,  ///< band outside the published table, copied from the nearest published band
    Model,         ///< computed from a physical model (e.g. porous layers)
    Estimate       ///< our estimate (documented in the description); treat with care
};

std::string_view toString(DataOrigin o);

/** One layer of a layered absorber, from the room side towards the rigid wall. */
struct Layer {
    enum class Type {
        Porous,  ///< homogeneous porous absorber, Miki (1990) model; flowResistivity in Pa s/m^2
        Gas      ///< cavity filled with the room's medium (e.g. an air gap)
    };
    Type type = Type::Porous;
    double thicknessM = 0.05;
    double flowResistivity = 10000.0; ///< Pa s/m^2 (= N s/m^4), porous layers only
};

/**
 * How the absorption of a material is specified.
 *  - Table: random-incidence (diffuse-field) absorption coefficients from literature, given for the
 *    reference medium (air at 20 C, 101.325 kPa). The engine derives angle and medium dependence
 *    with an equivalent real surface impedance (see MaterialModels.h).
 *  - Layers: a stack of porous layers / gas gaps on a rigid backing. The engine computes the complex
 *    surface impedance for the actual medium, then the angle-dependent and diffuse-field absorption.
 */
struct AbsorptionSpec {
    enum class Kind { Table, Layers };
    Kind kind = Kind::Table;
    BandArray table = filledBands(0.05);
    std::array<DataOrigin, kNumBands> tableOrigin{};
    std::vector<Layer> layers;
};

/**
 * Scattering (ISO 17497-1: fraction of reflected energy that is not specular).
 *  - Table: published coefficients.
 *  - Roughness: estimated from an rms surface roughness h with the Kirchhoff/Beckmann specular
 *    factor exp(-(2 k h cos(theta))^2), averaged over diffuse incidence, plus a floor sMin for
 *    edge diffraction of finite surfaces. k depends on the medium's speed of sound.
 */
struct ScatteringSpec {
    enum class Kind { Table, Roughness };
    Kind kind = Kind::Roughness;
    BandArray table = filledBands(0.1);
    std::array<DataOrigin, kNumBands> tableOrigin{};
    double rmsRoughnessM = 0.001;
    double minimum = 0.05;
};

/** A material as stored in a library: identity, documentation and the physical specification. */
struct MaterialDefinition {
    std::string id;            ///< stable identifier, ASCII, used in scene files and presets
    std::string category;      ///< Polish category name (UTF-8)
    std::string namePl;        ///< Polish display name (UTF-8)
    std::string nameEn;        ///< English name (technical documentation)
    std::string descriptionPl; ///< Polish description (UTF-8)
    std::string absorptionSource;
    std::string scatteringSource;
    bool userDefined = false;
    AbsorptionSpec absorption;
    ScatteringSpec scattering;
};

} // namespace space::materials
