// Gas and mixture model tests. Reference values: CoolProp 8.1.0 (reference equations of state and
// transport correlations, REFPROP-class accuracy), generated with tools/reference/coolprop_reference.py.
#include "space/physics/Gas.h"
#include "space/physics/Medium.h"
#include "space/physics/Air.h"
#include "space/core/Constants.h"
#include "catch_amalgamated.hpp"
#include <cmath>

using namespace space;
using Catch::Approx;

namespace {
struct Ref { Gas gas; double T, p, c, rho, mu, kappa; }; // -1 = not available in CoolProp
const Ref kRefs[] = {
    {Gas::Helium, 253.15, 101325, 936.6866, 0.192573, 1.7753e-05, 0.13873},
    {Gas::Helium, 293.15, 101325, 1007.8907, 0.166311, 1.9618e-05, 0.1535},
    {Gas::Helium, 323.15, 101325, 1058.1546, 0.150879, 2.0971e-05, 0.1642},
    {Gas::Helium, 293.15, 200000, 1008.3387, 0.328115, 1.9621e-05, 0.15358},
    {Gas::Helium, 293.15, 10000, 1007.4760, 0.0164209, 1.9614e-05, 0.15343},
    {Gas::Hydrogen, 253.15, 101325, 1216.2278, 0.0969813, 7.9474e-06, 0.1631},
    {Gas::Hydrogen, 293.15, 101325, 1304.6694, 0.0837522, 8.7968e-06, 0.18339},
    {Gas::Hydrogen, 323.15, 101325, 1367.9454, 0.0759796, 9.4102e-06, 0.19758},
    {Gas::Hydrogen, 293.15, 200000, 1305.5096, 0.165217, 8.7974e-06, 0.18352},
    {Gas::Hydrogen, 293.15, 10000, 1303.8919, 0.00827017, 8.7962e-06, 0.18326},
    {Gas::Nitrogen, 253.15, 101325, 324.3628, 1.34956, 1.5617e-05, 0.022554},
    {Gas::Nitrogen, 293.15, 101325, 349.1044, 1.16483, 1.7533e-05, 0.025487},
    {Gas::Nitrogen, 323.15, 101325, 366.5223, 1.05645, 1.8892e-05, 0.027582},
    {Gas::Nitrogen, 293.15, 200000, 349.2461, 2.29973, 1.7548e-05, 0.025529},
    {Gas::Nitrogen, 293.15, 10000, 348.9754, 0.114935, 1.752e-05, 0.025449},
    {Gas::Oxygen, 253.15, 101325, 303.1368, 1.54248, 1.7982e-05, 0.022723},
    {Gas::Oxygen, 293.15, 101325, 325.9963, 1.33118, 2.0273e-05, 0.025946},
    {Gas::Oxygen, 323.15, 101325, 341.9502, 1.20725, 2.1911e-05, 0.028287},
    {Gas::Oxygen, 293.15, 200000, 325.9986, 2.62935, 2.0294e-05, 0.025992},
    {Gas::Oxygen, 293.15, 10000, 325.9953, 0.131294, 2.0253e-05, 0.025904},
    {Gas::CarbonDioxide, 253.15, 101325, 249.2133, 2.13714, 1.2735e-05, 0.013279},
    {Gas::CarbonDioxide, 293.15, 101325, 266.5555, 1.83934, 1.4675e-05, 0.016251},
    {Gas::CarbonDioxide, 323.15, 101325, 278.6833, 1.66611, 1.6104e-05, 0.01857},
    {Gas::CarbonDioxide, 293.15, 200000, 265.7576, 3.6498, 1.4684e-05, 0.016307},
    {Gas::CarbonDioxide, 293.15, 10000, 267.2891, 0.180655, 1.4667e-05, 0.0162},
    {Gas::Argon, 253.15, 101325, 296.3327, 1.92555, 1.9693e-05, 0.015444},
    {Gas::Argon, 293.15, 101325, 318.9591, 1.66182, 2.2307e-05, 0.017496},
    {Gas::Argon, 323.15, 101325, 334.9138, 1.50713, 2.4183e-05, 0.018969},
    {Gas::Argon, 293.15, 200000, 319.0283, 3.28237, 2.2324e-05, 0.017529},
    {Gas::Argon, 293.15, 10000, 318.8962, 0.163907, 2.2291e-05, 0.017466},
    {Gas::Neon, 253.15, 101325, 417.2073, 0.970927, -1, -1},
    {Gas::Neon, 293.15, 101325, 448.9294, 0.838467, -1, -1},
    {Gas::Neon, 323.15, 101325, 471.3200, 0.760645, -1, -1},
    {Gas::Neon, 293.15, 200000, 449.1725, 1.65424, -1, -1},
    {Gas::Neon, 293.15, 10000, 448.7044, 0.0827857, -1, -1},
    {Gas::Krypton, 253.15, 101325, 204.3778, 4.04814, 2.1778e-05, -1},
    {Gas::Krypton, 293.15, 101325, 220.0722, 3.49123, 2.4952e-05, -1},
    {Gas::Krypton, 323.15, 101325, 231.1237, 3.16516, 2.725e-05, -1},
    {Gas::Krypton, 293.15, 200000, 219.9728, 6.90594, 2.4985e-05, -1},
    {Gas::Krypton, 293.15, 10000, 220.1656, 0.343877, 2.4921e-05, -1},
    {Gas::Xenon, 253.15, 101325, 162.8084, 6.37494, 1.9804e-05, 0.0047029},
    {Gas::Xenon, 293.15, 101325, 175.5009, 5.48851, 2.2798e-05, 0.0054124},
    {Gas::Xenon, 323.15, 101325, 184.4025, 4.97198, 2.5012e-05, 0.0059375},
    {Gas::Xenon, 293.15, 200000, 175.1097, 10.8933, 2.2889e-05, 0.0054466},
    {Gas::Xenon, 293.15, 10000, 175.8607, 0.538957, 2.2678e-05, 0.0053813},
};

MediumProperties dryGas(Gas g, double T, double p) {
    auto s = MediumState::pure(g);
    s.temperatureC = T - constants::kelvinOffset;
    s.pressurePa = p;
    s.relativeHumidityPercent = 0.0;
    return computeMedium(s);
}

MediumProperties dryMix(std::vector<GasFraction> comp, double T = 293.15, double p = 101325.0) {
    MediumState s;
    s.type = MediumType::Mixture;
    s.composition = std::move(comp);
    s.temperatureC = T - constants::kelvinOffset;
    s.pressurePa = p;
    s.relativeHumidityPercent = 0.0;
    return computeMedium(s);
}

double bulkViscosity(const MediumProperties& m, const std::string& process) {
    // mu_b = rho c^2 * eps * tau for a single relaxation (low-frequency limit)
    for (const auto& r : m.relaxations)
        if (r.name == process)
            return m.density.value * m.speedOfSound.value * m.speedOfSound.value * r.strength / (2 * constants::pi * r.frequencyHz);
    return -1.0;
}
} // namespace

