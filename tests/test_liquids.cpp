// Liquid media (water, liquefied gases, acids): properties, absorption, wall reflection, free surface.
// Reference values: CoolProp 8.1.0 evaluated directly at (T, p) (not along the saturation line used by the
// engine's tables), UNESCO 1983 check values, Francois & Garrison (1982) formula, Brekhovskikh & Godin.
#include "space/physics/Medium.h"
#include "space/acoustics/Simulator.h"
#include "space/acoustics/Analysis.h"
#include "space/acoustics/ImageSource.h"
#include "space/acoustics/Modes.h"
#include "space/acoustics/Scene.h"
#include "space/materials/MaterialLibrary.h"
#include "space/materials/MaterialModels.h"
#include "space/materials/Resolve.h"
#include "catch_amalgamated.hpp"
#include <algorithm>
#include <cmath>

using namespace space;
using Catch::Approx;

namespace {
MediumState liquidAt(Liquid l, double tC, double pPa) {
    MediumState s = MediumState::ofLiquid(l);
    s.temperatureC = tC;
    s.pressurePa = pPa;
    return s;
}

bool hasNote(const MediumProperties& m, const std::string& key) {
    return std::find(m.noteKeys.begin(), m.noteKeys.end(), key) != m.noteKeys.end();
}

materials::MaterialDefinition mat(const char* id) {
    const auto* d = materials::MaterialLibrary::builtin().find(id);
    REQUIRE(d != nullptr);
    return *d;
}

SceneDesc liquidRoom(const MediumState& medium, const char* walls) {
    SceneDesc s;
    s.room.size = {10.0, 6.0, 3.0};
    for (int k = 0; k < 6; ++k) s.materials[static_cast<std::size_t>(k)] = mat(walls);
    s.medium = medium;
    s.source.position = {2.5, 3.0, 1.4};
    s.receivers = {ReceiverDesc{"L", {7.0, 3.6, 1.5}}};
    s.simulation.rayCount = 8000;
    s.simulation.imageSourceOrder = 2;
    return s;
}
} // namespace

TEST_CASE("Liquid properties match CoolProp off the table grid and in compressed liquid") {
    struct Ref { Liquid l; double T, p, c, rho; };
    const Ref refs[] = {
        {Liquid::Water, 298.150, 101325, 1496.7, 997.05},
        {Liquid::Water, 333.150, 1000000, 1552.6, 983.59},
        {Liquid::HeavyWater, 298.150, 101325, 1398.8, 1104.5},
        {Liquid::LiquidNitrogen, 75.000, 101325, 875.49, 816.73},
        {Liquid::LiquidNitrogen, 80.000, 500000, 827.73, 794.96},
        {Liquid::LiquidOxygen, 88.000, 101325, 922.44, 1152},
        {Liquid::LiquidArgon, 86.000, 101325, 847.42, 1403.4},
        {Liquid::LiquidHelium, 4.000, 101325, 194.06, 129.73},
        {Liquid::LiquidHydrogen, 19.000, 101325, 1157.2, 72.392},
        {Liquid::LiquefiedNaturalGas, 110.000, 101325, 1354.8, 424.79},
        {Liquid::LiquefiedPetroleumGas, 293.150, 1000000, 755.86, 500.52},
        {Liquid::LiquidCarbonDioxide, 223.150, 800000, 929.22, 1154.8},
        {Liquid::LiquidAmmonia, 233.150, 101325, 1777.8, 689.8},
    };
    for (const auto& r : refs) {
        const auto m = computeMedium(liquidAt(r.l, r.T - 273.15, r.p));
        INFO(liquid::id(r.l) << " " << r.T << " K " << r.p << " Pa: c=" << m.speedOfSound.value << " rho=" << m.density.value);
        REQUIRE(m.propagates);
        REQUIRE(m.liquid);
        REQUIRE(m.speedOfSound.value == Approx(r.c).epsilon(0.005));
        REQUIRE(m.density.value == Approx(r.rho).epsilon(0.003));
        REQUIRE_FALSE(hasNote(m, "liquid.temperature_clamped"));
        REQUIRE_FALSE(hasNote(m, "liquid.pressure_raised"));
    }
}

