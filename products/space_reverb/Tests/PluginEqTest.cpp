// SPACE REVERB: test of the input and reverb equalizers in the real processor. Headless.
//
//   SpaceReverbEqTest [--quick | --full]
//
// Checks: EQ off / flat is bit-transparent (levels unchanged), the input EQ shapes dry and reverb
// feed exactly as the drawn curve, the reverb EQ changes only the wet signal and never restarts the
// simulation, switching and automation without clicks, host bypass, analyser taps, real-time
// safety (no heap use, on Linux no mutex locks in processBlock), CPU cost, long run stability.
#include "../Source/PluginProcessor.h"
#include "../Source/SceneParameters.h"
#include "../Source/eq/EqParameters.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <new>
#include <random>
#include <string>
#include <thread>
#include <vector>
#if defined(__linux__)
#include <dlfcn.h>
#include <pthread.h>
#endif

using namespace spacereverb;
using space::render::EqFilterType;

// ---- real-time probes (same as SpaceReverbQualityTest): heap and mutex use inside processBlock.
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
static constexpr bool kLockProbe = true;
#else
static constexpr bool kLockProbe = false;
#endif

namespace {
int failures = 0;
bool quick = true;
long rtHeap = 0, rtLocks = 0, rtBlocks = 0;

void check(bool ok, const std::string& what) {
    std::printf("[%s] %s\n", ok ? "OK" : "FAIL", what.c_str());
    std::fflush(stdout);
    if (!ok) ++failures;
}
void metric(const std::string& name, double v, const std::string& limit = "") {
    std::printf("     %-78s %10.4g   %s\n", name.c_str(), v, limit.c_str());
}
double db20(double x) { return 20.0 * std::log10(std::max(x, 1e-30)); }

void processTracked(SpaceReverbProcessor& p, juce::AudioBuffer<float>& buf) {
    juce::MidiBuffer midi;
    heapOps = 0; lockOps = 0;
    tracking = true;
    p.processBlock(buf, midi);
    tracking = false;
    rtHeap += heapOps.load();
    rtLocks += lockOps.load();
    ++rtBlocks;
}

void setParam(SpaceReverbProcessor& p, const juce::String& id, float plain) {
    auto* prm = p.state.getParameter(id);
    if (prm == nullptr) { check(false, "parametr istnieje: " + id.toStdString()); return; }
    prm->setValueNotifyingHost(prm->convertTo0to1(plain));
}
void setBand(SpaceReverbProcessor& p, eq::Target t, int b, bool on, EqFilterType type, float f, float g, float q, int slopeIndex = 0) {
    setParam(p, eq::id(t, b, "type"), static_cast<float>(type));
    setParam(p, eq::id(t, b, "freq"), f);
    setParam(p, eq::id(t, b, "gain"), g);
    setParam(p, eq::id(t, b, "q"), q);
    setParam(p, eq::id(t, b, "slope"), static_cast<float>(slopeIndex));
    setParam(p, eq::id(t, b, "on"), on ? 1.0f : 0.0f);
}
void resetEq(SpaceReverbProcessor& p) {
    for (auto* prm : p.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*>(prm); rp && eq::isEqParameter(rp->getParameterID()))
            rp->setValueNotifyingHost(rp->getDefaultValue());
}

std::unique_ptr<SpaceReverbProcessor> makeProcessor(double fs, int block) {
    std::unique_ptr<SpaceReverbProcessor> p(static_cast<SpaceReverbProcessor*>(createPluginFilter()));
    p->setRateAndBufferSizeDetails(fs, block);
    p->prepareToPlay(fs, block);
    return p;
}

bool settle(SpaceReverbProcessor& p, int block, int timeoutMs = 120000) {
    const auto t0 = juce::Time::getMillisecondCounter();
    juce::Thread::sleep(80);
    while (p.isSimulationBusy() || p.getFullDelivered() == 0) {
        if (juce::Time::getMillisecondCounter() - t0 > static_cast<juce::uint32>(timeoutMs)) return false;
        juce::Thread::sleep(10);
    }
    juce::AudioBuffer<float> buf(2, block);
    const int n = static_cast<int>(0.3 * p.getSampleRate() / block) + 2;
    for (int i = 0; i < n; ++i) { buf.clear(); processTracked(p, buf); }
    return true;
}

/** Stereo signal (L, R) through the processor, block by block. */
std::array<std::vector<float>, 2> run(SpaceReverbProcessor& p, const std::array<std::vector<float>, 2>& x, int block,
                                      const std::function<void(std::size_t)>& beforeBlock = nullptr) {
    const std::size_t len = x[0].size();
    std::array<std::vector<float>, 2> y{std::vector<float>(len), std::vector<float>(len)};
    juce::AudioBuffer<float> buf(2, block);
    for (std::size_t pos = 0; pos < len; pos += static_cast<std::size_t>(block)) {
        const int n = static_cast<int>(std::min<std::size_t>(static_cast<std::size_t>(block), len - pos));
        if (beforeBlock) beforeBlock(pos);
        buf.setSize(2, n, false, false, true);
        for (int c = 0; c < 2; ++c) std::copy_n(x[static_cast<std::size_t>(c)].data() + pos, n, buf.getWritePointer(c));
        processTracked(p, buf);
        for (int c = 0; c < 2; ++c) std::copy_n(buf.getReadPointer(c), n, y[static_cast<std::size_t>(c)].data() + pos);
    }
    return y;
}

std::array<std::vector<float>, 2> noise(double fs, double seconds, float amp, unsigned seed) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> u(-amp, amp);
    const auto n = static_cast<std::size_t>(fs * seconds);
    std::array<std::vector<float>, 2> x{std::vector<float>(n), std::vector<float>(n)};
    for (std::size_t i = 0; i < n; ++i) { x[0][i] = u(rng); x[1][i] = u(rng); }
    return x;
}
std::array<std::vector<float>, 2> sine(double fs, double f, double seconds, float amp) {
    const auto n = static_cast<std::size_t>(fs * seconds);
    std::array<std::vector<float>, 2> x{std::vector<float>(n), std::vector<float>(n)};
    for (std::size_t i = 0; i < n; ++i) x[0][i] = x[1][i] = static_cast<float>(amp * std::sin(2 * juce::MathConstants<double>::pi * f * static_cast<double>(i) / fs));
    return x;
}