TEST_CASE("Pure gases: speed of sound and density match reference equations of state") {
    for (const auto& r : kRefs) {
        const auto m = dryGas(r.gas, r.T, r.p);
        INFO(gas::id(r.gas) << " T=" << r.T << " p=" << r.p << " c=" << m.speedOfSound.value << " rho=" << m.density.value);
        REQUIRE(m.propagates);
        REQUIRE(m.speedOfSound.value == Approx(r.c).epsilon(0.001));   // 0.1 %
        REQUIRE(m.density.value == Approx(r.rho).epsilon(0.002));      // 0.2 %
        REQUIRE(m.speedOfSound.confidence == Confidence::Analytic);
    }
}

TEST_CASE("Pure gases: transport properties within the stated accuracy of the model") {
    for (const auto& r : kRefs) {
        const auto m = dryGas(r.gas, r.T, r.p);
        INFO(gas::id(r.gas) << " T=" << r.T << " mu=" << m.viscosity.value << " kappa=" << m.thermalConductivity.value);
        if (r.mu > 0) REQUIRE(m.viscosity.value == Approx(r.mu).epsilon(0.03));
        if (r.kappa > 0) REQUIRE(m.thermalConductivity.value == Approx(r.kappa).epsilon(0.05));
        REQUIRE(m.viscosity.confidence == Confidence::Estimated);
    }
    // Gaps in CoolProp: neon viscosity 31.1 uPa s at 20 C (Kestin et al. 1972),
    // krypton thermal conductivity 9.4 mW/(m K) at 300 K (Lemmon & Jacobsen 2004 / NIST).
    REQUIRE(dryGas(Gas::Neon, 293.15, 101325).viscosity.value == Approx(31.1e-6).epsilon(0.03));
    REQUIRE(dryGas(Gas::Krypton, 300.0, 101325).thermalConductivity.value == Approx(9.4e-3).epsilon(0.05));
}

