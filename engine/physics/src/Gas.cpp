#include "space/physics/Gas.h"
#include "space/core/Constants.h"
#include <cmath>
#include <limits>

namespace space {

namespace {
using MS = MoleculeShape;
constexpr std::array<double, 5> kMono{0, 0, 0, 0, 0};

// See GasData for sources. NASA coefficients, low-temperature range (200..1000 K); see Gas.h for sources.
const GasData kGases[kNumGases] = {
    // Air: pseudo-component data (only used for display; mixtures expand Air into its constituents).
    {"air", "Air", 0.0289647, MS::Linear, {3.5, 0, 0, 0, 0}, 3.617, 97.0, 132.5, 37.85e5, 0.035, false, 4.0},
    {"helium", "Helium", 0.004002602, MS::Monatomic, kMono, 2.576, 10.2, 10.47, 6.76e5, 0.0, true, 0.0},
    {"hydrogen", "Hydrogen", 0.00201588, MS::Linear,
     {2.34433112, 7.98052075e-03, -1.9478151e-05, 2.01572094e-08, -7.37611761e-12}, 2.915, 38.0, 43.6, 20.5e5, 0.0, true, 146.0},
    {"nitrogen", "Nitrogen", 0.0280134, MS::Linear,
     {3.53100528, -1.23660987e-04, -5.02999437e-07, 2.43530612e-09, -1.40881235e-12}, 3.667, 99.8, 126.2, 33.98e5, 0.037, false, 3.5},
    {"oxygen", "Oxygen", 0.0319988, MS::Linear,
     {3.78245636, -2.99673416e-03, 9.84730201e-06, -9.68129509e-09, 3.24372837e-12}, 3.433, 113.0, 154.58, 50.43e5, 0.022, false, 3.8},
    {"carbon_dioxide", "Carbon dioxide", 0.0440095, MS::Linear,
     {2.35677352, 8.98459677e-03, -7.12356269e-06, 2.45919022e-09, -1.43699548e-13}, 3.996, 190.0, 304.12, 73.74e5, 0.225, false, 2.1},
    {"argon", "Argon", 0.039948, MS::Monatomic, kMono, 3.432, 122.4, 150.86, 48.98e5, -0.002, false, 0.0},
    {"neon", "Neon", 0.0201797, MS::Monatomic, kMono, 2.789, 35.7, 45.5, 27.3e5, 0.0, true, 0.0},
    {"krypton", "Krypton", 0.083798, MS::Monatomic, kMono, 3.655, 178.9, 209.35, 55.02e5, -0.002, false, 0.0},
    {"xenon", "Xenon", 0.131293, MS::Monatomic, kMono, 4.047, 231.0, 289.74, 58.40e5, 0.008, false, 0.0},
    {"water_vapour", "Water vapour", 0.01801528, MS::Nonlinear,
     {4.19864056, -2.0364341e-03, 6.52040211e-06, -5.48797062e-09, 1.77197817e-12}, 2.605, 572.4, 647.14, 220.64e5, 0.344, false, 4.0},
};

constexpr double R = constants::R;

double omega22(double Ts) { // Neufeld, Janzen & Aziz (1972)
    return 1.16145 * std::pow(Ts, -0.14874) + 0.52487 * std::exp(-0.77320 * Ts) + 2.16178 * std::exp(-2.43787 * Ts);
}

double tsonopoulos(double T, double Tc, double Pc, double w) {
    const double Tr = T / Tc;
    const double f0 = 0.1445 - 0.330 / Tr - 0.1385 / (Tr * Tr) - 0.0121 / (Tr * Tr * Tr) - 0.000607 / std::pow(Tr, 8);
    const double f1 = 0.0637 + 0.331 / (Tr * Tr) - 0.423 / (Tr * Tr * Tr) - 0.008 / std::pow(Tr, 8);
    return R * Tc / Pc * (f0 + w * f1);
}

double parkerF(double T, double epsK) {
    const double x = epsK / T;
    const double pi = constants::pi;
    return 1.0 + 0.5 * std::pow(pi, 1.5) * std::sqrt(x) + (0.25 * pi * pi + 2.0) * x + std::pow(pi, 1.5) * std::pow(x, 1.5);
}
} // namespace

namespace gas {

const GasData& data(Gas g) { return kGases[static_cast<int>(g)]; }
std::string id(Gas g) { return data(g).id; }

bool fromId(const std::string& s, Gas& out) {
    for (int i = 0; i < kNumGases; ++i)
        if (s == kGases[i].id) { out = static_cast<Gas>(i); return true; }
    if (s == "co2") { out = Gas::CarbonDioxide; return true; }
    if (s == "water") { out = Gas::WaterVapour; return true; }
    return false;
}

double cpMolar(Gas g, double T) {
    const auto& d = data(g);
    if (d.shape == MS::Monatomic) return 2.5 * R;
    const auto& a = d.nasaLow;
    return R * (a[0] + T * (a[1] + T * (a[2] + T * (a[3] + T * a[4]))));
}

void effectiveCritical(Gas g, double T, double& Tc, double& Pc, double& omega) {
    const auto& d = data(g);
    Tc = d.criticalT; Pc = d.criticalP; omega = d.acentric;
    if (d.quantum) { // Prausnitz, Lichtenthaler & de Azevedo; M in g/mol
        const double M = d.molarMass * 1000.0;
        Tc = d.criticalT / (1.0 + 21.8 / (M * T));
        Pc = d.criticalP / (1.0 + 44.2 / (M * T));
        omega = 0.0;
    }
}

double secondVirial(Gas g, double T) {
    double Tc, Pc, w;
    effectiveCritical(g, T, Tc, Pc, w);
    return tsonopoulos(T, Tc, Pc, w);
}

double crossVirial(Gas a, Gas b, double T) {
    if (a == b) return secondVirial(a, T);
    double Ta, Pa, wa, Tb, Pb, wb;
    effectiveCritical(a, T, Ta, Pa, wa);
    effectiveCritical(b, T, Tb, Pb, wb);
    const double Za = 0.291 - 0.08 * wa, Zb = 0.291 - 0.08 * wb;
    const double Va = Za * R * Ta / Pa, Vb = Zb * R * Tb / Pb;
    const double Tij = std::sqrt(Ta * Tb);
    const double Vij = std::pow(0.5 * (std::cbrt(Va) + std::cbrt(Vb)), 3.0);
    const double Zij = 0.5 * (Za + Zb);
    const double Pij = Zij * R * Tij / Vij;
    return tsonopoulos(T, Tij, Pij, 0.5 * (wa + wb));
}

double viscosity(Gas g, double T) {
    const auto& d = data(g);
    const double M = d.molarMass * 1000.0; // g/mol
    return 2.6693e-6 * std::sqrt(M * T) / (d.ljSigmaA * d.ljSigmaA * omega22(T / d.ljEpsK));
}

double thermalConductivity(Gas g, double T) {
    const auto& d = data(g);
    const double mu = viscosity(g, T);
    const double cv = cpMolar(g, T) - R;
    if (d.shape == MS::Monatomic) return 3.75 * R / d.molarMass * mu;
    // Chung, Lee & Starling (1984), dilute gas: lambda M / (eta Cv) = 3.75 Psi / (Cv/R)
    double Tc, Pc, w;
    effectiveCritical(g, T, Tc, Pc, w);
    const double a = cv / R - 1.5;
    const double beta = 0.7862 - 0.7109 * w + 1.3168 * w * w;
    const double Z = 2.0 + 10.5 * (T / Tc) * (T / Tc);
    const double psi = 1.0 + a * (0.215 + 0.28288 * a - 1.061 * beta + 0.26665 * Z) / (0.6366 + beta * Z + 1.061 * a * beta);
    return 3.75 * psi * R / d.molarMass * mu;
}

double rotationalCollisionNumber(Gas g, double T) {
    const auto& d = data(g);
    if (d.zRot298 <= 0.0) return 0.0;
    return d.zRot298 * parkerF(298.0, d.ljEpsK) / parkerF(T, d.ljEpsK);
}

double saturationPressure(Gas g, double T) {
    double Tc, Pc, w;
    effectiveCritical(g, T, Tc, Pc, w);
    if (T >= Tc) return std::numeric_limits<double>::infinity();
    const double Tr = T / Tc;
    const double f0 = 5.92714 - 6.09648 / Tr - 1.28862 * std::log(Tr) + 0.169347 * std::pow(Tr, 6);
    const double f1 = 15.2518 - 15.6875 / Tr - 13.4721 * std::log(Tr) + 0.43577 * std::pow(Tr, 6);
    return Pc * std::exp(f0 + w * f1);
}

} // namespace gas
} // namespace space
