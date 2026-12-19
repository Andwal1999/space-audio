// LIQUID WAVE GENERATOR: every wave type, mixing, smoothness (no jumps), neutrality when off,
// the modulated reverb stages and long-run stability (docs/adr/0010-liquid-wave-generator.md).
#include "space/modulation/WaveField.h"
#include "space/modulation/WaveModulator.h"
#include "catch_amalgamated.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

using namespace space::modulation;
using Catch::Approx;

namespace {
constexpr double kFs = 48000.0;
constexpr float kDt = WaveModulator::kControlInterval / 48000.0f;

WaveSettings oneSource(WaveType type, float freq = 1.0f, float speed = 0.6f) {
    WaveSettings s;
    s.enabled = true;
    s.sources[0].enabled = true;
    s.sources[0].type = type;
    s.sources[0].frequencyHz = freq;
    s.sources[0].speed = speed;
    s.sources[0].amplitude = 1.0f;
    s.sources[0].damping = 0.1f;
    s.sources[0].x = -0.5f;
    s.sources[0].y = 0.0f;
    s.probeX = 0.3f;
    s.probeY = 0.1f;
    return s;
}

struct Run { float minV = 1e9f, maxV = -1e9f, maxStep = 0.0f; double meanAbs = 0.0; bool finite = true; };

Run run(WaveGenerator& g, const WaveSettings& s, double seconds) {
    Run r;
    float prev = g.state().output;
    const auto steps = static_cast<long>(seconds / kDt);
    for (long i = 0; i < steps; ++i) {
        const float v = g.step(s, kDt);
        r.finite = r.finite && std::isfinite(v);
        r.minV = std::min(r.minV, v);
        r.maxV = std::max(r.maxV, v);
        r.maxStep = std::max(r.maxStep, std::fabs(v - prev));
        r.meanAbs += std::fabs(v);
        prev = v;
    }
    r.meanAbs /= static_cast<double>(steps);
    return r;
}

const char* typeName(int t) {
    static const char* n[] = {"sine", "circular", "ripple", "shockwave", "interference", "turbulence", "vortex"};
    return n[t];
}
} // namespace

TEST_CASE("Every wave type moves the probe, stays in -1..1 and has no jumps", "[wave]") {
    for (int t = 0; t < kNumWaveTypes; ++t) {
        INFO(typeName(t));
        for (const float turb : {0.0f, 0.8f}) {
            auto s = oneSource(static_cast<WaveType>(t));
            s.sources[0].turbulence = turb;
            WaveGenerator g;
            g.reset(s);
            const auto r = run(g, s, 12.0);
            CHECK(r.finite);
            CHECK(r.minV >= -1.0f);
            CHECK(r.maxV <= 1.0f);
            CHECK(r.maxV - r.minV > 0.1f);   // really modulates
            CHECK(r.meanAbs > 0.005);
            // At 1 Hz the fastest legitimate change is a shock front rising in 4 ms: < 0.2 per 0.67 ms step.
            CHECK(r.maxStep < 0.2f);
        }
    }
}

TEST_CASE("Wave types differ from each other", "[wave]") {
    std::vector<std::vector<float>> traces;
    for (int t = 0; t < kNumWaveTypes; ++t) {
        auto s = oneSource(static_cast<WaveType>(t));
        WaveGenerator g;
        g.reset(s);
        std::vector<float> tr;
        for (int i = 0; i < 6000; ++i) tr.push_back(g.step(s, kDt));
        traces.push_back(tr);
    }
    for (int a = 0; a < kNumWaveTypes; ++a)
        for (int b = a + 1; b < kNumWaveTypes; ++b) {
            double d = 0.0;
            for (std::size_t i = 0; i < traces[0].size(); ++i) d += std::fabs(traces[a][i] - traces[b][i]);
            INFO(typeName(a) << " vs " << typeName(b));
            CHECK(d / static_cast<double>(traces[0].size()) > 0.02);
        }
}