TEST_CASE("Gas mixtures: speed of sound and density match reference mixture models") {
    struct MixRef { std::vector<GasFraction> comp; double c, rho; };
    const MixRef refs[] = {
        {{{Gas::Helium, 0.5}, {Gas::Nitrogen, 0.5}}, 478.1739, 0.665140},
        {{{Gas::CarbonDioxide, 0.3}, {Gas::Nitrogen, 0.7}}, 317.6485, 1.365924},
        {{{Gas::Argon, 0.8}, {Gas::Helium, 0.2}}, 352.2265, 1.362419},
    };
    for (const auto& r : refs) {
        const auto m = dryMix(r.comp);
        REQUIRE(m.speedOfSound.value == Approx(r.c).epsilon(0.001));
        REQUIRE(m.density.value == Approx(r.rho).epsilon(0.002));
    }
    // Fractions are normalised: 2 + 2 is the same as 0.5 + 0.5.
    REQUIRE(dryMix({{Gas::Helium, 2.0}, {Gas::Nitrogen, 2.0}}).speedOfSound.value == Approx(478.1739).epsilon(0.001));
}

TEST_CASE("Air keeps the ISO 9613-1 model, also as a 100 % mixture component") {
    MediumState air; // defaults: Air, 20 C, 50 %
    const auto a = computeMedium(air);
    MediumState mix = air;
    mix.type = MediumType::Mixture;
    mix.composition = {{Gas::Air, 1.0}};
    const auto b = computeMedium(mix);
    for (std::size_t k = 0; k < kNumBands; ++k) {
        REQUIRE(a.attenuationDbPerM[k] == Approx(air::iso9613AttenuationDbPerM(bandCentreHz(k), 293.15, 101325.0, 50.0)));
        REQUIRE(b.attenuationDbPerM[k] == Approx(a.attenuationDbPerM[k]));
    }
    REQUIRE(a.attenuationConfidence[4] == Confidence::Standard);
    // Dry air at 20 C: 343.2 m/s (reference value), and the gas model agrees with the ideal-gas air formula.
    air.relativeHumidityPercent = 0.0;
    REQUIRE(computeMedium(air).speedOfSound.value == Approx(343.2).margin(0.3));
}

TEST_CASE("The generic absorption model reproduces ISO 9613-1 for air") {
    // Independent check of the physical model: applied to air it must land near the standard.
    for (double rh : {20.0, 50.0, 80.0}) {
        MediumState s;
        s.relativeHumidityPercent = rh;
        const auto iso = computeMedium(s);
        const auto gen = computeMedium(s, AbsorptionModel::Generic);
        for (std::size_t b = 1; b <= 7; ++b) { // 125 Hz .. 8 kHz
            INFO("RH " << rh << " band " << kBandNames[b] << " ISO " << iso.attenuationDbPerM[b] << " generic " << gen.attenuationDbPerM[b]);
            REQUIRE(gen.attenuationDbPerM[b] == Approx(iso.attenuationDbPerM[b]).epsilon(0.15));
        }
    }
}

TEST_CASE("Monatomic gases: classical absorption equals the Stokes-Kirchhoff formula") {
    // Argon, 20 C, 1 atm, with reference mu and kappa: alpha/f^2 = 2 pi^2 / (rho c^3) (4/3 mu + (gamma-1) kappa / cp)
    const double rho = 1.66182, c = 318.959, mu = 22.307e-6, kappa = 17.496e-3, cp = 2.5 * constants::R / 0.039948;
    const double ref = 2 * constants::pi * constants::pi / (rho * c * c * c) * (4.0 / 3.0 * mu + (2.0 / 3.0) * kappa / cp);
    const auto m = dryGas(Gas::Argon, 293.15, 101325);
    REQUIRE(m.relaxations.empty());
    REQUIRE(m.attenuationDbPerMAt(10000.0) / 8.685889638 / 1e8 == Approx(ref).epsilon(0.03));
    // Classical absorption scales as 1/p.
    const auto low = dryGas(Gas::Argon, 293.15, 10132.5);
    REQUIRE(low.attenuationDbPerMAt(1000.0) == Approx(10.0 * m.attenuationDbPerMAt(1000.0)).epsilon(0.01));
}

