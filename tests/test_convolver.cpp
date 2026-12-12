#include "space/core/FFT.h"
#include "space/core/Random.h"
#include "space/render/Convolver.h"
#include "catch_amalgamated.hpp"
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