TEST_CASE("Frequency sets the oscillation rate at the probe", "[wave]") {
    for (const float f : {0.5f, 2.0f, 5.0f}) {
        auto s = oneSource(WaveType::Circular, f, 1.0f);
        s.sources[0].damping = 0.0f;
        WaveGenerator g;
        g.reset(s);
        int crossings = 0;
        float prev = g.state().output;
        const double seconds = 10.0;
        for (long i = 0; i < static_cast<long>(seconds / kDt); ++i) {
            const float v = g.step(s, kDt);
            if (prev <= 0.0f && v > 0.0f) ++crossings;
            prev = v;
        }
        INFO("f = " << f);
        CHECK(crossings == Approx(f * seconds).margin(1.0));
    }
}

TEST_CASE("Speed delays the wave between two points (propagation)", "[wave]") {
    // The same circular wave read at two distances: the far point lags by distance / speed.
    auto s = oneSource(WaveType::Circular, 1.0f, 0.5f);
    s.sources[0].damping = 0.0f;
    s.sources[0].x = 0.0f;
    WaveGenerator g;
    g.reset(s);
    std::vector<float> nearV, farV;
    for (int i = 0; i < 30000; ++i) {
        g.step(s, kDt);
        nearV.push_back(evaluateField(g.state(), 0.2f, 0.0f));
        farV.push_back(evaluateField(g.state(), 0.45f, 0.0f));
    }
    // Find the lag that best aligns the shapes (they differ in level by the spreading only).
    int best = 0;
    double bestC = -1e9;
    for (int lag = 0; lag < 1500; ++lag) {
        double c = 0.0;
        for (std::size_t i = 2000; i + 1500 < nearV.size(); ++i) c += nearV[i] * farV[i + static_cast<std::size_t>(lag)];
        if (c > bestC) { bestC = c; best = lag; }
    }
    CHECK(best * kDt == Approx(0.25 / 0.5).margin(0.01));
}

TEST_CASE("Disabled generator and silent sources give exactly zero", "[wave]") {
    auto s = oneSource(WaveType::Vortex);
    s.enabled = false;
    WaveGenerator g;
    g.reset(s);
    for (int i = 0; i < 1000; ++i) REQUIRE(g.step(s, kDt) == 0.0f);
    s.enabled = true;
    s.sources[0].enabled = false;
    g.reset(s);
    for (int i = 0; i < 1000; ++i) REQUIRE(g.step(s, kDt) == 0.0f);
}

TEST_CASE("Mixing: several independent sources superpose, multiply or compete", "[wave]") {
    WaveSettings s = oneSource(WaveType::Circular, 0.7f);
    s.sources[1] = s.sources[0];
    s.sources[1].type = WaveType::Sine;
    s.sources[1].frequencyHz = 1.9f;
    s.sources[1].x = 0.6f;
    s.sources[1].y = -0.6f;
    s.sources[0].amplitude = s.sources[1].amplitude = 0.4f;
    WaveGenerator g;
    g.reset(s);
    for (int i = 0; i < 3000; ++i) {
        g.step(s, kDt);
        const auto& st = g.state();
        const float a = evaluateSource(st, 0, st.probeX, st.probeY), b = evaluateSource(st, 1, st.probeX, st.probeY);
        REQUIRE(st.output == Approx(a + b).margin(1e-6));   // |a + b| <= 0.8: plain superposition
    }
    s.mix = MixMode::Product;
    g.reset(s);
    for (int i = 0; i < 3000; ++i) {
        g.step(s, kDt);
        const auto& st = g.state();
        const float a = evaluateSource(st, 0, st.probeX, st.probeY), b = evaluateSource(st, 1, st.probeX, st.probeY);
        const float expected = (0.6f + a) * (0.6f + b) * (1.0f - 0.6f * 0.6f);
        REQUIRE(st.output == Approx(expected).margin(1e-5));
    }
    s.mix = MixMode::Strongest;
    g.reset(s);
    for (int i = 0; i < 3000; ++i) {
        g.step(s, kDt);
        const auto& st = g.state();
        const float a = evaluateSource(st, 0, st.probeX, st.probeY), b = evaluateSource(st, 1, st.probeX, st.probeY);
        REQUIRE(std::fabs(st.output) <= std::max(std::fabs(a), std::fabs(b)) + 1e-6f);
    }
}