TEST_CASE("Bulk viscosity from relaxation matches measured values") {
    // Cramer, Phys. Fluids 24 (2012) 066102, Table/discussion: N2 mu_b/mu = 0.73 (293 K), H2 ~30 (295 K),
    // CO2 mu_b = 5845e-5 Pa s at 300 K (vibrational).
    const auto n2 = dryGas(Gas::Nitrogen, 293.15, 101325);
    REQUIRE(bulkViscosity(n2, "Nitrogen rotation") / n2.viscosity.value == Approx(0.73).epsilon(0.1));
    const auto h2 = dryGas(Gas::Hydrogen, 295.0, 101325);
    REQUIRE(bulkViscosity(h2, "Hydrogen rotation") / h2.viscosity.value == Approx(30.0).epsilon(0.15));
    const auto co2 = dryGas(Gas::CarbonDioxide, 300.0, 101325);
    REQUIRE(bulkViscosity(co2, "Carbon dioxide vibration") == Approx(5845e-5).epsilon(0.15));
}

TEST_CASE("CO2 relaxation: ~30 kHz dry, moved to MHz by water vapour, scales with pressure") {
    const auto dry = dryGas(Gas::CarbonDioxide, 293.15, 101325);
    double f = 0;
    for (const auto& r : dry.relaxations) if (r.name == "Carbon dioxide vibration") f = r.frequencyHz;
    REQUIRE(f == Approx(30e3).epsilon(0.01));
    // Dry CO2 is strongly absorbing at mid frequencies; strength ~0.085 (gamma 1.29 -> 1.40)
    REQUIRE(dry.attenuationDbPerMAt(1000.0) > 0.15);
    REQUIRE(dry.attenuationDbPerMAt(1000.0) < 0.5);

    auto s = MediumState::pure(Gas::CarbonDioxide);
    s.relativeHumidityPercent = 43.0; // ~1 % water vapour at 20 C
    const auto wet = computeMedium(s);
    double fw = 0;
    for (const auto& r : wet.relaxations) if (r.name == "Carbon dioxide vibration") fw = r.frequencyHz;
    REQUIRE(fw > 1.5e6);
    REQUIRE(wet.attenuationDbPerMAt(1000.0) < 0.1 * dry.attenuationDbPerMAt(1000.0));

    const auto low = dryGas(Gas::CarbonDioxide, 293.15, 10132.5);
    for (const auto& r : low.relaxations) if (r.name == "Carbon dioxide vibration") REQUIRE(r.frequencyHz == Approx(3e3).epsilon(0.01));
}

TEST_CASE("Gas changes the speed of sound and therefore every arrival time") {
    const double cAir = dryGas(Gas::Nitrogen, 293.15, 101325).speedOfSound.value;
    REQUIRE(dryGas(Gas::Helium, 293.15, 101325).speedOfSound.value > 2.8 * cAir);
    REQUIRE(dryGas(Gas::Hydrogen, 293.15, 101325).speedOfSound.value > 3.7 * cAir);
    REQUIRE(dryGas(Gas::Xenon, 293.15, 101325).speedOfSound.value < 0.6 * cAir);
    // Impedance rho c differs strongly between gases (wall interaction depends on it).
    REQUIRE(dryGas(Gas::Helium, 293.15, 101325).characteristicImpedance.value < 0.5 * dryGas(Gas::Nitrogen, 293.15, 101325).characteristicImpedance.value);
}

TEST_CASE("Humidity adds water vapour to every gas") {
    auto s = MediumState::pure(Gas::Helium);
    s.relativeHumidityPercent = 0.0;
    const auto dry = computeMedium(s);
    s.relativeHumidityPercent = 100.0;
    const auto wet = computeMedium(s);
    REQUIRE(wet.composition.back().gas == Gas::WaterVapour);
    REQUIRE(wet.composition.back().fraction == Approx(waterSaturationPressure(293.15) / 101325.0));
    REQUIRE(wet.speedOfSound.value < dry.speedOfSound.value); // heavier water molecules slow helium down
}

TEST_CASE("Condensation and invalid states are labelled, not hidden") {
    // CO2 at -60 C, 600 kPa is below its saturation line (~0.41 MPa): it would liquefy.
    const auto co2 = dryGas(Gas::CarbonDioxide, 213.15, 600e3);
    REQUIRE(co2.speedOfSound.confidence == Confidence::OutOfRange);
    REQUIRE(co2.attenuationConfidence[4] == Confidence::OutOfRange);
    bool found = false;
    for (const auto& k : co2.noteKeys) found |= (k == "medium.condensation");
    REQUIRE(found);
    MediumState bad = MediumState::pure(Gas::Helium);
    bad.composition = {{Gas::Helium, 0.0}};
    REQUIRE_FALSE(computeMedium(bad).propagates);
}
