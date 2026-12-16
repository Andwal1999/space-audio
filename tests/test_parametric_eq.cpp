#include "space/render/ParametricEq.h"
#include "catch_amalgamated.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <numbers>
#include <random>
#include <vector>

using namespace space::render;

namespace {

/** RBJ Audio EQ Cookbook biquad (the textbook reference), magnitude in dB. Independent of ParametricEq. */
double rbjDb(EqFilterType t, double f0, double gainDb, double q, double f, double fs) {
    const double A = std::pow(10.0, gainDb / 40.0), w0 = 2 * std::numbers::pi * f0 / fs;
    const double cw = std::cos(w0), alpha = std::sin(w0) / (2 * q);
    double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;
    switch (t) {
        case EqFilterType::Bell: b0 = 1 + alpha * A; b1 = -2 * cw; b2 = 1 - alpha * A; a0 = 1 + alpha / A; a1 = -2 * cw; a2 = 1 - alpha / A; break;
        case EqFilterType::LowShelf: {
            const double sa = 2 * std::sqrt(A) * alpha;
            b0 = A * ((A + 1) - (A - 1) * cw + sa); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - sa);
            a0 = (A + 1) + (A - 1) * cw + sa; a1 = -2 * ((A - 1) + (A + 1) * cw); a2 = (A + 1) + (A - 1) * cw - sa;
            break;
        }
        case EqFilterType::HighShelf: {
            const double sa = 2 * std::sqrt(A) * alpha;
            b0 = A * ((A + 1) + (A - 1) * cw + sa); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - sa);
            a0 = (A + 1) - (A - 1) * cw + sa; a1 = 2 * ((A - 1) - (A + 1) * cw); a2 = (A + 1) - (A - 1) * cw - sa;
            break;
        }
        case EqFilterType::HighPass: b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = (1 + cw) / 2; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
        case EqFilterType::LowPass: b0 = (1 - cw) / 2; b1 = 1 - cw; b2 = (1 - cw) / 2; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
        case EqFilterType::Notch: b0 = 1; b1 = -2 * cw; b2 = 1; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
    }
    const std::complex<double> z = std::polar(1.0, -2 * std::numbers::pi * f / fs);
    const auto h = (b0 + b1 * z + b2 * z * z) / (a0 + a1 * z + a2 * z * z);
    return 20 * std::log10(std::abs(h));
}

EqBandSettings band(EqFilterType t, double f, double g, double q, int slope = 12) {
    EqBandSettings b;
    b.enabled = true;
    b.type = t;
    b.frequencyHz = f;
    b.gainDb = g;
    b.q = q;
    b.slopeDbPerOct = slope;
    return b;
}

/** Steady-state gain in dB of the running equalizer for a sine at f (measured, not computed). */
double measuredDb(ParametricEq& eq, double f, double fs) {
    const int n = static_cast<int>(fs * 0.6), skip = static_cast<int>(fs * 0.3);
    std::vector<float> x(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) x[static_cast<std::size_t>(i)] = static_cast<float>(0.25 * std::sin(2 * std::numbers::pi * f * i / fs));
    std::vector<float> y = x;
    float* ch[1] = {y.data()};
    for (int s = 0; s < n; s += 256) {
        float* c[1] = {ch[0] + s};
        eq.process(c, 1, std::min(256, n - s));
    }
    // Project onto sin/cos at f over a whole number of periods: exact amplitude, immune to leakage.
    const int periods = static_cast<int>((n - skip) * f / fs);
    const int len = std::max(1, static_cast<int>(periods * fs / f));
    double sx = 0, cx = 0, sy = 0, cy = 0;
    for (int i = skip; i < skip + len; ++i) {
        const double ph = 2 * std::numbers::pi * f * i / fs;
        sx += x[static_cast<std::size_t>(i)] * std::sin(ph); cx += x[static_cast<std::size_t>(i)] * std::cos(ph);
        sy += y[static_cast<std::size_t>(i)] * std::sin(ph); cy += y[static_cast<std::size_t>(i)] * std::cos(ph);
    }
    return 10 * std::log10((sy * sy + cy * cy) / (sx * sx + cx * cx));
}