/** Gain in dB at f between input and output sine (projection over the last half). */
double sineGainDb(const std::vector<float>& x, const std::vector<float>& y, double f, double fs) {
    const std::size_t start = x.size() / 2;
    const auto periods = static_cast<std::size_t>(static_cast<double>(x.size() - start) * f / fs);
    const auto len = static_cast<std::size_t>(static_cast<double>(periods) * fs / f);
    double sx = 0, cx = 0, sy = 0, cy = 0;
    for (std::size_t i = start; i < start + len; ++i) {
        const double ph = 2 * juce::MathConstants<double>::pi * f * static_cast<double>(i) / fs;
        sx += x[i] * std::sin(ph); cx += x[i] * std::cos(ph);
        sy += y[i] * std::sin(ph); cy += y[i] * std::cos(ph);
    }
    return 10 * std::log10((sy * sy + cy * cy) / (sx * sx + cx * cx));
}

/** Energy of a signal in [f0, f1] (whole-signal FFT, Hann). */
double bandEnergyDb(const std::vector<float>& y, double fs, double f0, double f1) {
    constexpr int order = 15, n = 1 << order;
    juce::dsp::FFT fft(order);
    std::vector<float> w(2 * n, 0.0f);
    double e = 0;
    for (std::size_t start = 0; start + n <= y.size(); start += n / 2) {
        for (int i = 0; i < n; ++i) w[static_cast<std::size_t>(i)] = y[start + static_cast<std::size_t>(i)] * (0.5f - 0.5f * std::cos(juce::MathConstants<float>::twoPi * static_cast<float>(i) / n));
        std::fill(w.begin() + n, w.end(), 0.0f);
        fft.performFrequencyOnlyForwardTransform(w.data(), true);
        for (int k = static_cast<int>(f0 / fs * n); k <= static_cast<int>(f1 / fs * n); ++k) e += static_cast<double>(w[static_cast<std::size_t>(k)]) * w[static_cast<std::size_t>(k)];
    }
    return 10 * std::log10(e + 1e-30);
}

