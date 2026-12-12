#include "space/acoustics/RayTracer.h"
#include "catch_amalgamated.hpp"
#include <cmath>

using namespace space;
using Catch::Approx;

TEST_CASE("Lossless diffuse room conserves energy (steady energy density)") {
    SceneDesc s;
    s.room.size = {6.0, 5.0, 4.0};
    for (auto& w : s.room.surfaces) { w.absorption = filledBands(0.0); w.scattering = filledBands(1.0); }
    s.source.position = {1.5, 1.5, 1.5};
    s.receivers = {ReceiverDesc{"r", {4.0, 3.0, 2.2}}};
    s.simulation.rayCount = 20000;
    s.simulation.histogramBinS = 0.005;
    MediumProperties m;
    m.speedOfSound = {343.0, Confidence::Analytic};
    m.attenuationDbPerM.fill(0.0);

    const double T = 0.4;
    const auto h = traceRays(s, m, T, 0.5, 0);
    // Expected energy per bin in a diffuse lossless field: 4 pi c dt / V (see RayTracer.cpp).
    const double expected = 4.0 * 3.14159265358979 * 343.0 * 0.005 / s.room.volume();
    double sum = 0; int n = 0;
    for (std::size_t i = 20; i < 70; ++i) { sum += h[0].bins[i][4]; ++n; }
    REQUIRE(sum / n == Approx(expected).epsilon(0.05));
}

TEST_CASE("Ray tracing is deterministic and independent of thread count") {
    SceneDesc s;
    s.receivers = {ReceiverDesc{"r", {4.0, 2.0, 1.5}}};
    s.simulation.rayCount = 6000;
    MediumProperties m;
    m.speedOfSound = {343.0, Confidence::Analytic};
    m.attenuationDbPerM.fill(0.001);
    s.simulation.threads = 1;
    const auto a = traceRays(s, m, 0.3, 0.3, 2);
    s.simulation.threads = 4;
    const auto b = traceRays(s, m, 0.3, 0.3, 2);
    for (std::size_t i = 0; i < a[0].bins.size(); ++i)
        for (std::size_t k = 0; k < kNumBands; ++k) REQUIRE(a[0].bins[i][k] == b[0].bins[i][k]);
}

namespace {
double histogramT30(const EnergyHistogram& h, std::size_t b) {
    std::vector<double> e(h.bins.size());
    double acc = 0;
    for (std::size_t i = e.size(); i-- > 0;) { acc += h.bins[i][b]; e[i] = acc; }
    std::size_t i5 = 0, i35 = 0;
    for (std::size_t i = 0; i < e.size(); ++i) {
        const double db = 10.0 * std::log10(e[i] / e[0]);
        if (!i5 && db <= -5.0) i5 = i;
        if (db <= -35.0) { i35 = i; break; }
    }
    return 2.0 * static_cast<double>(i35 - i5) * h.binWidthS;
}
} // namespace

TEST_CASE("Band-dependent scattering gives each band the decay of its own scattering value") {
    // Regression: a single set of rays with strongly band-dependent importance weights
    // decayed far too fast in low-scattering bands.
    SceneDesc s;
    s.room.size = {12.0, 7.0, 9.0};
    for (auto& w : s.room.surfaces) {
        w.absorption = filledBands(0.05);
        w.scattering = {0.05, 0.1, 0.2, 0.4, 0.6, 0.8, 0.9, 0.9, 0.9};
    }
    s.source.position = {3.0, 3.5, 1.8};
    s.receivers = {ReceiverDesc{"r", {8.5, 3.2, 1.6}}};
    s.simulation.rayCount = 12000;
    s.simulation.histogramBinS = 0.002;
    MediumProperties m;
    m.speedOfSound = {343.0, Confidence::Analytic};
    m.attenuationDbPerM.fill(0.0);
    const double T = 6.0;
    const auto mixed = traceRays(s, m, T, 0.5, 2);
    for (std::size_t b : {0u, 4u, 7u}) {
        SceneDesc u = s;
        for (auto& w : u.room.surfaces) w.scattering = filledBands(s.room.surfaces[0].scattering[b]);
        const auto uniform = traceRays(u, m, T, 0.5, 2);
        INFO("band " << kBandNames[b]);
        REQUIRE(histogramT30(mixed[0], b) == Approx(histogramT30(uniform[0], b)).epsilon(0.08));
    }
}
