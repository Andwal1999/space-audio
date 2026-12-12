// Quality suite, part 3: the real-time convolver used by the plugin (128 / 4096 partitions).
//  - bit-exactness against offline convolution for every host buffer 32..2048 and irregular buffers
//  - long IRs (15 s at 192 kHz), reset, silence after the tail (no residue, no denormals)
//  - soak: minutes of noise with irregular buffers, stationary output, timing without drift
#include "QualityUtil.h"
#include "space/core/FFT.h"
#include "space/core/Random.h"
#include "space/render/Convolver.h"
#include "catch_amalgamated.hpp"
#include <chrono>
#include <cmath>
#include <cstdlib>

using namespace space;
using namespace space::quality;

namespace {
std::vector<float> decayingNoise(std::size_t n, double fs, double t60, std::uint64_t seed) {
    Random rng(seed);
    std::vector<float> ir(n);
    const double k = std::log(1000.0) / (t60 * fs);
    for (std::size_t i = 0; i < n; ++i) ir[i] = static_cast<float>((2.0 * rng.uniform() - 1.0) * std::exp(-k * static_cast<double>(i)));
    return ir;
}

// Relative max error (to the reference peak) of the convolver against offline FFT convolution.
double runAgainstReference(const std::vector<float>& ir, const std::vector<int>& blocks, std::size_t n) {
    Random rng(11);
    std::vector<float> x(n, 0.0f);
    for (std::size_t i = 0; i < n / 2; ++i) x[i] = static_cast<float>(2.0 * rng.uniform() - 1.0);
    render::Convolver conv(ir, 128, 4096);
    std::vector<float> y(n);
    std::size_t pos = 0, k = 0;
    while (pos < n) {
        const int len = static_cast<int>(std::min<std::size_t>(static_cast<std::size_t>(blocks[k++ % blocks.size()]), n - pos));
        conv.process(&x[pos], &y[pos], len);
        pos += static_cast<std::size_t>(len);
    }
    const auto ref = convolve(std::vector<double>(x.begin(), x.end()), std::vector<double>(ir.begin(), ir.end()));
    double err = 0, peak = 0;
    for (std::size_t i = 0; i < n; ++i) { err = std::max(err, std::abs(y[i] - ref[i])); peak = std::max(peak, std::abs(ref[i])); }
    return err / peak;
}

double envSeconds(const char* name, double fallback) {
    const char* v = std::getenv(name);
    return v != nullptr && *v ? std::atof(v) : fallback;
}
} // namespace

TEST_CASE("Convolver equals offline convolution for every host buffer size", "[quality][convolver]") {
    const auto ir = decayingNoise(60000, 48000.0, 1.0, 1);
    double worst = 0.0;
    for (int host : {32, 64, 128, 256, 512, 1024, 2048, 1, 3, 100, 441, 4097}) {
        const double e = runAgainstReference(ir, {host}, 90000);
        INFO("host buffer " << host << " relative error " << e);
        REQUIRE(e < 2e-6);
        worst = std::max(worst, e);
    }
    // Hosts may change the buffer size from block to block (e.g. automation splitting, FL Studio).
    const double e = runAgainstReference(ir, {512, 17, 1, 300, 2048, 64, 999, 128, 5}, 90000);
    REQUIRE(e < 2e-6);
    worst = std::max(worst, e);
    metric("splot", "maks. błąd względny splotu RT vs splot offline (bufory 1-4097) [dB]", 20.0 * std::log10(worst), "< -114");
}

TEST_CASE("Convolver: a 15 s IR at 192 kHz is reproduced sample by sample", "[quality][convolver]") {
    // Longest IR the engine produces (15 s) at the highest supported rate: 2.88 M taps.
    const auto ir = decayingNoise(static_cast<std::size_t>(15.0 * 192000.0), 192000.0, 15.0, 2);
    render::Convolver conv(ir, 128, 4096);
    const std::size_t n = ir.size() + 3 * 4096;
    std::vector<float> in(2048, 0.0f), out(2048);
    double err = 0.0, peak = 0.0;
    for (std::size_t pos = 0; pos < n; pos += 2048) {
        std::fill(in.begin(), in.end(), 0.0f);
        if (pos == 0) in[0] = 1.0f;
        conv.process(in.data(), out.data(), 2048);
        for (std::size_t i = 0; i < 2048; ++i) {
            const double ref = pos + i < ir.size() ? ir[pos + i] : 0.0;
            err = std::max(err, std::abs(out[i] - ref));
            peak = std::max(peak, std::abs(ref));
        }
    }
    metric("splot", "IR 15 s @ 192 kHz: maks. błąd odpowiedzi impulsowej [dB]", 20.0 * std::log10(err / peak + 1e-30), "< -100");
    REQUIRE(err < 1e-5 * peak);
}