double maxStep(const std::vector<float>& y, std::size_t from) {
    double m = 0;
    for (std::size_t i = std::max<std::size_t>(from, 1); i < y.size(); ++i) m = std::max(m, static_cast<double>(std::abs(y[i] - y[i - 1])));
    return m;
}

long residentKb() {
#if defined(__linux__)
    FILE* f = std::fopen("/proc/self/statm", "r");
    long pages = 0, rss = 0;
    if (f != nullptr) { if (std::fscanf(f, "%ld %ld", &pages, &rss) != 2) rss = 0; std::fclose(f); }
    return rss * 4;
#else
    return 0;
#endif
}

// ------------------------------------------------------------------------------------------------

void testTransparency() {
    std::puts("\n== Neutralność: EQ wyłączony / płaski nie zmienia sygnału ani poziomu ==");
    const double fs = 48000;
    const int block = 256;
    auto p = makeProcessor(fs, block);
    check(settle(*p, block), "symulacja zakończona");
    // Defaults: both EQs off.
    bool allOff = true;
    for (auto t : {eq::Target::Input, eq::Target::Reverb}) {
        allOff = allOff && p->state.getRawParameterValue(eq::id(t, -1, "on"))->load() < 0.5f;
        for (int b = 0; b < eq::kBands; ++b) allOff = allOff && p->state.getRawParameterValue(eq::id(t, b, "on"))->load() < 0.5f;
    }
    check(allOff, "domyślnie obie korekcje i wszystkie pasma wyłączone (stare sesje brzmią jak dawniej)");

    setParam(*p, pid::wet, -60.0f);  // only the dry path: output must equal the input bit for bit
    const auto x = noise(fs, 1.0, 0.5f, 1);
    run(*p, x, block);               // gain smoothers settle
    auto y = run(*p, x, block);
    check(y[0] == x[0] && y[1] == x[1], "EQ wyłączony: wyjście identyczne z wejściem (bit w bit, Dry 0 dB)");

    setParam(*p, eq::id(eq::Target::Input, -1, "on"), 1.0f);
    setBand(*p, eq::Target::Input, 0, true, EqFilterType::Bell, 1000, 0, 1);
    setBand(*p, eq::Target::Input, 1, true, EqFilterType::LowShelf, 100, 0, 0.7f);
    setBand(*p, eq::Target::Input, 2, true, EqFilterType::HighShelf, 8000, 0, 0.7f);
    run(*p, x, block);
    y = run(*p, x, block);
    check(y[0] == x[0] && y[1] == x[1], "korekcja wejścia włączona, pasma płaskie (0 dB): wyjście identyczne z wejściem");

    // Reverb EQ with strong settings: the dry path must stay untouched.
    setParam(*p, eq::id(eq::Target::Reverb, -1, "on"), 1.0f);
    setBand(*p, eq::Target::Reverb, 0, true, EqFilterType::HighPass, 2000, 0, 0.7f, 3);
    setBand(*p, eq::Target::Reverb, 3, true, EqFilterType::Bell, 300, 18, 2);
    setParam(*p, eq::id(eq::Target::Reverb, -1, "gain"), 12.0f);
    run(*p, x, block);
    y = run(*p, x, block);
    check(y[0] == x[0] && y[1] == x[1], "korekcja pogłosu nie zmienia sygnału suchego (bit w bit)");

    // Turning everything off returns to the exact bypass.
    resetEq(*p);
    run(*p, x, block);
    y = run(*p, x, block);
    check(y[0] == x[0] && y[1] == x[1], "po wyłączeniu wszystkiego: znowu bit w bit");

    // Host bypass (VST3 bypass): the input comes out unchanged, whatever the EQ settings.
    setParam(*p, pid::wet, 0.0f);
    setParam(*p, eq::id(eq::Target::Input, -1, "on"), 1.0f);
    setBand(*p, eq::Target::Input, 0, true, EqFilterType::HighPass, 3000, 0, 0.7f, 3);
    juce::AudioBuffer<float> buf(2, block);
    juce::MidiBuffer midi;
    bool same = true;
    for (std::size_t pos = 0; pos + block <= x[0].size(); pos += block) {
        for (int c = 0; c < 2; ++c) std::copy_n(x[static_cast<std::size_t>(c)].data() + pos, block, buf.getWritePointer(c));
        p->processBlockBypassed(buf, midi);
        for (int c = 0; c < 2; ++c) same = same && std::equal(buf.getReadPointer(c), buf.getReadPointer(c) + block, x[static_cast<std::size_t>(c)].data() + pos);
    }
    check(same, "Bypass hosta: sygnał przechodzi bez zmian (bez skoku głośności)");
}

