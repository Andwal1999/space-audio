// Tests added with the 2026-12 audit (docs/reports/audit-2026-12.md): causality of the impulse response,
// real FFT, shortened rendering of the specular part, cancellation of a running simulation.
#include "space/acoustics/ImageSource.h"
#include "space/acoustics/Simulator.h"
#include "space/core/FFT.h"
#include "space/core/Random.h"
#include "catch_amalgamated.hpp"
#include <atomic>
#include <chrono>
#include <cmath>
#include <thread>

using namespace space;

namespace {
SceneDesc hall() {
    SceneDesc s;
    s.room.size = {24.0, 16.0, 9.0};
    for (auto& w : s.room.surfaces) { w.absorption = {0.02, 0.03, 0.05, 0.08, 0.12, 0.15, 0.2, 0.25, 0.3}; w.scattering = filledBands(0.3); }
    s.room.surfaces[4].absorption = {0.1, 0.15, 0.3, 0.5, 0.6, 0.65, 0.7, 0.7, 0.7};
    s.source.position = {5.0, 7.0, 1.6};
    s.receivers = {ReceiverDesc{"L", {15.0, 8.2, 1.7}}, ReceiverDesc{"R", {15.0, 7.8, 1.7}}};
    s.simulation.rayCount = 8000;
    return s;
}
} // namespace

TEST_CASE("Real FFT equals the complex FFT of the same real signal") {
    Random rng(7);
    std::vector<double> x(1000);
    for (auto& v : x) v = rng.uniform() - 0.5;
    const std::size_t n = 2048;
    std::vector<std::complex<double>> C(n);
    for (std::size_t i = 0; i < x.size(); ++i) C[i] = x[i];
    fft(C, false);
    auto R = realFft(x, n);
    REQUIRE(R.size() == n / 2 + 1);
    double err = 0.0;
    for (std::size_t k = 0; k <= n / 2; ++k) err = std::max(err, std::abs(R[k] - C[k]));
    REQUIRE(err < 1e-10);
    const auto back = realInverseFft(R, n, x.size());
    double err2 = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) err2 = std::max(err2, std::abs(back[i] - x[i]));
    REQUIRE(err2 < 1e-12);
}

TEST_CASE("Specular part rendered on a shortened buffer: the dropped ringing is negligible") {
    const auto s = hall();
    const auto m = computeMedium(s.medium);
    const auto arr = computeImageSources(s.room, m, s.source.position, s.receivers[0].position, 3);
    double last = 0.0;
    for (const auto& a : arr) last = std::max(last, a.timeS);
    const auto nShort = static_cast<std::size_t>(std::ceil((last + 0.5) * s.sampleRate));
    const auto nLong = static_cast<std::size_t>(6.0 * s.sampleRate);
    const auto full = renderArrivals(arr, s.sampleRate, nLong);
    const auto part = renderArrivals(arr, s.sampleRate, nShort);
    double total = 0.0, beyond = 0.0, diff = 0.0;
    for (std::size_t i = 0; i < nLong; ++i) {
        total += full[i] * full[i];
        if (i >= nShort) beyond += full[i] * full[i];
        else diff += (full[i] - part[i]) * (full[i] - part[i]);
    }
    INFO("dropped energy " << 10.0 * std::log10(beyond / total + 1e-300) << " dB, difference " << 10.0 * std::log10(diff / total + 1e-300) << " dB");
    REQUIRE(beyond / total < 1e-10); // below -100 dB
    REQUIRE(diff / total < 1e-10);
}

TEST_CASE("Nothing arrives before the direct sound (causal impulse response)") {
    for (bool wave : {true, false}) {
        auto s = hall();
        s.simulation.waveModel = wave;
        const auto r = simulate(s);
        const double c = r.medium.speedOfSound.value;
        for (std::size_t i = 0; i < r.receivers.size(); ++i) {
            const double d = (s.receivers[i].position - s.source.position).length();
            const auto& ir = r.receivers[i].ir;
            const auto tDirect = static_cast<std::size_t>(d / c * s.sampleRate);
            double peak = 0.0, pre = 0.0;
            for (double v : ir) peak = std::max(peak, std::abs(v));
            const auto guard = static_cast<std::size_t>(0.001 * s.sampleRate); // the d/c - 1 ms criterion of the plug-in test
            for (std::size_t k = 0; k + guard < tDirect; ++k) pre = std::max(pre, std::abs(ir[k]));
            INFO("wave model " << wave << " receiver " << i << " pre-arrival level " << 20.0 * std::log10(pre / peak + 1e-300) << " dB");
            REQUIRE(pre == 0.0);
        }
    }
}

TEST_CASE("A running simulation stops when it is cancelled") {
    auto s = hall();
    s.simulation.rayCount = 60000;
    std::atomic<bool> stop{true};
    s.simulation.cancel = &stop;
    REQUIRE_THROWS_AS(simulate(s), SimulationCancelled);

    stop = false;
    const auto t0 = std::chrono::steady_clock::now();
    std::thread raiser([&] { std::this_thread::sleep_for(std::chrono::milliseconds(50)); stop = true; });
    bool cancelled = false;
    try { simulate(s); } catch (const SimulationCancelled&) { cancelled = true; }
    raiser.join();
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    INFO("stopped after " << ms << " ms");
    REQUIRE(cancelled);
    REQUIRE(ms < 1500.0);

    // Not raised: the same scene simulates normally and the pointer does not change the result.
    stop = false;
    s.simulation.rayCount = 4000;
    const auto a = simulate(s);
    s.simulation.cancel = nullptr;
    const auto b = simulate(s);
    REQUIRE(a.receivers[0].ir == b.receivers[0].ir);
}
