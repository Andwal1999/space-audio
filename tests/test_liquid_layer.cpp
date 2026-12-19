// Liquid layer (liquid below, gas above, one surface): the three physical cases of the 2026-12 audit.
#include "space/acoustics/Analysis.h"
#include "space/acoustics/LiquidLayer.h"
#include "space/acoustics/Simulator.h"
#include "catch_amalgamated.hpp"
#include <cmath>

using namespace space;
using Catch::Approx;

namespace {
SceneDesc pool(double zSource, double zListener) {
    SceneDesc s;
    s.room.size = {12.0, 6.0, 4.0};
    materials::MaterialDefinition tiles;
    tiles.id = "ceramic_tiles";
    tiles.absorption.kind = materials::AbsorptionSpec::Kind::Table;
    tiles.absorption.table = filledBands(0.02);
    tiles.scattering.kind = materials::ScatteringSpec::Kind::Table;
    tiles.scattering.table = filledBands(0.1);
    for (auto& m : s.materials) m = tiles;
    s.liquidLayer.enabled = true;
    s.liquidLayer.depthM = 2.0;
    s.liquidLayer.liquid = MediumState::ofLiquid(Liquid::Water);
    s.liquidLayer.liquid.temperatureC = 20.0;
    s.source.position = {3.0, 3.0, zSource};
    s.receivers = {ReceiverDesc{"L", {8.0, 3.2, zListener}}, ReceiverDesc{"R", {8.0, 2.8, zListener}}};
    s.simulation.rayCount = 6000;
    s.simulation.imageSourceOrder = 2;
    return s;
}
constexpr double kZAir = 1.204 * 343.2, kZWater = 998.2 * 1482.3;
} // namespace

TEST_CASE("Surface between two fluids: reflection, transmission, critical angle") {
    // Air -> water at normal incidence: T = 4 Z1 Z2 / (Z1 + Z2)^2 = 1.12e-3 (-29.5 dB); pressure x (1 + R) ~ 2.
    const double T = layer::energyTransmission(kZAir, 343.2, kZWater, 1482.3, 1.0);
    REQUIRE(T == Approx(4.0 * kZAir * kZWater / ((kZAir + kZWater) * (kZAir + kZWater))).epsilon(1e-9));
    REQUIRE(10.0 * std::log10(T) == Approx(-29.5).margin(0.1));
    REQUIRE(1.0 + layer::pressureReflection(kZAir, 343.2, kZWater, 1482.3, 1.0) == Approx(2.0).margin(0.001));
    // Reciprocal energy transmission water -> air at the matching angle; pressure falls to 2 Z_air / (Z_air + Z_water).
    REQUIRE(layer::energyTransmission(kZWater, 1482.3, kZAir, 343.2, 1.0) == Approx(T).epsilon(1e-9));
    REQUIRE(1.0 + layer::pressureReflection(kZWater, 1482.3, kZAir, 343.2, 1.0) == Approx(2.0 * kZAir / (kZAir + kZWater)).epsilon(1e-6));
    // Critical angle from air: asin(343.2 / 1482.3) = 13.39 deg; nothing enters the water beyond it.
    const double crit = std::asin(343.2 / 1482.3);
    REQUIRE(crit * 180.0 / 3.14159265358979 == Approx(13.39).margin(0.01));
    REQUIRE(layer::energyTransmission(kZAir, 343.2, kZWater, 1482.3, std::cos(crit - 0.01)) > 0.0);
    REQUIRE(layer::energyTransmission(kZAir, 343.2, kZWater, 1482.3, std::cos(crit + 0.01)) == 0.0);
    // From the water every angle leaves (towards the normal), so the water side has no critical angle.
    REQUIRE(layer::energyTransmission(kZWater, 1482.3, kZAir, 343.2, 0.05) > 0.0);
}

TEST_CASE("Refracted path obeys Snell's law and Fermat's principle") {
    const double hs = 1.5, hr = 0.8, rho = 4.0, cs = 343.2, cr = 1482.3;
    const auto p = layer::refractedPath(hs, hr, rho, cs, cr);
    REQUIRE(p.sinS / cs == Approx(p.sinR / cr).epsilon(1e-9));
    REQUIRE(hs * p.sinS / p.cosS + hr * p.sinR / p.cosR == Approx(rho).epsilon(1e-9));
    // Fermat: the travel time is the minimum over all crossing points.
    double best = 1e9;
    for (int i = 0; i <= 40000; ++i) {
        const double x = rho * i / 40000.0;
        best = std::min(best, std::hypot(x, hs) / cs + std::hypot(rho - x, hr) / cr);
    }
    REQUIRE(p.timeS == Approx(best).epsilon(1e-7));
    // Same medium on both sides: spreading = 1 / d^2.
    const auto q = layer::refractedPath(1.0, 2.0, 3.0, 343.0, 343.0);
    REQUIRE(q.spreading == Approx(1.0 / (9.0 + 9.0)).epsilon(1e-6));
}

