// CREATIVE mode: PHYSICAL mode is untouched, neutral values are exact no-ops, and every creative
// control changes the result in the documented way (docs/adr/0007-creative-mode.md).
#include "space/acoustics/Analysis.h"
#include "space/acoustics/Creative.h"
#include "space/acoustics/Simulator.h"
#include "space/core/Constants.h"
#include "catch_amalgamated.hpp"
#include <cmath>
#include <numeric>

using namespace space;
using Catch::Approx;

namespace {
SceneDesc room(double alpha = 0.3) {
    SceneDesc s;
    s.room.size = {10.0, 8.0, 5.0};
    for (auto& w : s.room.surfaces) { w.absorption = filledBands(alpha); w.scattering = filledBands(0.8); }
    s.source.position = {2.5, 3.0, 1.6};
    s.receivers = {ReceiverDesc{"L", {7.0, 4.8, 1.7}}};
    s.simulation.rayCount = 20000;
    s.simulation.threads = 2;
    return s;
}

double t30(const SceneDesc& s, std::size_t band = 4) {
    const auto r = simulate(s);
    return analyseDecay(r.receivers[0].ir, s.sampleRate)[band].t30S;
}

// Direct sound = strongest peak of the response (fractional-delay filters ring a little before it).
std::size_t firstArrival(const std::vector<double>& ir) {
    std::size_t best = 0;
    for (std::size_t i = 0; i < ir.size(); ++i) if (std::abs(ir[i]) > std::abs(ir[best])) best = i;
    return best;
}

double energy(const std::vector<double>& v, std::size_t a, std::size_t b) {
    double e = 0.0;
    for (std::size_t i = a; i < std::min(b, v.size()); ++i) e += v[i] * v[i];
    return e;
}
} // namespace

TEST_CASE("PHYSICAL mode ignores every creative value") {
    const auto base = simulate(room());
    auto s = room();
    s.creative.enabled = false;
    s.creative.roomScale = 3.0; s.creative.decayStretch = 4.0; s.creative.absorptionScale = 0.1;
    s.creative.reflectionDensity = 0.01; s.creative.speedOfSoundScale = 0.3; s.creative.irStretch = 2.0; s.creative.freeze = true;
    const auto r = simulate(s);
    REQUIRE_FALSE(r.creativeActive);
    REQUIRE(r.receivers[0].ir == base.receivers[0].ir);
}

TEST_CASE("CREATIVE mode with neutral values gives the physical result exactly") {
    const auto base = simulate(room());
    auto s = room();
    s.creative.enabled = true;
    const auto r = simulate(s);
    REQUIRE_FALSE(r.creativeActive);
    REQUIRE(r.receivers[0].ir == base.receivers[0].ir);
}

TEST_CASE("Decay stretch multiplies the decay time by k") {
    const double ref = t30(room());
    for (double k : {0.5, 2.0}) {
        auto s = room();
        s.creative.enabled = true;
        s.creative.decayStretch = k;
        const double t = t30(s);
        INFO("k=" << k << " T30=" << t << " reference=" << ref);
        REQUIRE(t == Approx(k * ref).epsilon(0.10));
    }
}

TEST_CASE("Room scale moves reflections later and lengthens the decay") {
    const auto base = simulate(room());
    auto s = room();
    s.creative.enabled = true;
    s.creative.roomScale = 2.0;
    const auto r = simulate(s);
    REQUIRE(r.creativeActive);
    const double a0 = static_cast<double>(firstArrival(base.receivers[0].ir));
    const double a1 = static_cast<double>(firstArrival(r.receivers[0].ir));
    REQUIRE(a1 == Approx(2.0 * a0).epsilon(0.02));
    const double t0 = analyseDecay(base.receivers[0].ir, 48000.0)[4].t30S;
    const double t1 = analyseDecay(r.receivers[0].ir, 48000.0)[4].t30S;
    REQUIRE(t1 == Approx(2.0 * t0).epsilon(0.15)); // Eyring: T ~ V / S ~ scale
}

TEST_CASE("Speed of sound scale changes arrival times") {
    const auto base = simulate(room());
    auto s = room();
    s.creative.enabled = true;
    s.creative.speedOfSoundScale = 0.5;
    const auto r = simulate(s);
    REQUIRE(r.medium.speedOfSound.value == Approx(0.5 * base.medium.speedOfSound.value));
    REQUIRE(static_cast<double>(firstArrival(r.receivers[0].ir)) ==
            Approx(2.0 * static_cast<double>(firstArrival(base.receivers[0].ir))).epsilon(0.02));
}

TEST_CASE("Wall absorption scale and tilt change the decay") {
    const double ref = t30(room());
    auto s = room();
    s.creative.enabled = true;
    s.creative.absorptionScale = 0.5;
    REQUIRE(t30(s) > 1.6 * ref);

    auto tilt = room();
    tilt.creative.enabled = true;
    tilt.creative.absorptionTilt = 1.0; // walls swallow highs, keep lows
    const auto r = simulate(tilt);
    const auto d = analyseDecay(r.receivers[0].ir, 48000.0);
    REQUIRE(d[2].t30S > 1.5 * ref);  // 250 Hz: alpha / 2
    REQUIRE(d[6].t30S < 0.75 * ref); // 4 kHz: alpha * 2
}

