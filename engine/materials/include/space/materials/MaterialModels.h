#pragma once
#include <complex>
#include <functional>
#include <vector>
#include "space/materials/Material.h"

/**
 * Physical models behind the material library. All functions are pure.
 *
 * Conventions: time dependence e^{+j w t}; impedances in Pa s/m; zeta = Z / (rho c) is the specific
 * (normalised) impedance relative to the medium in front of the surface. Surfaces are treated as
 * locally reacting (the impedance does not depend on the angle of incidence), which is the usual
 * assumption of room-acoustic simulation (Kuttruff, Room Acoustics, 6th ed., ch. 2).
 */
namespace space::materials::model {

/** Plane-wave energy absorption at incidence cos(theta) = u for a locally reacting surface. */
double absorptionAtAngle(std::complex<double> zeta, double u);

/**
 * Diffuse-field average (Paris formula): alpha = integral_0^1 alpha(u) 2u du, with u = cos(theta).
 * Evaluated with 48-point Gauss-Legendre quadrature (exact to < 1e-9 for the smooth integrands here).
 */
double parisAverage(const std::function<double(double)>& alphaOfCos);

/** Diffuse-field absorption of a real normalised impedance zeta: (8/zeta)[1 + 1/(1+zeta) - (2/zeta) ln(1+zeta)] (Kuttruff, Room Acoustics, ch. 2). */
double diffuseAbsorptionReal(double zeta);

/** The real impedance with the largest possible diffuse absorption (about 1.567, alpha about 0.951). */
double optimumRealImpedance();
double maximumDiffuseAbsorptionReal();

/**
 * Real normalised impedance zeta >= optimum whose diffuse absorption equals alpha.
 * The "stiff" branch is used: it describes massive walls and the decrease of absorption at grazing
 * incidence. alpha above the maximum is clamped to the optimum.
 */
double realImpedanceForDiffuseAbsorption(double alpha);

/**
 * Miki (1990) empirical model of a porous material, generalised to the medium in the pores:
 * characteristic impedance Zc and complex wavenumber kc. rho, c: medium; sigma: flow resistivity.
 * Miki's X = f / sigma is written as (rho / rho_air) f / sigma so that it reduces to the original
 * form in air (the Delany-Bazley family uses X = rho f / sigma). Valid for 0.01 < X < 1.
 */
struct PorousProps { std::complex<double> zc, kc; bool inRange = true; };
PorousProps mikiPorous(double frequencyHz, double flowResistivity, double rho, double c);

/**
 * Normal-incidence surface impedance (Pa s/m) of a layer stack on a rigid backing, by impedance
 * transfer: Z_in = Zc (Z_b + j Zc tan(k d)) / (Zc + j Z_b tan(k d)), starting from Z_b = infinity.
 */
std::complex<double> layeredSurfaceImpedance(const std::vector<Layer>& layers, double frequencyHz, double rho, double c,
                                             bool* allInRange = nullptr);

/** Diffuse-field scattering from rms roughness h (see ScatteringSpec). */
double roughnessScattering(double frequencyHz, double rmsRoughnessM, double speedOfSound, double minimum);

} // namespace space::materials::model