void testInputEqResponse() {
    std::puts("\n== Korekcja wejścia: charakterystyka w torze suchym = narysowana krzywa ==");
    for (double fs : {44100.0, 96000.0}) {
        const int block = 512;
        auto p = makeProcessor(fs, block);
        settle(*p, block);
        setParam(*p, pid::wet, -60.0f);
        setParam(*p, eq::id(eq::Target::Input, -1, "on"), 1.0f);
        setBand(*p, eq::Target::Input, 0, true, EqFilterType::HighPass, 80, 0, 0.707f, 1);
        setBand(*p, eq::Target::Input, 2, true, EqFilterType::Bell, 1000, -6, 1.5f);
        setBand(*p, eq::Target::Input, 4, true, EqFilterType::HighShelf, 6000, 4, 0.707f);
        setBand(*p, eq::Target::Input, 5, true, EqFilterType::Notch, 15000, 0, 6);
        setParam(*p, eq::id(eq::Target::Input, -1, "gain"), -2.0f);
        eq::EqRefs refs;
        refs.bind(p->state, eq::Target::Input);
        double worst = 0;
        for (double f : {40.0, 80.0, 250.0, 1000.0, 2500.0, 6000.0, 12000.0}) {
            const auto x = sine(fs, f, 0.5, 0.25f);
            const auto y = run(*p, x, block);
            double expect = -2.0;
            for (int b = 0; b < eq::kBands; ++b) expect += space::render::eqBandMagnitudeDb(refs.band(b), f, fs);
            worst = std::max(worst, std::abs(sineGainDb(x[0], y[0], f, fs) - expect));
        }
        metric("największa różnica zmierzone - krzywa [dB], fs " + std::to_string(static_cast<int>(fs)), worst, "< 0.05");
        check(worst < 0.05, "korekcja wejścia mierzona na wyjściu zgadza się z krzywą (fs " + std::to_string(static_cast<int>(fs)) + ")");
    }
}

void testReverbEq() {
    std::puts("\n== Korekcja pogłosu: działa tylko na Wet, nie uruchamia ponownie symulacji ==");
    const double fs = 48000;
    const int block = 256;
    auto p = makeProcessor(fs, block);
    check(settle(*p, block), "symulacja zakończona");
    setParam(*p, pid::dry, -60.0f);
    setParam(*p, pid::wet, 0.0f);
    const auto x = noise(fs, 3.0, 0.3f, 7);
    run(*p, x, block);
    const auto ref = run(*p, x, block);
    const int fullBefore = p->getFullDelivered(), draftsBefore = p->getDraftsDelivered();
    setParam(*p, eq::id(eq::Target::Reverb, -1, "on"), 1.0f);
    setBand(*p, eq::Target::Reverb, 5, true, EqFilterType::LowPass, 500, 0, 0.707f, 3);
    juce::Thread::sleep(400);
    run(*p, x, block);
    const auto y = run(*p, x, block);
    const double lowRef = bandEnergyDb(ref[0], fs, 50, 250), lowY = bandEnergyDb(y[0], fs, 50, 250);
    const double hiRef = bandEnergyDb(ref[0], fs, 3000, 12000), hiY = bandEnergyDb(y[0], fs, 3000, 12000);
    metric("pogłos 50-250 Hz: zmiana [dB] (LP 500 Hz 48 dB/okt)", lowY - lowRef, "|x| < 0.5");
    metric("pogłos 3-12 kHz: zmiana [dB]", hiY - hiRef, "< -60");
    check(std::abs(lowY - lowRef) < 0.5 && hiY - hiRef < -60, "filtr LP w korekcji pogłosu tłumi górę pogłosu, dół bez zmian");
    check(!p->isSimulationBusy() && p->getFullDelivered() == fullBefore && p->getDraftsDelivered() == draftsBefore,
          "zmiana korekcji nie uruchamia ponownie symulacji");
    // Wet level and reverb EQ output gain add up as expected.
    setBand(*p, eq::Target::Reverb, 5, false, EqFilterType::LowPass, 500, 0, 0.707f, 3);
    setParam(*p, eq::id(eq::Target::Reverb, -1, "gain"), -6.0f);
    run(*p, x, block);
    const auto z = run(*p, x, block);
    const double d = bandEnergyDb(z[0], fs, 50, 20000) - bandEnergyDb(ref[0], fs, 50, 20000);
    metric("wyjście korekcji pogłosu -6 dB: zmiana poziomu Wet [dB]", d, "-6 +- 0.05");
    check(std::abs(d + 6.0) < 0.05, "wzmocnienie wyjściowe korekcji pogłosu zmienia tylko poziom pogłosu");
}

