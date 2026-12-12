#include "space/core/BandFilterBank.h"
#include "space/core/FFT.h"
#include "space/core/Random.h"
#include "catch_amalgamated.hpp"
#include <cmath>

using namespace space;
using Catch::Approx;

TEST_CASE("FFT convolution with a delta reproduces the signal shifted") {
    std::vector<double> x = {1, 2, 3, 4, 5};
    std::vector<double> h = {0, 0, 1};
    const auto y = convolve(x, h);
    REQUIRE(y.size() == 7);
    for (int i = 0; i < 5; ++i) REQUIRE(y[i + 2] == Approx(x[i]).margin(1e-12));
}

TEST_CASE("Octave band masks sum to exactly one at every frequency") {
    for (double w : {0.2, 0.5, 1.0})
        for (double f = 1.0; f < 24000.0; f *= 1.01) {
            double sum = 0;
            for (std::size_t b = 0; b < kNumBands; ++b) sum += BandFilterBank::maskGain(b, f, w);
            REQUIRE(sum == Approx(1.0).margin(1e-12));
        }
}

TEST_CASE("Splitting into bands and summing reconstructs the signal") {
    Random rng(3);
    std::vector<double> x(4096);
    for (auto& v : x) v = 2.0 * rng.uniform() - 1.0;
    const auto bands = BandFilterBank::split(x, 48000.0);
    double err = 0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        double s = 0;
        for (const auto& b : bands) s += b[i];
        err = std::max(err, std::abs(s - x[i]));
    }
    REQUIRE(err < 1e-9);
}