TEST_CASE("Convolver reset clears all state", "[quality][convolver]") {
    const auto ir = decayingNoise(30000, 48000.0, 0.5, 3);
    render::Convolver a(ir, 128, 4096), b(ir, 128, 4096);
    Random rng(4);
    std::vector<float> x(256), ya(256), yb(256);
    for (int k = 0; k < 100; ++k) {
        for (auto& v : x) v = static_cast<float>(2.0 * rng.uniform() - 1.0);
        a.process(x.data(), ya.data(), 256);
    }
    a.reset();
    for (int k = 0; k < 400; ++k) {
        std::fill(x.begin(), x.end(), 0.0f);
        if (k == 0) x[0] = 1.0f;
        a.process(x.data(), ya.data(), 256);
        b.process(x.data(), yb.data(), 256);
        REQUIRE(ya == yb);
    }
}

TEST_CASE("Convolver soak: long noise run is stationary, then decays to exact silence", "[quality][convolver][soak]") {
    // Default 60 s of audio (ctest); SPACE_SOAK_SECONDS overrides (the CI soak job runs 600 s).
    const double fs = 48000.0;
    const double seconds = envSeconds("SPACE_SOAK_SECONDS", 60.0);
    const auto ir = decayingNoise(static_cast<std::size_t>(3.0 * fs), fs, 3.0, 5);
    render::Convolver conv(ir, 128, 4096);
    Random rng(6);
    const int blocks[] = {256, 512, 64, 1024, 128, 333, 2048, 32};
    std::vector<float> x(4096), y(4096);
    const auto total = static_cast<std::size_t>(seconds * fs);
    std::vector<double> secondEnergy;
    double acc = 0.0, worstBlockUs = 0.0, sumUs = 0.0;
    std::size_t inSecond = 0, done = 0, nBlocks = 0;
    int k = 0;
    while (done < total) {
        const int n = blocks[k++ % 8];
        for (int i = 0; i < n; ++i) x[i] = static_cast<float>(2.0 * rng.uniform() - 1.0);
        const auto t0 = std::chrono::steady_clock::now();
        conv.process(x.data(), y.data(), n);
        const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
        worstBlockUs = std::max(worstBlockUs, us / n);
        sumUs += us; ++nBlocks;
        for (int i = 0; i < n; ++i) {
            REQUIRE(std::isfinite(y[i]));
            acc += static_cast<double>(y[i]) * y[i];
            if (++inSecond == static_cast<std::size_t>(fs)) { secondEnergy.push_back(acc); acc = 0.0; inSecond = 0; }
        }
        done += static_cast<std::size_t>(n);
    }
    // Stationary input -> stationary output: compare the mean level of the first and the last
    // quarter (after the IR has filled up).
    const std::size_t q = secondEnergy.size() / 4;
    double first = 0, last = 0;
    for (std::size_t i = 4; i < 4 + q; ++i) first += secondEnergy[i];
    for (std::size_t i = secondEnergy.size() - q; i < secondEnergy.size(); ++i) last += secondEnergy[i];
    const double drift = db10(last / first);
    metric("długa praca", "dryf poziomu wyjścia splotu po " + std::to_string(static_cast<int>(seconds)) + " s szumu [dB]", drift, "|x| < 0.2");
    REQUIRE(std::abs(drift) < 0.2);

    // Silence: after the IR length (+ one tail partition) the output is exactly zero, and the decay
    // (tiny, denormal-range values) does not cost more CPU than the noise did.
    std::fill(x.begin(), x.end(), 0.0f);
    std::size_t silent = 0;
    double decayUs = 0.0;
    std::size_t decayBlocks = 0;
    const auto limit = ir.size() + 2 * 4096 + 512;
    bool exactZero = true;
    while (silent < limit + static_cast<std::size_t>(fs)) {
        const auto t0 = std::chrono::steady_clock::now();
        conv.process(x.data(), y.data(), 512);
        decayUs += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
        ++decayBlocks;
        if (silent > limit) for (int i = 0; i < 512; ++i) exactZero = exactZero && y[i] == 0.0f;
        silent += 512;
    }
    REQUIRE(exactZero);
    const double noisePerSample = sumUs / static_cast<double>(done);
    const double decayPerSample = decayUs / static_cast<double>(decayBlocks * 512);
    metric("długa praca", "czas splotu w ciszy / w szumie (denormale)", decayPerSample / noisePerSample, "< 3");
    REQUIRE(decayPerSample < 3.0 * noisePerSample);
}