double maxStep(const std::vector<float>& y, std::size_t from = 1) {
    double m = 0;
    for (std::size_t i = std::max<std::size_t>(1, from); i < y.size(); ++i) m = std::max(m, static_cast<double>(std::abs(y[i] - y[i - 1])));
    return m;
}

} // namespace

TEST_CASE("EQ curve equals the RBJ cookbook filters (12 dB/oct)", "[eq]") {
    const double fs = 48000;
    const EqFilterType types[] = {EqFilterType::Bell, EqFilterType::LowShelf, EqFilterType::HighShelf,
                                  EqFilterType::HighPass, EqFilterType::LowPass, EqFilterType::Notch};
    for (auto t : types)
        for (double f0 : {40.0, 400.0, 3000.0, 15000.0})
            for (double q : {0.3, 0.707, 4.0})
                for (double g : {-18.0, 6.0}) {
                    const auto b = band(t, f0, g, q);
                    for (double f = 20; f < 23000; f *= 1.17) {
                        const double ref = rbjDb(t, f0, eqTypeUsesGain(t) ? g : 0.0, q, f, fs);
                        const double got = eqBandMagnitudeDb(b, f, fs);
                        if (ref < -80) continue; // deep notch / stop band: both just "very low"
                        INFO("type " << static_cast<int>(t) << " f0 " << f0 << " q " << q << " g " << g << " f " << f);
                        REQUIRE(got == Catch::Approx(ref).margin(1e-6));
                    }
                }
}

TEST_CASE("EQ audio path matches the drawn curve", "[eq]") {
    for (double fs : {44100.0, 96000.0}) {
        const EqBandSettings cases[] = {
            band(EqFilterType::Bell, 1000, 9, 1.4), band(EqFilterType::Bell, 120, -12, 0.5), band(EqFilterType::LowShelf, 200, 6, 0.707),
            band(EqFilterType::HighShelf, 6000, -9, 0.707), band(EqFilterType::HighPass, 300, 0, 0.707, 24),
            band(EqFilterType::LowPass, 2000, 0, 2.0, 48), band(EqFilterType::Notch, 1000, 0, 4),
        };
        for (const auto& b : cases)
            for (double f : {63.0, 250.0, 800.0, 1000.0, 1250.0, 4000.0, 12000.0}) {
                ParametricEq eq;
                eq.setBand(0, b);
                eq.prepare(fs);
                const double expect = eqBandMagnitudeDb(b, f, fs);
                if (expect < -70) continue; // below float noise of the test signal
                INFO("fs " << fs << " type " << static_cast<int>(b.type) << " f0 " << b.frequencyHz << " f " << f);
                REQUIRE(measuredDb(eq, f, fs) == Catch::Approx(expect).margin(0.02));
            }
    }
}

TEST_CASE("EQ key values: bell peak, shelf plateau, Butterworth slopes", "[eq]") {
    const double fs = 48000;
    REQUIRE(eqBandMagnitudeDb(band(EqFilterType::Bell, 1000, 7.5, 2), 1000, fs) == Catch::Approx(7.5).margin(1e-9));
    REQUIRE(eqBandMagnitudeDb(band(EqFilterType::LowShelf, 500, -10, 0.707), 20, fs) == Catch::Approx(-10).margin(0.05));
    REQUIRE(eqBandMagnitudeDb(band(EqFilterType::HighShelf, 2000, 10, 0.707), 18000, fs) == Catch::Approx(10).margin(0.15));
    for (int slope : {12, 24, 36, 48}) {
        const auto hp = band(EqFilterType::HighPass, 1000, 0, 0.707, slope);
        // Butterworth: -3 dB at the cutoff, ~slope dB one octave below.
        REQUIRE(eqBandMagnitudeDb(hp, 1000, fs) == Catch::Approx(-3.01).margin(0.02));
        const double order = slope / 6.0;
        REQUIRE(eqBandMagnitudeDb(hp, 250, fs) == Catch::Approx(-10 * std::log10(1 + std::pow(4.0, 2 * order))).margin(0.1));
        REQUIRE(eqBandMagnitudeDb(hp, 16000, fs) == Catch::Approx(0).margin(0.01));
    }
    REQUIRE(eqBandMagnitudeDb(band(EqFilterType::Notch, 1000, 0, 4), 1000, fs) < -100);
}

