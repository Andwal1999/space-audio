#pragma once
#include <array>
#include <string>

namespace space {

/**
 * Pure gases known to the engine. "Air" is a preset composition (dry air + humidity), not a pure gas;
 * see gas::dryAirComposition(). WaterVapour is added automatically from the humidity setting.
 */
enum class Gas : int {
    Air = 0, Helium, Hydrogen, Nitrogen, Oxygen, CarbonDioxide, Argon, Neon, Krypton, Xenon, WaterVapour
};
inline constexpr int kNumGases = 11;

/** Shape of the molecule: decides which internal degrees of freedom exist. */
enum class MoleculeShape { Monatomic, Linear, Nonlinear };

/**
 * Constant data of one pure gas, each with its source (see docs/medium-model.md).
 *  - Molar mass: IUPAC standard atomic weights.
 *  - Ideal-gas heat capacity: exact 5/2 R for noble gases; NASA 7-coefficient polynomials (200..1000 K)
 *    from the GRI-Mech 3.0 thermodynamic database for molecules.
 *  - Lennard-Jones parameters (viscosity-derived): Bird, Stewart & Lightfoot, "Transport Phenomena",
 *    2nd ed., Table E.1; water from the GRI-Mech 3.0 transport database.
 *  - Critical constants and acentric factor: Poling, Prausnitz & O'Connell, "The Properties of Gases and
 *    Liquids", 5th ed., Appendix A; He, H2, Ne use the Prausnitz quantum-corrected classical constants.
 *  - Rotational collision number at 298 K: N2 and H2 fitted to measured bulk viscosity
 *    (mu_b/mu = 0.73 for N2, Prangsma et al. 1973; ~30 for H2, Winter & Hill 1967; both quoted by
 *    Cramer, Phys. Fluids 24, 066102, 2012); O2, CO2, H2O from the GRI-Mech 3.0 transport database.
 */
struct GasData {
    const char* id;            ///< stable identifier used in scene files ("helium", ...)
    const char* englishName;
    double molarMass;          ///< kg/mol
    MoleculeShape shape;
    std::array<double, 5> nasaLow; ///< cp/R = a1 + a2 T + a3 T^2 + a4 T^3 + a5 T^4 (200..1000 K); all zero = monatomic
    double ljSigmaA;           ///< Lennard-Jones collision diameter, angstrom
    double ljEpsK;             ///< Lennard-Jones well depth / k_B, K
    double criticalT;          ///< K (classical value for quantum gases)
    double criticalP;          ///< Pa
    double acentric;
    bool quantum;              ///< apply Prausnitz quantum correction to critical constants
    double zRot298;            ///< rotational collision number at 298 K (0 for monatomic)
};

namespace gas {

const GasData& data(Gas g);
std::string id(Gas g);
bool fromId(const std::string& s, Gas& out);

/** Dry air composition (mole fractions) used when "Air" is part of a mixture: N2, O2, Ar, CO2 (ISO 2533 / US Std. Atm. 1976, CO2 raised to 400 ppm). */
struct Component { Gas gas; double fraction; };
inline constexpr std::array<Component, 4> dryAirComposition{{
    {Gas::Nitrogen, 0.780840}, {Gas::Oxygen, 0.209460}, {Gas::Argon, 0.009340}, {Gas::CarbonDioxide, 0.000400}}};

/** Ideal-gas molar isobaric heat capacity, J/(mol K). */
double cpMolar(Gas g, double T);

/** Effective critical temperature/pressure at temperature T (quantum-corrected for He, H2, Ne). */
void effectiveCritical(Gas g, double T, double& Tc, double& Pc, double& omega);

/** Second virial coefficient of a pure gas, m^3/mol (Tsonopoulos correlation). */
double secondVirial(Gas g, double T);
/** Cross second virial coefficient B_ij (Tsonopoulos with Prausnitz combining rules), m^3/mol. */
double crossVirial(Gas a, Gas b, double T);

/** Dilute-gas shear viscosity, Pa s (Chapman-Enskog, Lennard-Jones, Neufeld collision integral). */
double viscosity(Gas g, double T);
/** Dilute-gas thermal conductivity, W/(m K): exact Chapman-Enskog for monatomic, Chung et al. (1984) for molecules. */
double thermalConductivity(Gas g, double T);

/** Rotational collision number at T (Parker's temperature dependence, as in Kee et al. / Cantera). */
double rotationalCollisionNumber(Gas g, double T);

/** Saturation (vapour) pressure from the Lee-Kesler correlation, Pa; +infinity above the critical temperature. */
double saturationPressure(Gas g, double T);

} // namespace gas
} // namespace space