TEST_CASE("Changing any setting while running never makes a jump", "[wave]") {
    auto s = oneSource(WaveType::Circular, 2.0f, 0.8f);
    s.sources[1] = s.sources[0];
    s.sources[1].x = 0.7f;
    WaveGenerator g;
    g.reset(s);
    float prev = g.step(s, kDt), maxStep = 0.0f;
    int stage = 0;
    auto go = [&](int n) {
        float stageMax = 0.0f;
        for (int i = 0; i < n; ++i) {
            const float v = g.step(s, kDt);
            stageMax = std::max(stageMax, std::fabs(v - prev));
            prev = v;
        }
        UNSCOPED_INFO("change " << stage++ << ": largest step " << stageMax);
        maxStep = std::max(maxStep, stageMax);
    };
    go(3000);
    const float baseline = maxStep;
    // Each change at once, the worst way: type, frequency x10, speed, phase half a turn, position, mix mode, off/on.
    s.sources[0].type = WaveType::Vortex; go(1500);
    s.sources[0].frequencyHz = 0.2f; go(1500);
    s.sources[0].speed = 3.0f; go(1500);
    s.sources[0].phase = 0.5f; go(1500);
    s.sources[0].x = 0.9f; s.sources[0].y = 0.9f; go(1500);
    s.mix = MixMode::Strongest; go(1500);
    s.sources[1].enabled = false; go(1500);
    s.probeX = -0.9f; go(1500);
    s.enabled = false; go(3000);
    INFO("baseline " << baseline << " worst " << maxStep);
    CHECK(maxStep < std::max(0.06f, 2.0f * baseline));
    CHECK(std::fabs(prev) < 1e-3f);   // off: back to zero, smoothly
}

TEST_CASE("Long run: one simulated hour stays finite, bounded and periodic-safe", "[wave][soak]") {
    WaveSettings s;
    s.enabled = true;
    for (int i = 0; i < kMaxWaveSources; ++i) {
        auto& src = s.sources[static_cast<std::size_t>(i)];
        src.enabled = true;
        src.type = static_cast<WaveType>((i * 2 + 1) % kNumWaveTypes);
        src.frequencyHz = 0.3f + 3.1f * static_cast<float>(i);
        src.speed = 0.2f + 0.7f * static_cast<float>(i);
        src.turbulence = 0.25f * static_cast<float>(i);
        src.amplitude = 0.6f;
        src.x = 0.5f * static_cast<float>(i) - 0.7f;
    }
    WaveGenerator g;
    g.reset(s);
    const float dt = 0.01f;
    float worst = 0.0f;
    for (long i = 0; i < static_cast<long>(3600.0f / dt); ++i) {
        if (i % 30000 == 0) {   // every 5 minutes another type mix
            for (int k = 0; k < kMaxWaveSources; ++k) s.sources[static_cast<std::size_t>(k)].type = static_cast<WaveType>((k + i / 30000) % kNumWaveTypes);
        }
        const float v = g.step(s, dt);
        REQUIRE(std::isfinite(v));
        worst = std::max(worst, std::fabs(v));
    }
    CHECK(worst <= 1.0f);
    for (const auto& src : g.state().sources) {
        CHECK(src.cycle >= 0.0);
        CHECK(src.cycle < 1.0);
        CHECK(src.flow < 256.0f);
        CHECK(src.numEmissions <= kMaxEmissions);
    }
}

TEST_CASE("Gradient noise is periodic (no seam when its clocks wrap)", "[wave]") {
    for (float x = -3.0f; x < 3.0f; x += 0.37f)
        for (float z = 0.0f; z < 5.0f; z += 0.53f) REQUIRE(gradientNoise(x, 0.3f, z) == Approx(gradientNoise(x + 256.0f, 0.3f, z + 256.0f)).margin(1e-4));
}

// ---- modulated reverb stages

namespace {
struct Block { std::vector<float> mono, l, r; };

void processSeconds(WaveModulator& m, double seconds, Block& b, const std::function<void(int, float*, float*, float*)>& gen,
                    const std::function<void(int, const float*, const float*, const float*)>& check, int block = 256) {
    b.mono.resize(static_cast<std::size_t>(block));
    b.l.resize(b.mono.size());
    b.r.resize(b.mono.size());
    const long blocks = static_cast<long>(seconds * kFs / block);
    for (long k = 0; k < blocks; ++k) {
        gen(static_cast<int>(k), b.mono.data(), b.l.data(), b.r.data());
        m.processInput(b.mono.data(), block);
        m.processWet(b.l.data(), b.r.data(), block);
        check(static_cast<int>(k), b.mono.data(), b.l.data(), b.r.data());
    }
}
} // namespace