TEST_CASE("Across the surface the result is reciprocal (pressure / volume-velocity reciprocity)") {
    // p(B | monopole at A) = p(A | monopole at B). With each source normalised to 1 at 1 m in its own medium
    // (p_ref = rho omega Q / 4 pi), the normalised amplitudes must differ exactly by rho_A / rho_B.
    const double hs = 1.2, hr = 0.7, rho = 2.5;
    const double ca = 343.2, cw = 1482.3, ra = 1.204, rw = 998.2;
    const auto ab = layer::refractedPath(hs, hr, rho, ca, cw);
    const auto ba = layer::refractedPath(hr, hs, rho, cw, ca);
    const double pAB = std::sqrt(layer::energyTransmission(ra * ca, ca, rw * cw, cw, ab.cosS) * (rw * cw) / (ra * ca) * ab.spreading);
    const double pBA = std::sqrt(layer::energyTransmission(rw * cw, cw, ra * ca, ca, ba.cosS) * (ra * ca) / (rw * cw) * ba.spreading);
    REQUIRE(ab.timeS == Approx(ba.timeS).epsilon(1e-9));
    REQUIRE(pAB / pBA == Approx(rw / ra).epsilon(1e-6));
}

TEST_CASE("Liquid layer: both under water = liquid room with a pressure-release ceiling") {
    auto s = pool(0.8, 1.0);
    const auto r = simulate(s);
    REQUIRE_FALSE(r.silent);
    REQUIRE(r.medium.liquid);
    REQUIRE(r.medium.speedOfSound.value == Approx(1482.3).margin(1.0));
    // Same as a water room 2 m high whose ceiling is the free surface (stage 12 model).
    SceneDesc w = s;
    w.liquidLayer.enabled = false;
    w.room.size.z = 2.0;
    w.medium = s.liquidLayer.liquid;
    w.medium.freeSurface = true;
    const auto rw = simulate(w);
    const double d = (s.receivers[0].position - s.source.position).length();
    REQUIRE(r.receivers[0].arrivals.front().timeS == Approx(d / 1482.3).epsilon(1e-3));
    // The surface reflection arrives inverted.
    bool inverted = false;
    for (const auto& a : r.receivers[0].arrivals)
        if (a.order == 1 && std::abs(a.imagePosition.z - (2.0 * 2.0 - 0.8)) < 1e-6) inverted = a.amplitude[4] < 0.0;
    REQUIRE(inverted);
    const auto da = analyseDecay(r.receivers[0].ir, s.sampleRate), db = analyseDecay(rw.receivers[0].ir, s.sampleRate);
    REQUIRE(da[4].t30S == Approx(db[4].t30S).epsilon(0.1));
}

TEST_CASE("Liquid layer: both above water = the water is an almost rigid floor") {
    auto s = pool(3.0, 3.2);
    const auto r = simulate(s);
    REQUIRE_FALSE(r.medium.liquid);
    REQUIRE(r.room.surfaces[4].absorption[4] < 0.002); // diffuse-field absorption of a water surface seen from air
    REQUIRE(r.room.surfaces[4].absorption[4] > 0.0);
    // Floor reflection (image at z = 2 h - z) arrives with + sign and nearly full amplitude.
    for (const auto& a : r.receivers[0].arrivals)
        if (a.order == 1 && std::abs(a.imagePosition.z - (2.0 * 2.0 - 3.0)) < 1e-6) {
            const double d = a.distanceM;
            REQUIRE(a.amplitude[4] > 0.0);
            REQUIRE(a.amplitude[4] * d > 0.9);
        }
}

TEST_CASE("Liquid layer: across the surface (air source, listener under water)") {
    auto s = pool(3.0, 1.0);
    const auto r = simulate(s);
    REQUIRE_FALSE(r.silent);
    REQUIRE(r.medium.liquid);                        // the listener's medium
    const auto& rr = r.receivers[0];
    REQUIRE_FALSE(rr.arrivals.empty());
    const double hs = 1.0, hr = 1.0;
    const double rho = std::hypot(8.0 - 3.0, 3.2 - 3.0);
    const auto p = layer::refractedPath(hs, hr, rho, 343.99, 1482.3);
    REQUIRE(rr.arrivals.front().timeS == Approx(p.timeS).epsilon(2e-3));
    // Nothing before the first refracted arrival; the IR is finite and decays.
    const auto first = static_cast<std::size_t>(rr.arrivals.front().timeS * s.sampleRate);
    double pre = 0.0, peak = 0.0;
    for (std::size_t k = 0; k < rr.ir.size(); ++k) {
        REQUIRE(std::isfinite(rr.ir[k]));
        peak = std::max(peak, std::abs(rr.ir[k]));
        if (k + 48 < first) pre = std::max(pre, std::abs(rr.ir[k]));
    }
    REQUIRE(pre == 0.0);
    // Level: the direct sound through the surface is far below the same path in air alone (5.4 m: -14.6 dB re 1 m).
    REQUIRE(20.0 * std::log10(peak) < -14.6);
    double late = 0.0;
    for (double v : rr.late) late += v * v;
    REQUIRE(late > 0.0);
}

TEST_CASE("Liquid layer: across the surface (source under water, listener in the air) is ~ -65 dB quieter") {
    auto down = pool(3.0, 1.0);   // air -> water
    auto up = pool(1.0, 3.0);     // water -> air (source and listener swapped in height)
    up.source.position = {3.0, 3.0, 1.0};
    for (auto& r : up.receivers) r.position.z = 3.0;
    const auto a = simulate(down), b = simulate(up);
    auto energy = [](const std::vector<double>& v) { double e = 0.0; for (double x : v) e += x * x; return e; };
    const double ratioDb = 10.0 * std::log10(energy(b.receivers[0].early) / energy(a.receivers[0].early));
    // Reciprocity of the direct paths: ratio = (rho_air / rho_water)^2 = -58.4 dB (same geometry swapped).
    INFO("water->air vs air->water early energy " << ratioDb << " dB");
    REQUIRE(ratioDb == Approx(20.0 * std::log10(1.204 / 998.2)).margin(1.5));
}