void testClicks() {
    std::puts("\n== Przełączanie i automatyzacja bez trzasków ==");
    const double fs = 48000, f = 440;
    const int block = 128;
    auto p = makeProcessor(fs, block);
    settle(*p, block);
    setParam(*p, pid::wet, -60.0f);
    const auto x = sine(fs, f, 4.0, 0.5f);
    run(*p, sine(fs, f, 0.2, 0.5f), block);
    int k = 0;
    const auto y = run(*p, x, block, [&](std::size_t) {
        if (++k % 19 != 0) return;  // every ~50 ms something jumps
        const int m = (k / 19) % 8;
        const auto in = eq::Target::Input;
        if (m == 0) setParam(*p, eq::id(in, -1, "on"), 1.0f);
        if (m == 1) setBand(*p, in, 0, true, EqFilterType::HighPass, 2000, 0, 0.7f, 3);
        if (m == 2) setBand(*p, in, 0, true, EqFilterType::Notch, 440, 0, 8);
        if (m == 3) setBand(*p, in, 0, true, EqFilterType::Bell, 440, 15, 0.5f);
        if (m == 4) setParam(*p, eq::id(in, -1, "gain"), -12.0f);
        if (m == 5) setBand(*p, in, 0, true, EqFilterType::Bell, 8000, -24, 8);
        if (m == 6) setParam(*p, eq::id(in, -1, "gain"), 6.0f);
        if (m == 7) { setParam(*p, eq::id(in, -1, "on"), 0.0f); setParam(*p, eq::id(in, -1, "gain"), 0.0f); }
    });
    // Largest legal step: the input sine boosted by the largest gain in play (+15 dB bell + 6 dB output).
    const double sineStep = 0.5 * 2 * juce::MathConstants<double>::pi * f / fs;
    const double limit = sineStep * std::pow(10.0, 21.0 / 20.0) * 1.05;
    metric("największy skok próbki / skok sinusa", maxStep(y[0], 0) / sineStep, "< " + std::to_string(limit / sineStep));
    check(maxStep(y[0], 0) < limit, "włączanie, zmiana rodzaju, skoki parametrów i wyjścia: brak trzasków");
}

void testAnalyserTaps() {
    std::puts("\n== Analizator widma: odczepy lock-free ==");
    const double fs = 48000;
    const int block = 256;
    auto p = makeProcessor(fs, block);
    auto& taps = p->getSpectrumTaps();
    std::vector<float> tmp(eq::SpectrumTap::kCapacity);
    const auto x = noise(fs, 0.2, 0.5f, 3);
    taps.active = false;
    run(*p, x, block);
    int got = 0;
    for (auto& t : taps.taps) got += t.pull(tmp.data(), static_cast<int>(tmp.size()));
    check(got == 0, "analizator zamknięty: wątek audio nic nie zapisuje");
    taps.active = true;
    run(*p, x, block);
    bool all = true;
    for (auto& t : taps.taps) all = all && t.pull(tmp.data(), static_cast<int>(tmp.size())) == static_cast<int>(x[0].size());
    check(all, "analizator otwarty: każdy z 4 odczepów dostaje wszystkie próbki");
    // Reader stops: the writer must not block or overwrite, just drop.
    for (int i = 0; i < 20; ++i) run(*p, x, block);
    check(taps.taps[0].pull(tmp.data(), static_cast<int>(tmp.size())) <= eq::SpectrumTap::kCapacity, "czytelnik nie nadąża: nadmiar odrzucony, audio nie czeka");
    taps.active = false;
}