TEST_CASE("Sea water follows the UNESCO formulas") {
    // UNESCO technical paper 44 check value (EOS-80): rho(S=35, t=5 C, p=0) = 1027.67547 kg/m^3.
    REQUIRE(liquid::seawaterDensity(5.0, 35.0) == Approx(1027.67547).margin(1e-4));
    // Pure water at 4 C: density maximum ~999.975 kg/m^3.
    REQUIRE(liquid::seawaterDensity(4.0, 0.0) == Approx(999.975).margin(0.002));
    // Sound speed: Chen-Millero vs. the independent Mackenzie (1981) equation at S = 35, 20 C, surface: 1521.6 m/s.
    REQUIRE(liquid::seawaterSoundSpeed(20.0, 35.0) == Approx(1521.6).margin(0.3));
    // Pure water from Chen-Millero vs. IAPWS-95 (CoolProp table): within 0.5 m/s at 20 C.
    REQUIRE(liquid::seawaterSoundSpeed(20.0, 0.0) == Approx(computeMedium(liquidAt(Liquid::Water, 20.0, 101325)).speedOfSound.value).margin(0.5));
    REQUIRE(liquid::seawaterFreezingPointC(35.0) == Approx(-1.922).margin(0.002));

    // Francois-Garrison: the engine's absorption equals the published formula; ~1 dB/km at 10 kHz, 10 C, S 35, pH 8.
    auto st = liquidAt(Liquid::SeaWater, 10.0, 101325);
    const auto m = computeMedium(st);
    const auto fg = liquid::francoisGarrison(10.0, 35.0, 8.0, m.speedOfSound.value);
    for (double f : {100.0, 1000.0, 10000.0, 16000.0})
        REQUIRE(m.attenuationDbPerMAt(f) * 1000.0 == Approx(fg.dbPerKm(f / 1000.0)).epsilon(1e-9));
    REQUIRE(fg.dbPerKm(10.0) == Approx(0.96).margin(0.1));
    REQUIRE(fg.boricKHz == Approx(1.12).margin(0.05)); // boric-acid relaxation near 1 kHz
    // Fresh water: only the viscous term, ~100x less absorption at 1 kHz.
    REQUIRE(computeMedium(liquidAt(Liquid::Water, 10.0, 101325)).attenuationDbPerMAt(1000.0) < 0.02 * m.attenuationDbPerMAt(1000.0));
}

TEST_CASE("Every liquid propagates sound with plausible properties") {
    for (int i = 0; i < kNumLiquids; ++i) {
        const auto l = static_cast<Liquid>(i);
        const auto m = computeMedium(MediumState::ofLiquid(l));
        INFO(liquid::id(l));
        REQUIRE(m.propagates);
        REQUIRE(m.speedOfSound.value > 100.0);
        REQUIRE(m.speedOfSound.value < 2500.0);
        REQUIRE(m.density.value > 60.0);
        REQUIRE(m.density.value < 2000.0);
        for (std::size_t b = 0; b < kNumBands; ++b) {
            REQUIRE(std::isfinite(m.attenuationDbPerM[b]));
            REQUIRE(m.attenuationDbPerM[b] >= 0.0);
            REQUIRE(m.attenuationDbPerM[b] < 0.05); // liquids absorb little in the audio band
        }
        REQUIRE(hasNote(m, "liquid.walls"));
        Liquid back;
        REQUIRE(liquid::fromId(liquid::id(l), back));
        REQUIRE(back == l);
    }
}

TEST_CASE("Liquid range limits are reported, never hidden") {
    // Liquid nitrogen at -150 C does not exist: clamped to the top of the modelled range, with a note.
    auto m = computeMedium(liquidAt(Liquid::LiquidNitrogen, -150.0, 101325));
    REQUIRE(hasNote(m, "liquid.temperature_clamped"));
    REQUIRE(m.temperatureC == Approx(liquid::info(Liquid::LiquidNitrogen).maxTemperatureC));
    REQUIRE(m.speedOfSound.confidence == Confidence::OutOfRange);
    // LPG at 20 C and 1 atm would boil: a pressurised vessel at the vapour pressure (~836 kPa).
    m = computeMedium(liquidAt(Liquid::LiquefiedPetroleumGas, 20.0, 101325));
    REQUIRE(hasNote(m, "liquid.pressure_raised"));
    REQUIRE(m.pressurePa == Approx(836e3).epsilon(0.02));
    // Acids carry fixed data: estimated, with a note.
    m = computeMedium(MediumState::ofLiquid(Liquid::SulfuricAcid85));
    REQUIRE(hasNote(m, "liquid.fixed_data"));
    REQUIRE(m.speedOfSound.confidence == Confidence::Estimated);
    REQUIRE(m.characteristicImpedance.value == Approx(1470.0 * 1800.0));
}