TEST_CASE("EQ off or flat is bit-transparent", "[eq]") {
    std::mt19937 rng(3);
    std::uniform_real_distribution<float> u(-1, 1);
    std::vector<float> l(4096), r(4096);
    for (auto& v : l) v = u(rng);
    for (auto& v : r) v = u(rng);
    const auto l0 = l, r0 = r;
    ParametricEq eq;
    eq.prepare(48000);
    float* ch[2] = {l.data(), r.data()};
    eq.process(ch, 2, 4096);
    REQUIRE(eq.isTransparent());
    REQUIRE(l == l0);
    REQUIRE(r == r0);
    // Enabled bells and shelves at 0 dB, output gain 0 dB: still exact.
    eq.setBand(0, band(EqFilterType::Bell, 1000, 0, 1));
    eq.setBand(1, band(EqFilterType::LowShelf, 100, 0, 0.7));
    eq.setBand(2, band(EqFilterType::HighShelf, 9000, 0, 0.7));
    eq.setOutputGainDb(0);
    for (int i = 0; i < 4; ++i) eq.process(ch, 2, 1024);
    l = l0; r = r0;
    eq.process(ch, 2, 4096);
    REQUIRE(l == l0);
    REQUIRE(r == r0);
    // Switching everything off returns to the untouched path after the fade.
    for (int b = 0; b < 3; ++b) eq.setBand(b, EqBandSettings{});
    eq.process(ch, 2, 4096);
    REQUIRE(eq.isTransparent());
}

TEST_CASE("EQ switching and fast moves do not click", "[eq]") {
    const double fs = 48000, f = 440;
    const int n = static_cast<int>(fs * 2);
    std::vector<float> y(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i) y[static_cast<std::size_t>(i)] = static_cast<float>(0.5 * std::sin(2 * std::numbers::pi * f * i / fs));
    const double sineStep = 0.5 * 2 * std::numbers::pi * f / fs;
    ParametricEq eq;
    eq.prepare(fs);
    float* ch[1] = {y.data()};
    const int block = 64;
    for (int s = 0, k = 0; s < n; s += block, ++k) {
        // Every 50 ms something changes abruptly: on/off, shape, slope, large jumps of frequency and gain.
        if (k % 37 == 0) {
            const int m = (k / 37) % 6;
            EqBandSettings b = band(EqFilterType::HighPass, 3000, 0, 0.707, 48);
            if (m == 1) b.enabled = false;
            if (m == 2) b = band(EqFilterType::Notch, 440, 0, 8);
            if (m == 3) b = band(EqFilterType::Bell, 440, 18, 0.3);
            if (m == 4) b = band(EqFilterType::Bell, 5000, -18, 6);
            if (m == 5) b = band(EqFilterType::LowShelf, 2000, -24, 0.7);
            eq.setBand(0, b);
        }
        float* c[1] = {ch[0] + s};
        eq.process(c, 1, std::min(block, n - s));
    }
    // The output never moves faster than a full-scale sine of the input frequency boosted by 18 dB.
    std::size_t at = 0;
    for (std::size_t i = 1; i < y.size(); ++i) if (std::abs(y[i] - y[i - 1]) >= maxStep(y) - 1e-9) { at = i; break; }
    INFO("max step " << maxStep(y) << " at " << at << " (block " << at / block << ") vs sine step " << sineStep);
    REQUIRE(maxStep(y) < sineStep * std::pow(10.0, 18.0 / 20.0) * 1.1);
}