TEST_CASE("Generator off: the modulator is bit-exact neutral", "[wave][modulator]") {
    WaveModulator m;
    WaveSettings s = oneSource(WaveType::Circular);
    s.enabled = false;
    ModulationDepths d{12.0f, 6.0f, 1.0f, 1.0f, 20.0f};
    m.setSettings(s, d);
    m.prepare(kFs, 256);
    CHECK_FALSE(m.isActive());
    Block b;
    int mismatches = 0;
    processSeconds(m, 2.0, b,
        [](int k, float* mono, float* l, float* r) {
            for (int i = 0; i < 256; ++i) { mono[i] = std::sin(0.01f * static_cast<float>(k * 256 + i)); l[i] = 0.5f * mono[i]; r[i] = -0.25f * mono[i]; }
        },
        [&](int k, const float* mono, const float* l, const float* r) {
            for (int i = 0; i < 256; ++i) {
                const float x = std::sin(0.01f * static_cast<float>(k * 256 + i));
                if (mono[i] != x || l[i] != 0.5f * x || r[i] != -0.25f * x) ++mismatches;
            }
        });
    CHECK(mismatches == 0);
}

TEST_CASE("Switching the generator off returns to bit-exact neutral, smoothly", "[wave][modulator]") {
    WaveModulator m;
    WaveSettings s = oneSource(WaveType::Circular, 3.0f);
    ModulationDepths d{12.0f, 6.0f, 0.8f, 0.8f, 20.0f};
    m.setSettings(s, d);
    m.prepare(kFs, 128);
    Block b;
    float prevL = 0.5f, maxJump = 0.0f;
    auto gen = [](int, float* mono, float* l, float* r) { std::fill(mono, mono + 128, 0.5f); std::fill(l, l + 128, 0.5f); std::fill(r, r + 128, 0.5f); };
    auto watch = [&](int, const float*, const float* l, const float*) {
        for (int i = 0; i < 128; ++i) { maxJump = std::max(maxJump, std::fabs(l[i] - prevL)); prevL = l[i]; }
    };
    processSeconds(m, 2.0, b, gen, watch, 128);
    CHECK(m.isActive());
    s.enabled = false;
    m.setSettings(s, d);
    processSeconds(m, 3.0, b, gen, watch, 128);
    CHECK_FALSE(m.isActive());
    // A DC input through a modulated gain: the largest sample step stays tiny (no click).
    CHECK(maxJump < 0.01f);
    int mismatches = 0;
    processSeconds(m, 0.5, b, gen, [&](int, const float* mono, const float* l, const float* r) {
        for (int i = 0; i < 128; ++i) if (mono[i] != 0.5f || l[i] != 0.5f || r[i] != 0.5f) ++mismatches;
    }, 128);
    CHECK(mismatches == 0);
}