void testCpu() {
    std::puts("\n== Zużycie CPU ==");
    for (double fs : {48000.0, 96000.0}) {
        for (int block : {32, 128}) {
            auto p = makeProcessor(fs, block);
            settle(*p, block);
            const auto x = noise(fs, quick ? 2.0 : 5.0, 0.3f, 5);
            int k = 0;
            auto timeRun = [&](bool automate) {
                const auto t0 = std::chrono::steady_clock::now();
                run(*p, x, block, [&](std::size_t) {
                    if (automate && ++k % 4 == 0) setParam(*p, eq::id(eq::Target::Input, 2, "freq"), 200.0f + static_cast<float>(k % 400));
                });
                return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / (static_cast<double>(x[0].size()) / fs) * 100.0;
            };
            auto setEq = [&](bool on) {
                for (auto t : {eq::Target::Input, eq::Target::Reverb}) {
                    setParam(*p, eq::id(t, -1, "on"), on ? 1.0f : 0.0f);
                    for (int b = 0; b < eq::kBands; ++b)
                        setBand(*p, t, b, on, b % 3 == 0 ? EqFilterType::HighPass : EqFilterType::Bell, 60.0f * static_cast<float>(b + 1), 3, 1, 3);
                }
                p->getSpectrumTaps().active = on;
                run(*p, sine(fs, 100, 0.1, 0.1f), block);  // let fades finish
            };
            // Interleaved runs, best of three each: the machine's load moves less than the EQ costs.
            double off = 1e9, on = 1e9;
            for (int rep = 0; rep < 3; ++rep) {
                setEq(false);
                off = std::min(off, timeRun(false));
                setEq(true);
                on = std::min(on, timeRun(true));
            }
            p->getSpectrumTaps().active = false;
            const auto cfg = std::to_string(static_cast<int>(fs)) + " Hz, bufor " + std::to_string(block);
            metric("CPU bez EQ [% jednego rdzenia], " + cfg, off);
            metric("CPU z 2x6 pasmami (4 filtry 48 dB/okt), automatyzacja, analizator, " + cfg, on);
            metric("różnica (zależy od obciążenia maszyny) [punkty %], " + cfg, on - off);
        }
    }
    // The equalizers alone, as the processor runs them (2 x 6 bands, 4 at 48 dB/oct, one band
    // always gliding, stereo): a stable number, independent of the reverb's own load.
    for (double fs : {48000.0, 96000.0, 192000.0}) {
        space::render::ParametricEq eqs[2];
        for (auto& e : eqs) {
            for (int b = 0; b < eq::kBands; ++b) {
                space::render::EqBandSettings s;
                s.enabled = true;
                s.type = b % 3 == 0 ? EqFilterType::HighPass : EqFilterType::Bell;
                s.frequencyHz = 60.0 * (b + 1);
                s.gainDb = 3;
                s.q = 1;
                s.slopeDbPerOct = 48;
                e.setBand(b, s);
            }
            e.prepare(fs);
        }
        const int block = 32;
        std::vector<float> l(block, 0.1f), r(block, 0.1f);
        float* ch[2] = {l.data(), r.data()};
        const long blocks = static_cast<long>(fs * 5.0 / block);
        double best = 1e9;
        for (int rep = 0; rep < 3; ++rep) {
            const auto t0 = std::chrono::steady_clock::now();
            for (long i = 0; i < blocks; ++i) {
                if (i % 8 == 0) {
                    space::render::EqBandSettings s;
                    s.enabled = true;
                    s.frequencyHz = 200.0 + static_cast<double>(i % 800);
                    s.gainDb = 6;
                    eqs[0].setBand(2, s);
                }
                for (auto& e : eqs) e.process(ch, 2, block);
            }
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / 5.0 * 100.0);
        }
        const auto cfg = std::to_string(static_cast<int>(fs)) + " Hz, bufor 32";
        // Worst case on purpose: 24 filter sections per channel. Limit 3 % up to 96 kHz, 6 % at 192 kHz.
        const double limit = fs > 100000.0 ? 6.0 : 3.0;
        metric("same korektory (2x6 pasm, 4 x 48 dB/okt, automatyzacja) [% jednego rdzenia], " + cfg, best, "< " + std::to_string(static_cast<int>(limit)));
        check(best < limit, "korekcja kosztuje < " + std::to_string(static_cast<int>(limit)) + " % jednego rdzenia (" + cfg + ")");
    }
}

