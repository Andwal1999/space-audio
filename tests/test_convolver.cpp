#include "space/core/FFT.h"
#include "space/core/Random.h"
#include "space/render/Convolver.h"
#include "catch_amalgamated.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>

using namespace space;

namespace {
double maxError(std::size_t irLen, int hostBlock, int B, int P) {
    Random rng(5);
    std::vector<float> ir(irLen);
    for (std::size_t i = 0; i < irLen; ++i) ir[i] = static_cast<float>((2.0 * rng.uniform() - 1.0) * std::exp(-3.0 * i / irLen));
    const std::size_t n = irLen + 3 * static_cast<std::size_t>(P) + 1000;
    std::vector<float> x(n, 0.0f);
    for (std::size_t i = 0; i < 2000; ++i) x[i] = static_cast<float>(2.0 * rng.uniform() - 1.0);

    render::Convolver conv(ir, B, P);
    std::vector<float> y(n);
    for (std::size_t pos = 0; pos < n; pos += hostBlock) {
        const int len = static_cast<int>(std::min<std::size_t>(hostBlock, n - pos));
        conv.process(&x[pos], &y[pos], len);
    }
    const auto ref = convolve(std::vector<double>(x.begin(), x.end()), std::vector<double>(ir.begin(), ir.end()));
    double err = 0, peak = 0;
    for (std::size_t i = 0; i < n; ++i) { err = std::max(err, std::abs(y[i] - ref[i])); peak = std::max(peak, std::abs(ref[i])); }
    return err / peak;
}
} // namespace

TEST_CASE("Real-time convolver equals offline convolution, zero latency") {
    // Various IR lengths cover FIR only, FIR + head, and all three stages; odd host block sizes
    // check that the block boundaries do not depend on the host.
    for (std::size_t len : {100u, 1000u, 9000u, 50000u})
        for (int host : {1, 64, 333, 1024}) {
            INFO("ir=" << len << " host block=" << host);
            REQUIRE(maxError(len, host, 128, 1024) < 1e-4);
        }
}

TEST_CASE("Primed convolver continues exactly like one that ran all along") {
    // prime() with the input history must give the same output as a convolver that processed the
    // whole signal: this is what makes an IR change click-free in the plugin.
    Random rng(9);
    const std::size_t irLen = 70000;
    std::vector<float> ir(irLen);
    for (std::size_t i = 0; i < irLen; ++i) ir[i] = static_cast<float>((2.0 * rng.uniform() - 1.0) * std::exp(-4.0 * i / irLen));
    const std::size_t n = 200000, split = 123457;
    std::vector<float> x(n);
    for (auto& v : x) v = static_cast<float>(2.0 * rng.uniform() - 1.0);

    render::Convolver full(ir, 128, 8192), primed(ir, 128, 8192);
    std::vector<float> y1(n), y2(n - split);
    full.process(x.data(), y1.data(), static_cast<int>(n));
    const std::size_t hist = std::min(split, primed.primeLength());
    primed.prime(&x[split - hist], hist);
    for (std::size_t pos = split; pos < n; pos += 333) {
        const int len = static_cast<int>(std::min<std::size_t>(333, n - pos));
        primed.process(&x[pos], &y2[pos - split], len);
    }
    double err = 0.0, peak = 0.0;
    for (std::size_t i = split; i < n; ++i) { err = std::max(err, static_cast<double>(std::abs(y1[i] - y2[i - split]))); peak = std::max(peak, static_cast<double>(std::abs(y1[i]))); }
    INFO("relative error " << err / peak);
    REQUIRE(err / peak < 1e-5);
}

TEST_CASE("Convolver work per callback is flat for small host buffers") {
    // 10 s IR at 96 kHz, 32-sample callbacks: the most expensive callback may cost only a small multiple of
    // the average (no large FFT in a single callback; the old design paid ~50x at every 4096 samples).
    Random rng(3);
    std::vector<float> ir(960000);
    for (std::size_t i = 0; i < ir.size(); ++i) ir[i] = static_cast<float>((2.0 * rng.uniform() - 1.0) * std::exp(-6.9 * i / ir.size()));
    render::Convolver conv(ir);
    std::vector<float> x(32), y(32);
    std::vector<double> t;
    for (int b = 0; b < 30000; ++b) {
        for (auto& v : x) v = static_cast<float>(2.0 * rng.uniform() - 1.0);
        const auto t0 = std::chrono::steady_clock::now();
        conv.process(x.data(), y.data(), 32);
        t.push_back(std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    }
    std::sort(t.begin(), t.end());
    double mean = 0.0;
    for (double v : t) mean += v;
    mean /= static_cast<double>(t.size());
    const double p999 = t[static_cast<std::size_t>(0.999 * static_cast<double>(t.size() - 1))];
    INFO("mean " << mean * 1e6 << " us, p99.9 " << p999 * 1e6 << " us");
    REQUIRE(p999 < 20.0 * mean);
}
