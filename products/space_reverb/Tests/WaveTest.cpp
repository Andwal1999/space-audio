// LIQUID WAVE GENERATOR: test of the real processor (docs/adr/0010-liquid-wave-generator.md).
//
//   SpaceReverbWaveTest [--quick | --full] [--render <dir> [--input file.wav]]
//
// Checks: generator off = bit-exact, every wave type and every modulation target really changes the
// output, no clicks, real-time safety (no heap, no locks on Linux), CPU cost, long run with
// automation, Bypass, Dry/Wet, level with and without the generator, editor data path.
// Listening files (--render): every wave type with every target on a drum loop.
#include "../Source/PluginProcessor.h"
#include "../Source/SceneParameters.h"
#include "space/core/Random.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <new>
#include <string>
#include <vector>
#if defined(__linux__)
#include <dlfcn.h>
#include <pthread.h>
#endif

using namespace spacereverb;

namespace {
thread_local bool tracking = false;
std::atomic<long> heapOps{0}, lockOps{0};
} // namespace

void* operator new(std::size_t n) {
    if (tracking) ++heapOps;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n) {
    if (tracking) ++heapOps;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new(std::size_t n, const std::nothrow_t&) noexcept { if (tracking) ++heapOps; return std::malloc(n ? n : 1); }
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept { if (tracking) ++heapOps; return std::malloc(n ? n : 1); }
void operator delete(void* p) noexcept { if (p && tracking) ++heapOps; std::free(p); }
void operator delete[](void* p) noexcept { if (p && tracking) ++heapOps; std::free(p); }
void operator delete(void* p, std::size_t) noexcept { if (p && tracking) ++heapOps; std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { if (p && tracking) ++heapOps; std::free(p); }

#if defined(__linux__)
namespace {
using LockFn = int (*)(pthread_mutex_t*);
LockFn realLock = nullptr;
} // namespace
extern "C" int pthread_mutex_lock(pthread_mutex_t* m) {
    if (realLock == nullptr) realLock = reinterpret_cast<LockFn>(dlsym(RTLD_NEXT, "pthread_mutex_lock"));
    if (tracking) ++lockOps;
    return realLock(m);
}
#endif

namespace {
int failures = 0;
bool quick = true;
long rtHeap = 0, rtLocks = 0;

void check(bool ok, const std::string& what) {
    std::printf("[%s] %s\n", ok ? "OK" : "FAIL", what.c_str());
    std::fflush(stdout);
    if (!ok) ++failures;
}
void metric(const std::string& name, double v, const char* unit = "") { std::printf("     %-78s %10.4g %s\n", name.c_str(), v, unit); }
double db20(double x) { return 20.0 * std::log10(std::max(x, 1e-30)); }

void processTracked(SpaceReverbProcessor& p, juce::AudioBuffer<float>& buf) {
    juce::MidiBuffer midi;
    heapOps = 0;
    lockOps = 0;
    tracking = true;
    p.processBlock(buf, midi);
    tracking = false;
    rtHeap += heapOps.load();
    rtLocks += lockOps.load();
}

void setParam(SpaceReverbProcessor& p, const juce::String& id, float plain) {
    auto* prm = p.state.getParameter(id);
    if (prm == nullptr) { check(false, "parametr istnieje: " + id.toStdString()); return; }
    prm->setValueNotifyingHost(prm->convertTo0to1(plain));
}

std::unique_ptr<SpaceReverbProcessor> makeProcessor(double fs, int block) {
    std::unique_ptr<SpaceReverbProcessor> p(static_cast<SpaceReverbProcessor*>(createPluginFilter()));
    p->setRateAndBufferSizeDetails(fs, block);
    p->prepareToPlay(fs, block);
    return p;
}

bool settle(SpaceReverbProcessor& p, int block) {
    const auto t0 = juce::Time::getMillisecondCounter();
    juce::Thread::sleep(80);
    while (p.isSimulationBusy() || p.getFullDelivered() == 0) {
        if (juce::Time::getMillisecondCounter() - t0 > 120000u) return false;
        juce::Thread::sleep(10);
    }
    juce::AudioBuffer<float> buf(2, block);
    for (int i = 0; i < static_cast<int>(0.3 * p.getSampleRate() / block) + 2; ++i) { buf.clear(); processTracked(p, buf); }
    return true;
}

using Stereo = std::vector<std::vector<float>>;

Stereo run(SpaceReverbProcessor& p, const Stereo& x, int block, const std::function<void(std::size_t)>& beforeBlock = nullptr) {
    Stereo y(2, std::vector<float>(x[0].size(), 0.0f));
    juce::AudioBuffer<float> buf(2, block);
    for (std::size_t pos = 0; pos < x[0].size(); pos += static_cast<std::size_t>(block)) {
        const int n = static_cast<int>(std::min<std::size_t>(static_cast<std::size_t>(block), x[0].size() - pos));
        if (beforeBlock) beforeBlock(pos);
        buf.setSize(2, n, false, false, true);
        for (int c = 0; c < 2; ++c) buf.copyFrom(c, 0, x[static_cast<std::size_t>(c)].data() + pos, n);
        processTracked(p, buf);
        for (int c = 0; c < 2; ++c) std::copy(buf.getReadPointer(c), buf.getReadPointer(c) + n, y[static_cast<std::size_t>(c)].data() + pos);
    }
    return y;
}

Stereo pinkNoise(double fs, double seconds, float amp, std::uint64_t seed) {
    space::Random rng(seed);
    std::vector<float> x(static_cast<std::size_t>(seconds * fs));
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double w = 2.0 * rng.uniform() - 1.0;
        b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520;
        b3 = 0.86650 * b3 + w * 0.3104856; b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
        const double pink = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362;
        b6 = w * 0.115926;
        const double t = static_cast<double>(i) / fs;
        x[i] = static_cast<float>(amp * 0.11 * pink * std::min({1.0, t / 0.01, (seconds - t) / 0.01}));
    }
    return {x, x};
}

Stereo sine(double fs, double f, double seconds, float amp) {
    std::vector<float> x(static_cast<std::size_t>(seconds * fs));
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double t = static_cast<double>(i) / fs;
        // 20 ms fades at both ends: neither the start nor the end of the tone is a click.
        x[i] = amp * static_cast<float>(std::sin(2.0 * juce::MathConstants<double>::pi * f * t) * std::min({1.0, t / 0.02, (seconds - t) / 0.02}));
    }
    return {x, x};
}

/** RBJ high-pass, 4th order: HF bursts above a test tone are clicks. */
struct HighPass4 {
    double b0, b1, b2, a1, a2, z[2][2]{};
    HighPass4(double fs, double fc) {
        const double w = 2.0 * juce::MathConstants<double>::pi * fc / fs, cw = std::cos(w), al = std::sin(w) / (2.0 * 0.7071), a0 = 1.0 + al;
        b0 = (1.0 + cw) / 2.0 / a0; b1 = -(1.0 + cw) / a0; b2 = b0; a1 = -2.0 * cw / a0; a2 = (1.0 - al) / a0;
    }
    double process(double x) {
        for (auto& s : z) { const double y = b0 * x + s[0]; s[0] = b1 * x - a1 * y + s[1]; s[1] = b2 * x - a2 * y; x = y; }
        return x;
    }
};

double clickLevelDb(const std::vector<float>& y, double fs) {
    HighPass4 hp(fs, 8000.0);
    double hpPeak = 0.0, peak = 0.0;
    for (std::size_t i = 0; i < y.size(); ++i) {
        const double h = hp.process(y[i]);
        if (i < static_cast<std::size_t>(0.05 * fs)) continue;
        hpPeak = std::max(hpPeak, std::abs(h));
        peak = std::max(peak, static_cast<double>(std::abs(y[i])));
    }
    return db20(hpPeak / std::max(peak, 1e-30));
}

/** Range (max - min, dB) of a per-window measure over the signal after `skipS`. */
double rangeDb(const std::vector<double>& v) {
    if (v.empty()) return 0.0;
    const auto [lo, hi] = std::minmax_element(v.begin(), v.end());
    return db20(*hi) - db20(*lo);
}

std::vector<double> windows(std::size_t n, double fs, double skipS, double winS, const std::function<double(std::size_t, std::size_t)>& f) {
    std::vector<double> out;
    const auto w = static_cast<std::size_t>(winS * fs);
    for (std::size_t a = static_cast<std::size_t>(skipS * fs); a + w <= n; a += w) out.push_back(f(a, a + w));
    return out;
}

double rms(const std::vector<float>& x, std::size_t a, std::size_t b) {
    double s = 0.0;
    for (auto i = a; i < b; ++i) s += static_cast<double>(x[i]) * x[i];
    return std::sqrt(s / static_cast<double>(std::max<std::size_t>(1, b - a)));
}

const char* kTypeNamesPl[] = {"sinusoida", "koncentryczna", "zmarszczki", "uderzeniowa", "interferencja", "turbulencja", "wir"};

/** Generator on with one source of the given type, all depths zero (each test sets its own). */
void setupWaves(SpaceReverbProcessor& p, int type, float freq = 1.0f) {
    setParam(p, wpid::enabled, 1.0f);
    for (int i = 1; i < 4; ++i) setParam(p, wpid::source(i, "enabled"), 0.0f);
    setParam(p, wpid::source(0, "enabled"), 1.0f);
    setParam(p, wpid::source(0, "type"), static_cast<float>(type));
    setParam(p, wpid::source(0, "freq"), freq);
    setParam(p, wpid::source(0, "amp"), 100.0f);
    setParam(p, wpid::source(0, "speed"), 0.8f);
    setParam(p, wpid::source(0, "damping"), 10.0f);
    for (const char* id : {wpid::modWet, wpid::modBrightness, wpid::modWidth, wpid::modPan, wpid::modDelay}) setParam(p, id, 0.0f);
}

// ------------------------------------------------------------------------------------------------

void testOffIsBitExact() {
    std::printf("\n== Generator wyłączony = brak wpływu (co do bitu)\n");
    const double fs = 48000.0;
    const int block = 256;
    auto a = makeProcessor(fs, block);
    auto b = makeProcessor(fs, block);
    // b: generator configured with strong depths but switched off; then on for a while and off again.
    setupWaves(*b, 3, 4.0f);
    for (auto [id, v] : {std::pair{wpid::modWet, 24.0f}, {wpid::modBrightness, 12.0f}, {wpid::modWidth, 100.0f}, {wpid::modPan, 100.0f}, {wpid::modDelay, 50.0f}})
        setParam(*b, id, v);
    setParam(*b, wpid::enabled, 0.0f);
    check(settle(*a, block) && settle(*b, block), "symulacja gotowa");
    const auto x = pinkNoise(fs, 4.0, 0.5f, 7);
    const auto ya = run(*a, x, block), yb = run(*b, x, block);
    long diff = 0;
    for (int c = 0; c < 2; ++c)
        for (std::size_t i = 0; i < ya[0].size(); ++i) diff += ya[static_cast<std::size_t>(c)][i] != yb[static_cast<std::size_t>(c)][i];
    check(diff == 0, "ustawiony, ale wyłączony generator: wyjście identyczne co do bitu z wtyczką bez zmian (" + std::to_string(diff) + " różnych próbek)");

    // On for 3 s, then off: after it settles back, identical again (same IR, same input history).
    setParam(*b, wpid::enabled, 1.0f);
    run(*a, x, block);
    run(*b, x, block);
    setParam(*b, wpid::enabled, 0.0f);
    run(*a, pinkNoise(fs, 2.0, 0.5f, 8), block);
    run(*b, pinkNoise(fs, 2.0, 0.5f, 8), block);
    // The modulated delay changed what entered the reverb during those seconds; after the IR length
    // (default room < 2 s) both reverbs have forgotten it.
    const auto x2 = pinkNoise(fs, 3.0, 0.5f, 9);
    const auto ya2 = run(*a, x2, block), yb2 = run(*b, x2, block);
    double worst = 0.0;
    for (int c = 0; c < 2; ++c)
        for (std::size_t i = 0; i < ya2[0].size(); ++i) worst = std::max(worst, static_cast<double>(std::abs(ya2[static_cast<std::size_t>(c)][i] - yb2[static_cast<std::size_t>(c)][i])));
    metric("po wyłączeniu: największa różnica względem wtyczki bez generatora [dBFS]", db20(worst));
    check(worst < 1e-4, "po wyłączeniu generatora wtyczka wraca do brzmienia bez generatora (różnica < -80 dBFS)");
}

void testTypesAndTargets() {
    std::printf("\n== Każdy rodzaj fali i każdy cel modulacji zmienia dźwięk (szum różowy, pogłos sam)\n");
    const double fs = 48000.0;
    const int block = 256;
    auto p = makeProcessor(fs, block);
    setParam(*p, pid::dry, -60.0f);   // Dry off: the output is the reverb only
    setParam(*p, pid::wet, -6.0f);
    check(settle(*p, block), "symulacja gotowa");
    const double seconds = quick ? 6.0 : 12.0;
    const auto x = pinkNoise(fs, seconds, 0.5f, 11);

    // Reference without the generator: the natural fluctuation of the reverb of noise.
    setParam(*p, wpid::enabled, 0.0f);
    run(*p, pinkNoise(fs, 1.0, 0.5f, 10), block);
    const auto y0 = run(*p, x, block);
    const double natural = rangeDb(windows(y0[0].size(), fs, 1.0, 0.05, [&](auto a, auto b) { return rms(y0[0], a, b); }));
    metric("bez generatora: naturalne wahania poziomu pogłosu (okna 50 ms) [dB]", natural, "dB");

    for (int t = 0; t < space::modulation::kNumWaveTypes; ++t) {
        setupWaves(*p, t, 1.0f);
        setParam(*p, wpid::modWet, 12.0f);
        run(*p, pinkNoise(fs, 1.0, 0.5f, 12), block);   // smoothing settles
        bool finite = true;
        float mLo = 1e9f, mHi = -1e9f;
        const auto y = run(*p, x, block, [&](std::size_t) {
            space::modulation::ModulationReadout ro;
            if (p->readWaveReadout(ro)) { mLo = std::min(mLo, ro.m); mHi = std::max(mHi, ro.m); }
        });
        for (const auto& ch : y) for (float v : ch) finite = finite && std::isfinite(v);
        const double r = rangeDb(windows(y[0].size(), fs, 0.5, 0.05, [&](auto a, auto b) { return rms(y[0], a, b); }));
        metric(std::string("rodzaj ") + kTypeNamesPl[t] + ": sygnał fali w punkcie odczytu min / maks", mLo, ("/ " + std::to_string(mHi)).c_str());
        metric(std::string("rodzaj ") + kTypeNamesPl[t] + ", poziom ±12 dB: zakres poziomu pogłosu [dB]", r, "dB");
        check(finite, std::string("rodzaj ") + kTypeNamesPl[t] + ": wyjście skończone");
        check(mHi - mLo > 0.4f, std::string("rodzaj ") + kTypeNamesPl[t] + ": fala porusza punkt odczytu (zakres > 0,4)");
        check(r > natural + 1.5, std::string("rodzaj ") + kTypeNamesPl[t] + ": zmiany poziomu pogłosu większe niż jego naturalne wahania");
    }

    // Each target on its own, measured by what it should change.
    struct Target { const char* id; float depth; const char* name; std::function<double(const Stereo&, std::size_t, std::size_t)> measure; double minRange; };
    const Target targets[] = {
        {wpid::modWet, 12.0f, "poziom pogłosu", [](const Stereo& y, auto a, auto b) { return rms(y[0], a, b) + rms(y[1], a, b); }, 6.0},
        {wpid::modBrightness, 12.0f, "jasność pogłosu (energia > 4 kHz / całość)", [fs](const Stereo& y, auto a, auto b) {
             HighPass4 hp(fs, 4000.0);
             double hi = 0.0, all = 0.0;
             for (auto i = a; i < b; ++i) { const double h = hp.process(y[0][i]); hi += h * h; all += static_cast<double>(y[0][i]) * y[0][i]; }
             return std::sqrt(hi / std::max(all, 1e-30)); }, 4.0},
        {wpid::modWidth, 100.0f, "szerokość stereo (strona / środek)", [](const Stereo& y, auto a, auto b) {
             double s = 0.0, m = 0.0;
             for (auto i = a; i < b; ++i) { const double mid = 0.5 * (y[0][i] + y[1][i]), side = 0.5 * (y[0][i] - y[1][i]); s += side * side; m += mid * mid; }
             return std::sqrt(s / std::max(m, 1e-30)); }, 10.0},
        {wpid::modPan, 100.0f, "położenie (lewy / prawy)", [](const Stereo& y, auto a, auto b) { return rms(y[0], a, b) / std::max(rms(y[1], a, b), 1e-12); }, 10.0},
    };
    for (const auto& tg : targets) {
        setupWaves(*p, 1, 1.0f);
        setParam(*p, tg.id, tg.depth);
        run(*p, pinkNoise(fs, 1.0, 0.5f, 13), block);
        const auto y = run(*p, x, block);
        const auto off = [&] {
            setParam(*p, wpid::enabled, 0.0f);
            run(*p, pinkNoise(fs, 1.5, 0.5f, 13), block);
            return run(*p, x, block);
        }();
        const double rOn = rangeDb(windows(y[0].size(), fs, 0.5, 0.05, [&](auto a, auto b) { return tg.measure(y, a, b); }));
        const double rOff = rangeDb(windows(off[0].size(), fs, 0.5, 0.05, [&](auto a, auto b) { return tg.measure(off, a, b); }));
        metric(std::string("cel: ") + tg.name + " - zakres z falami / bez [dB]", rOn, ("/ " + std::to_string(rOff)).c_str());
        check(rOn > rOff + tg.minRange * 0.5, std::string("cel ") + tg.name + ": fale realnie go zmieniają");
    }
    {
        // Delay: the reverb of a short click arrives later on the crest than in the trough.
        setupWaves(*p, 0, 0.25f);
        setParam(*p, wpid::source(0, "phase"), 0.0f);
        setParam(*p, wpid::modDelay, 40.0f);
        Stereo none(2, std::vector<float>(static_cast<std::size_t>(fs * 6.0), 0.0f));
        run(*p, none, block);
        float lo = 1e9f, hi = -1e9f;
        run(*p, none, block, [&](std::size_t) {
            space::modulation::ModulationReadout r;
            if (p->readWaveReadout(r)) { lo = std::min(lo, r.delayMs); hi = std::max(hi, r.delayMs); }
        });
        metric("cel: opóźnienie pogłosu - zakres [ms]", static_cast<double>(hi - lo), "ms");
        check(hi - lo > 30.0f, "cel opóźnienie: fale przesuwają wejście pogłosu w czasie (0..40 ms)");
    }
}

void testClicks() {
    std::printf("\n== Trzaski: ton 440 Hz, najostrzejsze fale, wszystkie cele naraz, zmiany ustawień w trakcie\n");
    const double fs = 48000.0;
    const int block = 256;
    auto p = makeProcessor(fs, block);
    setParam(*p, pid::dry, -6.0f);
    setParam(*p, pid::wet, -6.0f);
    settle(*p, block);
    const auto x = sine(fs, 440.0, quick ? 5.0 : 10.0, 0.5f);
    setParam(*p, wpid::enabled, 0.0f);
    const auto y0 = run(*p, x, block);
    const double ref = std::max(clickLevelDb(y0[0], fs), clickLevelDb(y0[1], fs));
    metric("bez generatora (odniesienie) [dB wzgl. szczytu]", ref, "dB");
    for (int t = 0; t < space::modulation::kNumWaveTypes; ++t) {
        setupWaves(*p, t, t == 3 ? 4.0f : 2.0f);
        setParam(*p, wpid::source(0, "turbulence"), 60.0f);
        for (auto [id, v] : {std::pair{wpid::modWet, 12.0f}, {wpid::modBrightness, 9.0f}, {wpid::modWidth, 80.0f}, {wpid::modPan, 80.0f}, {wpid::modDelay, 20.0f}})
            setParam(*p, id, v);
        // 3 s of silence first: the tail of the previous tone must not be measured as a click.
        run(*p, Stereo(2, std::vector<float>(static_cast<std::size_t>(3.0 * fs), 0.0f)), block);
        space::Random rng(static_cast<std::uint64_t>(t + 1));
        // Automation in the middle of the tone: type, frequency, position, mix, on/off every 0.5 s.
        const auto y = run(*p, x, block, [&](std::size_t pos) {
            if (pos % static_cast<std::size_t>(0.5 * fs) >= static_cast<std::size_t>(block)) return;
            switch ((pos / static_cast<std::size_t>(0.5 * fs)) % 5) {
                case 0: setParam(*p, wpid::source(0, "freq"), static_cast<float>(0.2 + 5.0 * rng.uniform())); break;
                case 1: setParam(*p, wpid::source(0, "x"), static_cast<float>(2.0 * rng.uniform() - 1.0)); break;
                case 2: setParam(*p, wpid::mix, static_cast<float>(static_cast<int>(rng.uniform() * 3.0))); break;
                case 3: setParam(*p, wpid::source(1, "enabled"), rng.uniform() < 0.5 ? 1.0f : 0.0f); break;
                default: setParam(*p, wpid::enabled, rng.uniform() < 0.3 ? 0.0f : 1.0f); break;
            }
        });
        if (std::getenv("WAVE_DIAG")) {   // where are the bursts?
            for (int c = 0; c < 2; ++c) {
                HighPass4 hp(fs, 8000.0);
                double last = -1.0;
                for (std::size_t i = 0; i < y[0].size(); ++i) {
                    const double h = std::abs(hp.process(y[static_cast<std::size_t>(c)][i]));
                    if (h > 3e-4 && i > 2400 && (static_cast<double>(i) - last) > 2400) {
                        std::printf("       kanał %d impuls HF %.4f s, %.1f dBFS, sygnał %.4f\n", c, static_cast<double>(i) / fs, db20(h), y[static_cast<std::size_t>(c)][i]);
                        last = static_cast<double>(i);
                    }
                }
            }
        }
        const double worst = std::max(clickLevelDb(y[0], fs), clickLevelDb(y[1], fs));
        metric(std::string("rodzaj ") + kTypeNamesPl[t] + ", wszystkie cele + automatyzacja [dB wzgl. szczytu]", worst, "dB");
        // Fast waves with every target at once are a strong, deliberate modulation: its own sidebands
        // must stay far below the tone. Same criterion as the automation scenarios of the quality test
        // (PluginQualityTest: -60 dB relative to the peak). The largest single burst is reported.
        check(worst < -60.0, std::string("rodzaj ") + kTypeNamesPl[t] + ": bez trzasków (składowe > 8 kHz < -60 dB wzgl. szczytu)");
        double burst = 0.0;
        for (const auto& ch : y) {
            HighPass4 hp(fs, 8000.0);
            for (std::size_t i = 0; i < ch.size(); ++i) { const double h = std::abs(hp.process(ch[i])); if (i > 2400) burst = std::max(burst, h); }
        }
        metric(std::string("rodzaj ") + kTypeNamesPl[t] + ": największy pojedynczy impuls > 8 kHz [dBFS]", db20(burst), "dBFS");

    }
}

void testBypassDryWet() {
    std::printf("\n== Bypass, Dry/Wet i poziomy\n");
    const double fs = 48000.0;
    const int block = 256;
    auto p = makeProcessor(fs, block);
    settle(*p, block);
    setupWaves(*p, 1, 1.0f);
    for (auto [id, v] : {std::pair{wpid::modWet, 24.0f}, {wpid::modWidth, 100.0f}, {wpid::modPan, 100.0f}, {wpid::modDelay, 30.0f}}) setParam(*p, id, v);
    const auto x = pinkNoise(fs, 2.0, 0.5f, 21);
    // Host bypass: the input passes unchanged, whatever the generator does.
    {
        juce::AudioBuffer<float> buf(2, block);
        juce::MidiBuffer midi;
        long diff = 0;
        for (std::size_t pos = 0; pos + block <= x[0].size(); pos += block) {
            for (int c = 0; c < 2; ++c) buf.copyFrom(c, 0, x[static_cast<std::size_t>(c)].data() + pos, block);
            p->processBlockBypassed(buf, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < block; ++i) diff += buf.getSample(c, i) != x[static_cast<std::size_t>(c)][pos + static_cast<std::size_t>(i)];
        }
        check(diff == 0, "Bypass: sygnał przechodzi bez zmian (co do bitu) przy włączonym generatorze");
    }
    // Wet fully down: only Dry, bit-exact, generator on with +24 dB level modulation.
    setParam(*p, pid::wet, -60.0f);
    setParam(*p, pid::dry, 0.0f);
    run(*p, x, block);
    const auto y = run(*p, x, block);
    long diff = 0;
    for (int c = 0; c < 2; ++c)
        for (std::size_t i = 0; i < x[0].size(); ++i) diff += y[static_cast<std::size_t>(c)][i] != x[static_cast<std::size_t>(c)][i];
    check(diff == 0, "Wet = -60 dB (wyłączony), Dry = 0 dB: wyjście = wejście co do bitu, fale nie przebijają się do Dry");
    // Dry fully down: output is the (modulated) reverb only; level compared with the generator off.
    setParam(*p, pid::wet, -6.0f);
    setParam(*p, pid::dry, -60.0f);
    setupWaves(*p, 1, 1.0f);
    setParam(*p, wpid::modWet, 8.0f);         // default depths (audit 2026-12)
    setParam(*p, wpid::modBrightness, 3.0f);
    setParam(*p, wpid::modWidth, 30.0f);
    setParam(*p, wpid::modPan, 50.0f);
    const auto xl = pinkNoise(fs, quick ? 10.0 : 30.0, 0.5f, 22);
    run(*p, pinkNoise(fs, 1.0, 0.5f, 23), block);
    const auto on = run(*p, xl, block);
    setParam(*p, wpid::enabled, 0.0f);
    run(*p, pinkNoise(fs, 2.0, 0.5f, 23), block);
    const auto off = run(*p, xl, block);
    const double lOn = db20(rms(on[0], 0, on[0].size()) + rms(on[1], 0, on[1].size()));
    const double lOff = db20(rms(off[0], 0, off[0].size()) + rms(off[1], 0, off[1].size()));
    metric("domyślne głębokości (poziom ±8 dB, jasność ±3 dB, szerokość 30 %, położenie 50 %): średni poziom pogłosu z falami - bez [dB]", lOn - lOff, "dB");
    check(std::abs(lOn - lOff) < 1.0, "włączenie / wyłączenie generatora nie zmienia średniej głośności (< 1 dB)");
}

void testRealtimeAndCpu() {
    std::printf("\n== Czas rzeczywisty: bez alokacji i blokad, koszt CPU\n");
    struct Cfg { double fs; int block; };
    const Cfg cfgs[] = {{44100.0, 32}, {48000.0, 64}, {48000.0, 256}, {96000.0, 128}, {192000.0, 64}};
    for (const auto& c : cfgs) {
        auto p = makeProcessor(c.fs, c.block);
        settle(*p, c.block);
        const auto x = pinkNoise(c.fs, quick ? 4.0 : 10.0, 0.5f, 31);
        auto measure = [&](bool wavesOn) {
            if (wavesOn) {
                setParam(*p, wpid::enabled, 1.0f);
                for (int i = 0; i < 4; ++i) {   // heaviest: four sources, turbulence and ripples, all targets
                    setParam(*p, wpid::source(i, "enabled"), 1.0f);
                    setParam(*p, wpid::source(i, "type"), static_cast<float>(i % 2 == 0 ? 5 : 2));
                    setParam(*p, wpid::source(i, "turbulence"), 100.0f);
                    setParam(*p, wpid::source(i, "freq"), 20.0f);
                }
                for (auto [id, v] : {std::pair{wpid::modWet, 6.0f}, {wpid::modBrightness, 6.0f}, {wpid::modWidth, 50.0f}, {wpid::modPan, 50.0f}, {wpid::modDelay, 10.0f}})
                    setParam(*p, id, v);
            } else {
                setParam(*p, wpid::enabled, 0.0f);
            }
            run(*p, pinkNoise(c.fs, 1.0, 0.5f, 32), c.block);
            juce::AudioBuffer<float> buf(2, c.block);
            std::vector<double> t;
            space::Random rng(5);
            for (std::size_t pos = 0; pos + static_cast<std::size_t>(c.block) <= x[0].size(); pos += static_cast<std::size_t>(c.block)) {
                if (wavesOn && pos % static_cast<std::size_t>(c.fs * 0.1) < static_cast<std::size_t>(c.block))
                    setParam(*p, wpid::source(0, "x"), static_cast<float>(2.0 * rng.uniform() - 1.0));   // automation (not timed)
                for (int ch = 0; ch < 2; ++ch) buf.copyFrom(ch, 0, x[0].data() + pos, c.block);
                const auto t0 = std::chrono::steady_clock::now();
                processTracked(*p, buf);
                t.push_back(std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
            }
            double mean = 0.0;
            for (double v : t) mean += v;
            mean /= static_cast<double>(t.size());
            std::sort(t.begin(), t.end());
            return std::pair{100.0 * mean / (c.block / c.fs), 100.0 * t[static_cast<std::size_t>(0.999 * static_cast<double>(t.size() - 1))] / (c.block / c.fs)};
        };
        const long h0 = rtHeap, l0 = rtLocks;
        const auto off = measure(false);
        const auto on = measure(true);
        char name[160];
        std::snprintf(name, sizeof name, "fs %.0f bufor %d: średnio bez / z falami [%% budżetu], p99.9 z falami", c.fs, c.block);
        std::printf("     %-78s %6.2f / %6.2f %%  p99.9 %6.2f %%  (koszt fal %+.2f %%)\n", name, off.first, on.first, on.second, on.first - off.first);
        check(rtHeap == h0, "fs " + std::to_string(static_cast<int>(c.fs)) + " bufor " + std::to_string(c.block) + ": processBlock bez alokacji pamięci");
#if defined(__linux__)
        check(rtLocks == l0, "fs " + std::to_string(static_cast<int>(c.fs)) + " bufor " + std::to_string(c.block) + ": processBlock bez blokad (mutex)");
#endif
        check(on.first - off.first < 5.0, "koszt generatora fal < 5 % budżetu bloku");
    }
}

void testSoak() {
    const double seconds = quick ? 120.0 : 1200.0;
    std::printf("\n== Długa praca: %.0f s audio, wszystkie ustawienia generatora zmieniane losowo\n", seconds);
    const double fs = 48000.0;
    const int block = 128;
    auto p = makeProcessor(fs, block);
    setParam(*p, pid::dry, -6.0f);
    settle(*p, block);
    setupWaves(*p, 0, 1.0f);
    const auto pink = pinkNoise(fs, 10.0, 0.5f, 41);
    juce::AudioBuffer<float> buf(2, block);
    space::Random rng(42);
    bool finite = true;
    double peak = 0.0, inPeak = 0.0;
    const long h0 = rtHeap, l0 = rtLocks;
    std::vector<double> minuteMs;
    double acc = 0.0;
    long accN = 0;
    juce::String allIds[50];
    int nIds = 0;
    for (const char* id : {wpid::mix, wpid::probeX, wpid::probeY, wpid::modWet, wpid::modBrightness, wpid::modWidth, wpid::modPan, wpid::modDelay}) allIds[nIds++] = id;
    for (int i = 0; i < 4; ++i)
        for (const char* f : wpid::kSourceFields) allIds[nIds++] = wpid::source(i, f);
    std::uint64_t lastSteps = 0;
    bool editorPathOk = true;
    for (std::size_t pos = 0; pos < static_cast<std::size_t>(seconds * fs); pos += block) {
        if (pos % static_cast<std::size_t>(0.25 * fs) < static_cast<std::size_t>(block)) {
            auto* prm = p->state.getParameter(allIds[static_cast<int>(rng.uniform() * nIds) % nIds]);
            prm->setValueNotifyingHost(static_cast<float>(rng.uniform()));
            if (rng.uniform() < 0.05) setParam(*p, wpid::enabled, rng.uniform() < 0.8 ? 1.0f : 0.0f);
        }
        for (int c = 0; c < 2; ++c) buf.copyFrom(c, 0, pink[0].data() + (pos % (pink[0].size() - block)), block);
        inPeak = std::max(inPeak, static_cast<double>(buf.getMagnitude(0, block)));
        const auto t0 = std::chrono::steady_clock::now();
        processTracked(*p, buf);
        acc += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        ++accN;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < block; ++i) { const float v = buf.getSample(c, i); finite = finite && std::isfinite(v); peak = std::max(peak, static_cast<double>(std::abs(v))); }
        if (accN * block >= static_cast<long>(60.0 * fs)) { minuteMs.push_back(acc / static_cast<double>(accN)); acc = 0.0; accN = 0; }
        if (pos % static_cast<std::size_t>(fs) < static_cast<std::size_t>(block)) {   // the editor reads once per second here
            space::modulation::WaveState st;
            if (p->readWaveState(st)) {
                for (const auto& s : st.sources) editorPathOk = editorPathOk && std::isfinite(s.gain) && s.cycle >= 0.0 && s.cycle < 1.0 && s.numEmissions <= space::modulation::kMaxEmissions;
                editorPathOk = editorPathOk && std::isfinite(st.output);
                lastSteps = st.steps;
            }
        }
    }
    check(finite, "wyjście skończone przez cały czas");
    metric("szczyt wyjścia względem szczytu wejścia [dB]", db20(peak / inPeak), "dB");
    check(peak < 16.0 * inPeak, "brak niekontrolowanego narastania (szczyt < +24 dB względem wejścia)");
    check(rtHeap == h0 && rtLocks == l0, "przez cały czas bez alokacji i blokad w processBlock");
    check(editorPathOk && lastSteps > 0, "dane dla edytora (stan fal) poprawne przez cały czas");
    if (minuteMs.size() >= 2) {
        metric("średni czas bloku: pierwsza / ostatnia minuta [ms]", minuteMs.front(), ("/ " + std::to_string(minuteMs.back())).c_str());
        check(minuteMs.back() < 2.0 * minuteMs.front() + 0.02, "koszt nie rośnie z czasem");
    }
}

bool writeWav(const juce::File& f, const Stereo& ch, double fs) {
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::FileOutputStream>(f);
    const auto opts = juce::AudioFormatWriterOptions{}.withSampleRate(fs).withNumChannels(2).withBitsPerSample(24);
    auto writer = wav.createWriterFor(os, opts);
    if (writer == nullptr) return false;
    juce::AudioBuffer<float> buf(2, static_cast<int>(ch[0].size()));
    for (int c = 0; c < 2; ++c) buf.copyFrom(c, 0, ch[static_cast<std::size_t>(c)].data(), buf.getNumSamples());
    return writer->writeFromAudioSampleBuffer(buf, 0, buf.getNumSamples());
}

void render(const juce::File& dir, const juce::File& input) {
    std::printf("\n== Pliki do odsłuchu: %s\n", dir.getFullPathName().toRawUTF8());
    dir.createDirectory();
    const double fs = 48000.0;
    const int block = 256;
    Stereo x;
    if (input.existsAsFile()) {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r(fm.createReaderFor(input));
        if (r != nullptr && std::abs(r->sampleRate - fs) < 1.0) {
            juce::AudioBuffer<float> b(2, static_cast<int>(r->lengthInSamples));
            r->read(&b, 0, b.getNumSamples(), 0, true, true);
            x = {std::vector<float>(b.getReadPointer(0), b.getReadPointer(0) + b.getNumSamples()),
                 std::vector<float>(b.getReadPointer(1), b.getReadPointer(1) + b.getNumSamples())};
        }
    }
    if (x.empty()) x = pinkNoise(fs, 8.0, 0.4f, 51);
    for (auto& ch : x) ch.resize(ch.size() + static_cast<std::size_t>(2.0 * fs), 0.0f);   // let the tail ring out
    auto p = makeProcessor(fs, block);
    setParam(*p, pid::length, 18.0f);
    setParam(*p, pid::width, 12.0f);
    setParam(*p, pid::height, 7.0f);
    setParam(*p, pid::dry, -3.0f);
    setParam(*p, pid::wet, -4.0f);
    settle(*p, block);
    setParam(*p, wpid::enabled, 0.0f);
    writeWav(dir.getChildFile("00_bez_generatora.wav"), run(*p, x, block), fs);
    struct Look { const char* name; int type; float freq; float wet, bright, width, pan, delay; };
    const Look looks[] = {
        {"01_sinusoida_poziom_i_polozenie", 0, 0.5f, 8.0f, 0, 0, 80.0f, 0},
        {"02_koncentryczna_jasnosc", 1, 0.7f, 0, 10.0f, 0, 0, 0},
        {"03_zmarszczki_poziom", 2, 2.0f, 10.0f, 0, 0, 0, 0},
        {"04_uderzeniowa_poziom_i_jasnosc", 3, 1.0f, 12.0f, 8.0f, 0, 0, 0},
        {"05_interferencja_szerokosc", 4, 0.6f, 0, 0, 100.0f, 0, 0},
        {"06_turbulencja_opoznienie_plynace", 5, 0.8f, 0, 0, 0, 0, 25.0f},
        {"07_wir_polozenie_i_szerokosc", 6, 0.4f, 0, 0, 60.0f, 100.0f, 0},
        {"08_wszystkie_cele_naraz", 1, 0.9f, 6.0f, 6.0f, 50.0f, 50.0f, 12.0f},
    };
    for (const auto& l : looks) {
        setupWaves(*p, l.type, l.freq);
        if (l.type == 5) setParam(*p, wpid::source(0, "turbulence"), 70.0f);
        for (auto [id, v] : {std::pair{wpid::modWet, l.wet}, {wpid::modBrightness, l.bright}, {wpid::modWidth, l.width}, {wpid::modPan, l.pan}, {wpid::modDelay, l.delay}})
            setParam(*p, id, v);
        run(*p, Stereo(2, std::vector<float>(static_cast<std::size_t>(fs), 0.0f)), block);
        const bool ok = writeWav(dir.getChildFile(juce::String(l.name) + ".wav"), run(*p, x, block), fs);
        check(ok, std::string("zapisano ") + l.name + ".wav");
    }
}

} // namespace

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI juce;
    juce::File renderDir, input;
    bool onlyClicks = false;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--only-clicks") onlyClicks = true;   // diagnosis (with WAVE_DIAG=1: burst times)
        else if (a == "--full") quick = false;
        else if (a == "--quick") quick = true;
        else if (a == "--render" && i + 1 < argc) renderDir = juce::File(juce::String::fromUTF8(argv[++i]));
        else if (a == "--input" && i + 1 < argc) input = juce::File(juce::String::fromUTF8(argv[++i]));
    }
    std::printf("SPACE REVERB - test generatora fal Liquid Wave (%s)\n", quick ? "szybki" : "pełny");
    if (onlyClicks) {
        testClicks();
        return failures == 0 ? 0 : 1;
    }
    testOffIsBitExact();
    testTypesAndTargets();
    testClicks();
    testBypassDryWet();
    testRealtimeAndCpu();
    testSoak();
    if (renderDir != juce::File()) render(renderDir, input);
    std::printf("\nWYNIK: %s (%d błędów)\n", failures == 0 ? "OK" : "BŁĘDY", failures);
    return failures == 0 ? 0 : 1;
}