TEST_CASE("Each modulation target follows the wave with the set depth", "[wave][modulator]") {
    struct Case { const char* name; ModulationDepths d; };
    const Case cases[] = {
        {"wet", {6.0f, 0, 0, 0, 0}}, {"brightness", {0, 9.0f, 0, 0, 0}}, {"width", {0, 0, 1.0f, 0, 0}},
        {"pan", {0, 0, 0, 1.0f, 0}}, {"delay", {0, 0, 0, 0, 10.0f}}};
    for (const auto& c : cases) {
        INFO(c.name);
        WaveModulator m;
        WaveSettings s = oneSource(WaveType::Sine, 1.0f);
        s.sources[0].damping = 0.0f;
        m.setSettings(s, c.d);
        m.prepare(kFs, 512);
        Block b;
        ModulationReadout lo{}, hi{};
        lo.m = 1e9f;
        hi.m = -1e9f;
        processSeconds(m, 6.0, b,
            [](int, float* mono, float* l, float* r) { for (int i = 0; i < 512; ++i) { mono[i] = 0.0f; l[i] = 0.3f; r[i] = 0.1f; } },
            [&](int k, const float*, const float*, const float*) {
                if (k < 200) return;   // depth smoothing settled
                const auto ro = m.readout();
                if (ro.m < lo.m) lo = ro;
                if (ro.m > hi.m) hi = ro;
            }, 512);
        CHECK(hi.m > 0.8f);
        CHECK(lo.m < -0.8f);
        if (std::string(c.name) == "wet") {
            // +-6 dB around a fixed offset that keeps the mean power of the reverb (audit 2026-12):
            // for a sinusoidal wave of peak |m| ~ 1 the offset is -10 log10 I0(6 ln10 / 10) = -1.73 dB.
            CHECK(hi.wetDb - lo.wetDb == Approx(6.0f * (hi.m - lo.m)).margin(0.3));
            CHECK(0.5f * (hi.wetDb + lo.wetDb) == Approx(-1.73f).margin(0.15));
        }
        if (std::string(c.name) == "brightness") CHECK(hi.brightnessDb == Approx(9.0f * hi.m).margin(0.3));
        if (std::string(c.name) == "width") { CHECK(hi.width == Approx(1.0f + hi.m).margin(0.05)); CHECK(lo.width == Approx(1.0f + lo.m).margin(0.05)); }
        if (std::string(c.name) == "pan") { CHECK(hi.pan == Approx(hi.m).margin(0.05)); CHECK(lo.pan == Approx(lo.m).margin(0.05)); }
        if (std::string(c.name) == "delay") { CHECK(hi.delayMs == Approx(5.0f * (1.0f + hi.m)).margin(0.5)); CHECK(lo.delayMs < 1.0f); }
    }
}

TEST_CASE("Pan is equal power, width keeps the mid, brightness keeps the lows", "[wave][modulator]") {
    // Static checks through a very slow wave held near its peak.
    WaveModulator m;
    WaveSettings s = oneSource(WaveType::Sine, 0.01f);
    s.sources[0].phase = 0.25f;   // sin = 1 at the start
    s.probeX = s.sources[0].x;    // read at the source: no spatial phase
    s.probeY = s.sources[0].y;
    s.sources[0].damping = 0.0f;
    m.setSettings(s, ModulationDepths{0, 0, 0, 1.0f, 0});
    m.prepare(kFs, 256);
    Block b;
    float lastL = 0, lastR = 0;
    processSeconds(m, 1.0, b, [](int, float* mono, float* l, float* r) { for (int i = 0; i < 256; ++i) { mono[i] = 0; l[i] = 1; r[i] = 1; } },
                   [&](int, const float*, const float* l, const float* r) { lastL = l[255]; lastR = r[255]; });
    // Fully right at m ~ 1: left silent, right sqrt(2) (power of the two channels kept).
    CHECK(lastL == Approx(0.0f).margin(0.04));   // m peaks at ~0.98 (soft knee of the mix)
    CHECK(lastL * lastL + lastR * lastR == Approx(2.0f).margin(0.01));
}

TEST_CASE("Modulated delay: pitch wobble limited, no clicks on a sine", "[wave][modulator]") {
    WaveModulator m;
    WaveSettings s = oneSource(WaveType::Shockwave, 4.0f, 2.0f);   // the sharpest wave
    m.setSettings(s, ModulationDepths{0, 0, 0, 0, 50.0f});
    m.prepare(kFs, 256);
    Block b;
    double phase = 0.0;
    float prev = 0.0f, prev2 = 0.0f, worst = 0.0f;
    long n = 0;
    processSeconds(m, 5.0, b,
        [&](int, float* mono, float* l, float* r) {
            for (int i = 0; i < 256; ++i) { mono[i] = static_cast<float>(std::sin(phase)); phase += 2.0 * 3.14159265358979323846 * 440.0 / kFs; l[i] = r[i] = 0; }
        },
        [&](int, const float* mono, const float*, const float*) {
            for (int i = 0; i < 256; ++i, ++n) {
                // A step (click) shows as a sample difference larger than a 440 Hz sine can make,
                // 2 pi 440 / fs, raised by at most 10 % pitch (slew limit of the delay).
                if (n > 2) worst = std::max(worst, std::fabs(mono[i] - prev));
                prev2 = prev;
                prev = mono[i];
            }
        });
    const float bound = static_cast<float>(2.0 * 3.14159265358979323846 * 440.0 / kFs * 1.1) * 1.01f;
    INFO("worst sample difference " << worst << " bound " << bound);
    CHECK(worst < bound);
}