TEST_CASE("Medium absorption scale: 0 removes gas losses, large values shorten the high-frequency tail") {
    auto big = room(0.05);
    const double ref8k = t30(big, 7);
    big.creative.enabled = true;
    big.creative.mediumAbsorptionScale = 10.0;
    REQUIRE(t30(big, 7) < 0.6 * ref8k);
    auto none = room(0.05);
    none.creative.enabled = true;
    none.creative.mediumAbsorptionScale = 0.0;
    REQUIRE(simulate(none).medium.attenuationDbPerM[7] == 0.0);
}

TEST_CASE("Low reflection density makes the tail sparse") {
    auto kurtosis = [](const std::vector<double>& v, std::size_t a, std::size_t b) {
        double m2 = 0, m4 = 0;
        for (std::size_t i = a; i < b; ++i) { m2 += v[i] * v[i]; m4 += v[i] * v[i] * v[i] * v[i]; }
        const double n = static_cast<double>(b - a);
        return (m4 / n) / ((m2 / n) * (m2 / n));
    };
    const auto base = simulate(room());
    auto s = room();
    s.creative.enabled = true;
    s.creative.reflectionDensity = 0.01;
    const auto r = simulate(s);
    // 100-200 ms: physical tail ~ Gaussian (kurtosis ~3), sparse tail very impulsive.
    const double k0 = kurtosis(base.receivers[0].late, 4800, 9600), k1 = kurtosis(r.receivers[0].late, 4800, 9600);
    INFO("kurtosis physical=" << k0 << " sparse=" << k1);
    REQUIRE(k0 < 10.0);
    REQUIRE(k1 > 10.0 * k0);
}

TEST_CASE("Freeze holds the tail level up to the freeze length") {
    auto s = room();
    s.creative.enabled = true;
    s.creative.freeze = true;
    s.creative.freezeTimeS = 0.15;
    const auto r = simulate(s);
    REQUIRE(r.lengthS == Approx(creative::kFreezeLengthS).margin(0.01));
    const auto& ir = r.receivers[0].ir;
    const double e1 = energy(ir, 48000 * 1, 48000 * 2), e8 = energy(ir, 48000 * 8, 48000 * 9);
    REQUIRE(10.0 * std::log10(e8 / e1) == Approx(0.0).margin(1.0));
    REQUIRE(energy(ir, ir.size() - 480, ir.size()) < 1e-3 * energy(ir, ir.size() - 48000 * 3, ir.size() - 48000 * 3 + 480));
}

TEST_CASE("Stretch: band-limited, energy-preserving, transposes by 1/k") {
    const double fs = 48000.0;
    std::vector<double> sine(48000);
    for (std::size_t i = 0; i < sine.size(); ++i) sine[i] = std::sin(2.0 * constants::pi * 1000.0 * static_cast<double>(i) / fs);
    const auto y = creative::stretch(sine, 2.0, 1000000);
    REQUIRE(y.size() == 96000);
    REQUIRE(energy(y, 0, y.size()) == Approx(energy(sine, 0, sine.size())).epsilon(0.01));
    // Zero crossings: 500 Hz -> about 1000 per second.
    int zc = 0;
    for (std::size_t i = 24000; i < 72000; ++i) if ((y[i - 1] < 0) != (y[i] < 0)) ++zc;
    REQUIRE(zc == Approx(1000).margin(4));

    // Compressing a 20 kHz tone by 2 would alias to 40 kHz -> 8 kHz; the anti-alias filter removes it.
    std::vector<double> hi(48000);
    for (std::size_t i = 0; i < hi.size(); ++i) hi[i] = std::sin(2.0 * constants::pi * 20000.0 * static_cast<double>(i) / fs);
    const auto z = creative::stretch(hi, 0.5, 1000000);
    REQUIRE(energy(z, 1000, z.size() - 1000) < 1e-3 * energy(hi, 0, hi.size()));
}

TEST_CASE("IR stretch in the simulator scales arrival times and length") {
    const auto base = simulate(room());
    auto s = room();
    s.creative.enabled = true;
    s.creative.irStretch = 2.0;
    const auto r = simulate(s);
    REQUIRE(r.lengthS == Approx(std::min(2.0 * base.lengthS, kMaxIrLengthS)).epsilon(0.01));
    REQUIRE(static_cast<double>(firstArrival(r.receivers[0].ir)) ==
            Approx(2.0 * static_cast<double>(firstArrival(base.receivers[0].ir))).margin(40));
}

TEST_CASE("Creative settings survive JSON round trip; absent block = PHYSICAL") {
    auto s = room();
    REQUIRE_FALSE(sceneFromJson(sceneToJson(s)).creative.enabled);
    s.creative.enabled = true;
    s.creative.roomScale = 3.5;
    s.creative.freeze = true;
    const auto back = sceneFromJson(sceneToJson(s));
    REQUIRE(back.creative.enabled);
    REQUIRE(back.creative.roomScale == 3.5);
    REQUIRE(back.creative.freeze);
}