TEST_CASE("EQ stays stable under random automation at every rate", "[eq]") {
    std::mt19937 rng(11);
    std::uniform_real_distribution<double> u(0, 1);
    for (double fs : {44100.0, 192000.0}) {
        ParametricEq eq;
        eq.prepare(fs);
        std::vector<float> l(256), r(256);
        double peak = 0;
        for (int blk = 0; blk < 4000; ++blk) {
            for (int b = 0; b < ParametricEq::kMaxBands; ++b) {
                EqBandSettings s;
                s.enabled = u(rng) > 0.2;
                s.type = static_cast<EqFilterType>(static_cast<int>(u(rng) * kNumEqFilterTypes) % kNumEqFilterTypes);
                s.frequencyHz = 10 * std::pow(2200.0, u(rng));
                s.gainDb = -24 + 48 * u(rng);
                s.q = 0.1 * std::pow(180.0, u(rng));
                s.slopeDbPerOct = 12 * (1 + static_cast<int>(u(rng) * 4) % 4);
                if (u(rng) < 0.3) eq.setBand(b, s);
            }
            eq.setOutputGainDb(-24 + 48 * u(rng));
            for (std::size_t i = 0; i < l.size(); ++i) { l[i] = static_cast<float>(0.1 * (2 * u(rng) - 1)); r[i] = l[i]; }
            float* ch[2] = {l.data(), r.data()};
            eq.process(ch, 2, 256);
            for (auto v : l) { REQUIRE(std::isfinite(v)); peak = std::max(peak, static_cast<double>(std::abs(v))); }
        }
        // 8 bands of +24 dB plus +24 dB output could in theory reach ~+200 dB; real peaks stay far below.
        INFO("fs " << fs << " peak " << peak);
        REQUIRE(peak < 1e4);
    }
}

TEST_CASE("EQ CPU cost", "[eq][!benchmark]") {
    const double fs = 48000;
    ParametricEq eq;
    for (int b = 0; b < ParametricEq::kMaxBands; ++b)
        eq.setBand(b, band(b % 2 ? EqFilterType::HighPass : EqFilterType::Bell, 100.0 * (b + 1), 3, 1, 48));
    eq.prepare(fs);
    std::vector<float> l(64, 0.1f), r(64, 0.1f);
    float* ch[2] = {l.data(), r.data()};
    const int blocks = static_cast<int>(fs * 10 / 64);
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < blocks; ++i) {
        if (i % 8 == 0) eq.setBand(0, band(EqFilterType::Bell, 200 + (i % 800), 6, 1)); // keep it gliding
        eq.process(ch, 2, 64);
    }
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("ParametricEq: 8 bands (4 at 48 dB/oct), stereo, 48 kHz, block 64: %.3f %% of one core\n", 100.0 * s / 10.0);
    REQUIRE(s / 10.0 < 0.05);
}

TEST_CASE("EQ shape change ends on the new shape", "[eq]") {
    const double fs = 48000;
    ParametricEq eq;
    eq.prepare(fs);
    eq.setBand(0, band(EqFilterType::Notch, 440, 0, 8));
    REQUIRE(measuredDb(eq, 440, fs) < -40);
    eq.setBand(0, band(EqFilterType::Bell, 440, 18, 0.3));   // fade out, swap, fade in
    REQUIRE(measuredDb(eq, 440, fs) == Catch::Approx(18).margin(0.02));
    eq.setBand(0, band(EqFilterType::HighPass, 440, 0, 0.707, 48));
    REQUIRE(measuredDb(eq, 110, fs) == Catch::Approx(eqBandMagnitudeDb(band(EqFilterType::HighPass, 440, 0, 0.707, 48), 110, fs)).margin(0.05));
    eq.setBand(0, EqBandSettings{});
    REQUIRE(measuredDb(eq, 110, fs) == Catch::Approx(0).margin(1e-6));
    REQUIRE(eq.isTransparent());
}