void testSoak(double seconds) {
    std::printf("\n== Długa praca: %.0f s dźwięku z losową automatyzacją wszystkich parametrów EQ ==\n", seconds);
    const double fs = 48000;
    const int block = 256;
    auto p = makeProcessor(fs, block);
    settle(*p, block);
    std::mt19937 rng(17);
    std::uniform_real_distribution<float> u(0, 1);
    std::vector<juce::RangedAudioParameter*> params;
    for (auto* prm : p->getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*>(prm); rp && eq::isEqParameter(rp->getParameterID())) params.push_back(rp);
    p->getSpectrumTaps().active = true;
    std::atomic<bool> stop{false};
    std::thread reader([&] {  // the editor side: pulls the taps while audio runs
        std::vector<float> tmp(8192);
        while (!stop) {
            for (auto& t : p->getSpectrumTaps().taps) t.pull(tmp.data(), static_cast<int>(tmp.size()));
            std::this_thread::sleep_for(std::chrono::milliseconds(33));
        }
    });
    const long rss0 = residentKb();
    juce::AudioBuffer<float> buf(2, block);
    bool finite = true;
    double peak = 0;
    const long blocks = static_cast<long>(seconds * fs / block);
    for (long i = 0; i < blocks; ++i) {
        if (i % 3 == 0)
            for (int j = 0; j < 4; ++j) params[static_cast<std::size_t>(rng() % params.size())]->setValueNotifyingHost(u(rng));
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < block; ++s) buf.setSample(c, s, 0.2f * (2 * u(rng) - 1));
        processTracked(*p, buf);
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < block; ++s) {
                const float v = buf.getSample(c, s);
                finite = finite && std::isfinite(v);
                peak = std::max(peak, static_cast<double>(std::abs(v)));
            }
    }
    stop = true;
    reader.join();
    p->getSpectrumTaps().active = false;
    metric("szczyt wyjścia [dBFS] (wejście szum -14 dBFS, EQ do +24 dB)", db20(peak));
    metric("przyrost pamięci RSS [MB]", static_cast<double>(residentKb() - rss0) / 1024.0, "< 5");
    check(finite, "brak NaN / nieskończoności");
    check(db20(peak) < 80.0, "brak niestabilności filtrów (szczyt ograniczony)");
    check(residentKb() - rss0 < 5 * 1024, "brak wycieku pamięci");
}

} // namespace

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI juceInit;
    for (int i = 1; i < argc; ++i) {
        const juce::String a(argv[i]);
        if (a == "--full") quick = false;
        if (a == "--quick") quick = true;
    }
    std::printf("SPACE REVERB – test korekcji (EQ) wejścia i pogłosu (%s)\n", quick ? "szybki" : "pełny");
    testTransparency();
    testInputEqResponse();
    testReverbEq();
    testClicks();
    testAnalyserTaps();
    testCpu();
    testSoak(quick ? 60.0 : 600.0);

    std::puts("\n== Czas rzeczywisty ==");
    metric("processBlock: wywołań", static_cast<double>(rtBlocks));
    metric("processBlock: alokacje pamięci", static_cast<double>(rtHeap), "0");
    if (kLockProbe) metric("processBlock: blokady mutex", static_cast<double>(rtLocks), "0");
    check(rtHeap == 0, "brak alokacji pamięci w wątku audio (z włączonymi korekcjami i analizatorem)");
    if (kLockProbe) check(rtLocks == 0, "brak blokad (mutex) w wątku audio");
    std::printf("\n%s (%d błędów)\n", failures == 0 ? "WSZYSTKO OK" : "SĄ BŁĘDY", failures);
    return failures == 0 ? 0 : 1;
}