TEST_CASE("Liquid-solid reflection: normal incidence, critical angles, fluid limit") {
    SurfaceMaterial::HalfSpace h;
    h.enabled = true;
    // Concrete (2300 kg/m^3, 3700 / 2200 m/s) under water (998 kg/m^3, 1482 m/s).
    h.densityRatio = 2300.0 / 998.0;
    h.longitudinalRatio = 3700.0 / 1482.0;
    h.shearRatio = 2200.0 / 1482.0;
    const double zr = h.densityRatio * h.longitudinalRatio;
    const double rn = (zr - 1.0) / (zr + 1.0);
    REQUIRE(SurfaceMaterial::halfSpaceAbsorption(h, 1.0) == Approx(1.0 - rn * rn).epsilon(1e-9));
    // Beyond the shear critical angle (sin = 1482/2200, cos = 0.739) everything is reflected.
    REQUIRE(SurfaceMaterial::halfSpaceAbsorption(h, 0.5) == Approx(0.0).margin(1e-12));
    // Between the two critical angles energy still leaves as shear waves.
    const double between = std::sqrt(1.0 - std::pow(0.5 * (1482.0 / 3700.0 + 1482.0 / 2200.0), 2));
    REQUIRE(SurfaceMaterial::halfSpaceAbsorption(h, between) > 0.01);
    REQUIRE(SurfaceMaterial::halfSpaceAbsorption(h, 0.0) == 0.0);

    // Fluid limit (no shear): Rayleigh's two-fluid formula at 20 degrees.
    SurfaceMaterial::HalfSpace f{true, 1.5, 0.8, 0.0};
    const double th = 20.0 * 3.14159265358979 / 180.0, u = std::cos(th);
    const double ct = std::sqrt(1.0 - std::pow(0.8 * std::sin(th), 2));
    const double r = (1.5 * 0.8 * u - ct) / (1.5 * 0.8 * u + ct); // impedance ratio rho2 c2 / (rho1 c1)
    REQUIRE(SurfaceMaterial::halfSpaceAbsorption(f, u) == Approx(1.0 - r * r).epsilon(1e-9));
}

TEST_CASE("Walls under a liquid reflect by impedance, not by air-measured tables") {
    const auto water = computeMedium(MediumState::ofLiquid(Liquid::Water));
    const auto concrete = materials::resolve(mat("concrete_smooth"), water);
    REQUIRE(concrete.halfSpace.enabled);
    // Water against concrete: much more absorbing than in air (0.01..0.05), still well below 1.
    REQUIRE(concrete.absorption[4] > 0.05);
    REQUIRE(concrete.absorption[4] < 0.4);
    const auto paris = materials::model::parisAverage([&](double u) { return concrete.absorptionAt(4, u); });
    REQUIRE(paris == Approx(concrete.absorption[4]).epsilon(1e-9));
    // Steel reflects better than concrete in water (higher impedance).
    REQUIRE(materials::resolve(mat("metal_smooth"), water).absorption[4] < concrete.absorption[4]);
    // Porous material soaks: the concrete behind it reflects.
    REQUIRE(materials::resolve(mat("foam_pu_50mm"), water).absorption[4] == Approx(concrete.absorption[4]));
    // Liquid helium (rho c ~ 25 krayl) against concrete: nearly total reflection.
    const auto he = computeMedium(MediumState::ofLiquid(Liquid::LiquidHelium));
    REQUIRE(materials::resolve(mat("concrete_smooth"), he).absorption[4] < 0.002);
    // Air is unchanged (no half-space model).
    REQUIRE_FALSE(materials::resolve(mat("concrete_smooth"), computeMedium(MediumState{})).halfSpace.enabled);
}

