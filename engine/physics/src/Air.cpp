#include "space/physics/Air.h"
#include "space/core/Constants.h"
#include <cmath>

namespace space::air {

namespace {
constexpr double kRefPressure = 101325.0; // p_r
constexpr double kT0 = 293.15;            // reference temperature
constexpr double kT01 = 273.16;           // triple-point isotherm temperature
constexpr double kMolarMassDry = 0.0289647;   // kg/mol, dry air
constexpr double kMolarMassWater = 0.01801528;// kg/mol
// Molar isobaric heat capacities near room temperature, J/(mol K).
// Dry air: 29.12 (gamma = 1.400); water vapour: 33.58. Their temperature dependence
// over -20..50 C changes c by well below 0.1 % and is neglected here.
constexpr double kCpDry = 29.12;
constexpr double kCpWater = 33.58;
} // namespace

double molarConcentrationWaterPercent(double T, double pa, double rh) {
    const double C = -6.8346 * std::pow(kT01 / T, 1.261) + 4.6151;
    const double psatRatio = std::pow(10.0, C);         // p_sat / p_r
    return rh * psatRatio / (pa / kRefPressure);
}

double iso9613AttenuationDbPerM(double f, double T, double pa, double rh) {
    const double h = molarConcentrationWaterPercent(T, pa, rh);
    const double pr = pa / kRefPressure;
    const double tr = T / kT0;
    const double frO = pr * (24.0 + 4.04e4 * h * (0.02 + h) / (0.391 + h));
    const double frN = pr * std::pow(tr, -0.5) * (9.0 + 280.0 * h * std::exp(-4.170 * (std::pow(tr, -1.0 / 3.0) - 1.0)));
    const double f2 = f * f;
    const double classical = 1.84e-11 / pr * std::sqrt(tr);
    const double relax = std::pow(tr, -2.5) * (0.01275 * std::exp(-2239.1 / T) / (frO + f2 / frO)
                                             + 0.1068 * std::exp(-3352.0 / T) / (frN + f2 / frN));
    return 8.686 * f2 * (classical + relax);
}

static void mixture(double T, double pa, double rh, double& M, double& gamma) {
    const double x = molarConcentrationWaterPercent(T, pa, rh) / 100.0;
    M = (1.0 - x) * kMolarMassDry + x * kMolarMassWater;
    const double cp = (1.0 - x) * kCpDry + x * kCpWater;
    gamma = cp / (cp - constants::R);
}

double speedOfSound(double T, double pa, double rh) {
    double M, gamma;
    mixture(T, pa, rh, M, gamma);
    return std::sqrt(gamma * constants::R * T / M);
}

double density(double T, double pa, double rh) {
    double M, gamma;
    mixture(T, pa, rh, M, gamma);
    return pa * M / (constants::R * T);
}

} // namespace space::air