TEST_CASE("Free surface: inverted reflections and quarter-wave modes") {
    auto st = MediumState::ofLiquid(Liquid::Water);
    st.freeSurface = true;
    auto scene = liquidRoom(st, "concrete_smooth");
    const auto medium = computeMedium(st);
    const auto room = resolveRoom(scene, medium);
    REQUIRE(room.surfaces[5].reflectionSign == -1.0);
    REQUIRE(room.surfaces[5].absorption[4] < 0.01);
    // First-order ceiling reflection is negative, floor reflection positive.
    const auto arr = computeImageSources(room, medium, scene.source.position, scene.receivers[0].position, 1);
    bool sawCeiling = false, sawFloor = false;
    for (const auto& a : arr) {
        if (a.order != 1) continue;
        if (a.imagePosition.z > room.size.z) { sawCeiling = true; REQUIRE(a.amplitude[4] < 0.0); }
        if (a.imagePosition.z < 0.0) { sawFloor = true; REQUIRE(a.amplitude[4] > 0.0); }
    }
    REQUIRE(sawCeiling);
    REQUIRE(sawFloor);
    // Lowest vertical mode: quarter wave, f = c / (4 Lz).
    const auto modes = shoeboxModes(room, medium.speedOfSound.value, 400.0);
    REQUIRE(!modes.empty());
    REQUIRE(modes.front().zHalf);
    const double fz = medium.speedOfSound.value / (4.0 * room.size.z);
    REQUIRE(std::any_of(modes.begin(), modes.end(), [&](const RoomMode& m) {
        return m.nx == 0 && m.ny == 0 && m.nz == 0 && std::abs(m.frequencyHz - fz) < 1e-9; }));
}

TEST_CASE("Simulation in every liquid: faster sound, sensible decay") {
    const auto air = simulate(liquidRoom(MediumState{}, "concrete_smooth"));
    const auto da = analyseDecay(air.receivers[0].ir, 48000.0);
    for (int i = 0; i < kNumLiquids; ++i) {
        const auto l = static_cast<Liquid>(i);
        INFO(liquid::id(l));
        auto scene = liquidRoom(MediumState::ofLiquid(l), "concrete_smooth");
        const auto r = simulate(scene);
        REQUIRE_FALSE(r.silent);
        const auto& ir = r.receivers[0].ir;
        double sum = 0.0;
        for (double v : ir) { REQUIRE(std::isfinite(v)); sum += v * v; }
        REQUIRE(sum > 0.0);
        // Direct sound arrives at d / c of the liquid.
        const double d = (scene.source.position - scene.receivers[0].position).length();
        REQUIRE(r.receivers[0].arrivals.front().timeS == Approx(d / r.medium.speedOfSound.value).epsilon(1e-9));
        const auto dl = analyseDecay(ir, 48000.0);
        // Water-like liquids (rho c > 1.3 Mrayl) lose more energy into the concrete than air does: shorter decay.
        // (Light liquids, e.g. liquid nitrogen at 0.7 Mrayl, can ring longer than air: total reflection over a wide
        // range of angles.)
        if (r.medium.characteristicImpedance.value > 1.3e6) REQUIRE(dl[4].t30S < da[4].t30S);
        REQUIRE(dl[4].t30S > 0.0);
    }
}

TEST_CASE("Liquid scenes round-trip through JSON") {
    auto s = liquidRoom(MediumState::ofLiquid(Liquid::SeaWater), "concrete_smooth");
    s.medium.salinityPsu = 20.0;
    s.medium.pH = 7.9;
    s.medium.freeSurface = true;
    s.medium.temperatureC = 8.0;
    const auto back = sceneFromJson(sceneToJson(s));
    REQUIRE(back.medium.type == MediumType::Liquid);
    REQUIRE(back.medium.liquid == Liquid::SeaWater);
    REQUIRE(back.medium.salinityPsu == 20.0);
    REQUIRE(back.medium.pH == 7.9);
    REQUIRE(back.medium.freeSurface);
    REQUIRE(back.medium.temperatureC == 8.0);
    const auto j = sceneFromJson(R"({"room": {"type": "shoebox", "dimensions": [8, 6, 3]}, "medium": {"type": "liquid_nitrogen"}})");
    REQUIRE(j.medium.type == MediumType::Liquid);
    REQUIRE(j.medium.temperatureC == Approx(-195.795).margin(0.01));
    REQUIRE_THROWS(sceneFromJson(R"({"room": {"type": "shoebox", "dimensions": [8, 6, 3]}, "medium": {"liquid": "mercury"}})"));
}
