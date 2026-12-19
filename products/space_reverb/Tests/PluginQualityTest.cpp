// SPACE REVERB plugin quality and performance test (stage 10). Headless, runs the real processor.
//
//   SpaceReverbQualityTest [--quick | --full] [--render <dir>]   or   --render-only <dir>
//
// Checks: reported and measured latency, DAW state save/load (incl. old/partial/corrupt state),
// clicks under automation and IR changes, real-time safety of processBlock (no heap use; on Linux
// also no mutex locks), CPU load for 44.1-192 kHz and buffers 32-2048, bus layouts, long run (soak).
// Measured values are appended to $SPACE_QUALITY_METRICS (same format as tests/quality) and the
// listening files of docs/testing.md are written with --render.
#include "../Source/PluginProcessor.h"
#include "../Source/SceneParameters.h"
#include "space/core/Random.h"
#include "space/materials/MaterialLibrary.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <map>
#include <new>
#include <string>
#include <vector>
#if defined(__linux__)
#include <dlfcn.h>
#include <pthread.h>
#endif

using namespace spacereverb;

// ------------------------------------------------------------------------------------------------
// Real-time safety probes: count heap operations (all platforms) and mutex locks (Linux) made by
// the thread that has `tracking` set, i.e. inside processBlock only.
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

// ------------------------------------------------------------------------------------------------
namespace {
int failures = 0, knownIssues = 0;
bool quick = true;

/** knownIssue: a reported, not yet fixed problem; printed as ZNANY BŁĄD and not counted as a failure. */
void check(bool ok, const std::string& what, bool knownIssue = false) {
    std::printf("[%s] %s\n", ok ? "OK" : (knownIssue ? "ZNANY BŁĄD" : "FAIL"), what.c_str());
    std::fflush(stdout);
    if (!ok && knownIssue) ++knownIssues;
    else if (!ok) ++failures;
}

void metric(const std::string& group, const std::string& name, double value, const std::string& limit = "") {
    std::printf("     %-14s %-70s %10.4g   %s\n", group.c_str(), name.c_str(), value, limit.c_str());
    const char* path = std::getenv("SPACE_QUALITY_METRICS");
    if (path == nullptr || *path == 0) return;
    std::ofstream f(path, std::ios::app);
    f << group << '\t' << name << '\t' << value << '\t' << limit << '\n';
}

double db20(double x) { return 20.0 * std::log10(std::max(x, 1e-30)); }

struct RtCounters { long heap = 0, locks = 0, blocks = 0; };
RtCounters rt;

/** processBlock with the real-time probes armed. */
void processTracked(SpaceReverbProcessor& p, juce::AudioBuffer<float>& buf) {
    juce::MidiBuffer midi;
    heapOps = 0; lockOps = 0;
    tracking = true;
    p.processBlock(buf, midi);
    tracking = false;
    rt.heap += heapOps.load();
    rt.locks += lockOps.load();
    ++rt.blocks;
}

void setParam(SpaceReverbProcessor& p, const char* id, float plain) {
    auto* prm = p.state.getParameter(id);
    prm->setValueNotifyingHost(prm->convertTo0to1(plain));
}

int materialIndex(const char* id) { return space::materials::MaterialLibrary::builtin().indexOf(id); }

std::unique_ptr<SpaceReverbProcessor> makeProcessor(double fs, int block, int ins = 2, int outs = 2) {
    std::unique_ptr<SpaceReverbProcessor> p(static_cast<SpaceReverbProcessor*>(createPluginFilter()));
    auto layout = p->getBusesLayout();
    layout.inputBuses.getReference(0) = ins == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
    layout.outputBuses.getReference(0) = outs == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
    p->setBusesLayout(layout);
    p->setRateAndBufferSizeDetails(fs, block);
    p->prepareToPlay(fs, block);
    return p;
}

/** Wait until the worker is idle with a full-quality IR delivered, then run blocks to finish the crossfade. */
bool settle(SpaceReverbProcessor& p, int block, int timeoutMs = 120000) {
    const auto t0 = juce::Time::getMillisecondCounter();
    juce::Thread::sleep(80);
    while (p.isSimulationBusy() || p.getFullDelivered() == 0) {
        if (juce::Time::getMillisecondCounter() - t0 > static_cast<juce::uint32>(timeoutMs)) return false;
        juce::Thread::sleep(10);
    }
    juce::AudioBuffer<float> buf(p.getTotalNumOutputChannels() > 1 ? 2 : 1, block);
    const int n = static_cast<int>(0.3 * p.getSampleRate() / block) + 2;
    for (int i = 0; i < n; ++i) { buf.clear(); processTracked(p, buf); }
    return true;
}

/** Run a mono test signal through the processor (copied to every input), return output channels. */
std::vector<std::vector<float>> run(SpaceReverbProcessor& p, const std::vector<float>& x, int block,
                                    const std::function<void(std::size_t)>& beforeBlock = nullptr) {
    const int chans = std::max(p.getTotalNumInputChannels(), p.getTotalNumOutputChannels());
    const int outs = p.getTotalNumOutputChannels();
    std::vector<std::vector<float>> y(static_cast<std::size_t>(outs), std::vector<float>(x.size(), 0.0f));
    juce::AudioBuffer<float> buf(chans, block);
    for (std::size_t pos = 0; pos < x.size(); pos += static_cast<std::size_t>(block)) {
        const int n = static_cast<int>(std::min<std::size_t>(static_cast<std::size_t>(block), x.size() - pos));
        if (beforeBlock) beforeBlock(pos);
        buf.setSize(chans, n, false, false, true);
        buf.clear();
        for (int c = 0; c < p.getTotalNumInputChannels(); ++c)
            for (int i = 0; i < n; ++i) buf.setSample(c, i, x[pos + static_cast<std::size_t>(i)]);
        processTracked(p, buf);
        for (int c = 0; c < outs; ++c)
            for (int i = 0; i < n; ++i) y[static_cast<std::size_t>(c)][pos + static_cast<std::size_t>(i)] = buf.getSample(c, i);
    }
    return y;
}

// --- test signals -------------------------------------------------------------------------------
std::vector<float> sine(double fs, double f, double seconds, float amp) {
    std::vector<float> x(static_cast<std::size_t>(seconds * fs));
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = amp * static_cast<float>(std::sin(2.0 * juce::MathConstants<double>::pi * f * static_cast<double>(i) / fs));
    // 20 ms fade-in so the start itself is not a click.
    for (std::size_t i = 0; i < std::min<std::size_t>(x.size(), static_cast<std::size_t>(0.02 * fs)); ++i)
        x[i] *= static_cast<float>(0.5 - 0.5 * std::cos(juce::MathConstants<double>::pi * static_cast<double>(i) / (0.02 * fs)));
    return x;
}

std::vector<float> noise(double fs, double seconds, float amp, std::uint64_t seed) {
    space::Random rng(seed);
    std::vector<float> x(static_cast<std::size_t>(seconds * fs));
    for (auto& v : x) v = amp * static_cast<float>(2.0 * rng.uniform() - 1.0);
    return x;
}

/** Pink noise (Voss-McCartney style via 1/f filter of Paul Kellet), fade in/out 10 ms. */
std::vector<float> pinkNoise(double fs, double seconds, float amp, std::uint64_t seed) {
    space::Random rng(seed);
    std::vector<float> x(static_cast<std::size_t>(seconds * fs));
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double w = 2.0 * rng.uniform() - 1.0;
        b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520;
        b3 = 0.86650 * b3 + w * 0.3104856; b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
        const double pink = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362;
        b6 = w * 0.115926;
        const double t = static_cast<double>(i) / fs, T = seconds;
        const double env = std::min({1.0, t / 0.01, (T - t) / 0.01});
        x[i] = static_cast<float>(amp * 0.11 * pink * env);
    }
    return x;
}

std::vector<float> logSweep(double fs, double seconds, float amp) {
    const double f1 = 20.0, f2 = std::min(20000.0, 0.45 * fs), k = std::log(f2 / f1);
    std::vector<float> x(static_cast<std::size_t>(seconds * fs));
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double t = static_cast<double>(i) / fs;
        const double fade = std::min({1.0, t / 0.02, (seconds - t) / 0.02});
        x[i] = static_cast<float>(amp * fade * std::sin(2.0 * juce::MathConstants<double>::pi * f1 * seconds / k * (std::exp(t * k / seconds) - 1.0)));
    }
    return x;
}

std::vector<float> drums(double fs, double seconds) {
    space::Random rng(11);
    std::vector<float> x(static_cast<std::size_t>(seconds * fs), 0.0f);
    const double beat = 0.5; // 120 BPM
    for (int k = 0; k * beat < seconds - 0.3; ++k) {
        const bool snare = k % 2 == 1;
        const auto start = static_cast<std::size_t>(k * beat * fs);
        for (std::size_t i = 0; i < static_cast<std::size_t>(0.3 * fs) && start + i < x.size(); ++i) {
            const double t = static_cast<double>(i) / fs;
            const double body = std::sin(2.0 * juce::MathConstants<double>::pi * (snare ? 190.0 : 55.0 + 60.0 * std::exp(-t * 30.0)) * t) * std::exp(-t * (snare ? 25.0 : 12.0));
            const double nz = snare ? (2.0 * rng.uniform() - 1.0) * std::exp(-t * 18.0) : 0.0;
            x[start + i] += static_cast<float>(0.6 * body + 0.4 * nz);
        }
        // Hi-hat on every eighth note.
        for (int h = 0; h < 2; ++h) {
            const auto hs = static_cast<std::size_t>((k * beat + h * beat / 2) * fs);
            for (std::size_t i = 0; i < static_cast<std::size_t>(0.05 * fs) && hs + i < x.size(); ++i)
                x[hs + i] += static_cast<float>(0.15 * (2.0 * rng.uniform() - 1.0) * std::exp(-static_cast<double>(i) / fs * 90.0));
        }
    }
    return x;
}

/** RBJ biquad high-pass, cascaded twice (4th order), used to detect clicks above the test tone. */
struct HighPass4 {
    double b0, b1, b2, a1, a2;
    double z[2][2]{};
    HighPass4(double fs, double fc) {
        const double w = 2.0 * juce::MathConstants<double>::pi * fc / fs, cw = std::cos(w), al = std::sin(w) / (2.0 * 0.7071);
        const double a0 = 1.0 + al;
        b0 = (1.0 + cw) / 2.0 / a0; b1 = -(1.0 + cw) / a0; b2 = b0; a1 = -2.0 * cw / a0; a2 = (1.0 - al) / a0;
    }
    double process(double x) {
        for (auto& s : z) {
            const double y = b0 * x + s[0];
            s[0] = b1 * x - a1 * y + s[1];
            s[1] = b2 * x - a2 * y;
            x = y;
        }
        return x;
    }
};

/** Largest high-frequency (> 8 kHz) burst in dB relative to the signal peak, skipping the first 50 ms. */
double clickLevelDb(const std::vector<float>& y, double fs) {
    HighPass4 hp(fs, 8000.0);
    double hpPeak = 0.0, peak = 0.0;
    const auto skip = static_cast<std::size_t>(0.05 * fs);
    for (std::size_t i = 0; i < y.size(); ++i) {
        const double h = hp.process(y[i]);
        if (i < skip) continue;
        hpPeak = std::max(hpPeak, std::abs(h));
        peak = std::max(peak, static_cast<double>(std::abs(y[i])));
    }
    return db20(hpPeak / std::max(peak, 1e-30));
}

bool writeWav(const juce::File& f, const std::vector<std::vector<float>>& ch, double fs) {
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::FileOutputStream>(f);
    if (!static_cast<juce::FileOutputStream*>(os.get())->openedOk()) return false;
    const auto opts = juce::AudioFormatWriterOptions{}.withSampleRate(fs).withNumChannels(static_cast<int>(ch.size())).withBitsPerSample(24);
    auto writer = wav.createWriterFor(os, opts);
    if (writer == nullptr) return false;
    juce::AudioBuffer<float> buf(static_cast<int>(ch.size()), static_cast<int>(ch[0].size()));
    for (std::size_t c = 0; c < ch.size(); ++c) buf.copyFrom(static_cast<int>(c), 0, ch[c].data(), static_cast<int>(ch[c].size()));
    return writer->writeFromAudioSampleBuffer(buf, 0, buf.getNumSamples());
}

long residentKb() {
#if defined(__linux__)
    std::ifstream f("/proc/self/status");
    std::string line;
    while (std::getline(f, line))
        if (line.rfind("VmRSS:", 0) == 0) return std::atol(line.c_str() + 6);
#endif
    return -1;
}

double buildMediumSpeed(SpaceReverbProcessor& p) { return space::computeMedium(buildMedium(p.state)).speedOfSound.value; }

// ================================================================================================
void testLatency() {
    std::printf("\n== Opóźnienie\n");
    for (double fs : {44100.0, 96000.0}) {
        auto p = makeProcessor(fs, 256);
        settle(*p, 256);
        setParam(*p, pid::dry, 0.0f);
        setParam(*p, pid::wet, -60.0f); // -60 dB = wet off
        juce::Thread::sleep(100);
        run(*p, std::vector<float>(static_cast<std::size_t>(0.2 * fs), 0.0f), 256); // let the gain ramps finish
        std::vector<float> x(static_cast<std::size_t>(0.1 * fs), 0.0f);
        x[1000] = 1.0f;
        const auto y = run(*p, x, 256);
        std::size_t peak = 0;
        for (std::size_t i = 0; i < y[0].size(); ++i) if (std::abs(y[0][i]) > std::abs(y[0][peak])) peak = i;
        check(p->getLatencySamples() == 0, "zgłaszane opóźnienie = 0 próbek (fs " + std::to_string(static_cast<int>(fs)) + ")");
        check(peak == 1000 && std::abs(y[0][1000] - 1.0f) < 1e-6f, "zmierzone opóźnienie ścieżki suchej = 0 próbek, wzmocnienie 0 dB");
        metric("opóźnienie", "zmierzone opóźnienie (fs " + std::to_string(static_cast<int>(fs)) + ") [próbki]", static_cast<double>(peak) - 1000.0, "0");
        // Wet path: nothing before the direct sound can physically arrive (time of flight).
        setParam(*p, pid::dry, -60.0f);
        setParam(*p, pid::wet, 0.0f);
        juce::Thread::sleep(50);
        run(*p, std::vector<float>(static_cast<std::size_t>(0.2 * fs), 0.0f), 256);
        p->prepareToPlay(fs, 256); // same rate: clears the convolvers (the dry test's impulse is still ringing in them)
        const auto yw = run(*p, x, 256);
        const auto sc = buildScene(p->state, fs, false);
        const double d = (sc.receivers[0].position - sc.source.position).length();
        const double c = buildMediumSpeed(*p);
        // The strongest arrival of the wet path is the direct sound at d / c.
        std::size_t peak2 = 0;
        for (std::size_t i = 0; i < yw[0].size(); ++i) if (std::abs(yw[0][i]) > std::abs(yw[0][peak2])) peak2 = i;
        const double ms = (static_cast<double>(peak2) - 1000.0) / fs * 1000.0;
        metric("opóźnienie", "szczyt ścieżki mokrej po impulsie [ms]; d/c = " + juce::String(d / c * 1000.0, 2).toStdString() + " ms (fs " + std::to_string(static_cast<int>(fs)) + ")", ms, "d/c +- 0.1 ms");
        check(std::abs(ms - d / c * 1000.0) < 0.1, "dźwięk bezpośredni w ścieżce mokrej dokładnie po czasie przelotu d/c");
        // Nothing may arrive before the direct sound (causality). Level of the wet signal earlier than
        // d/c - 1 ms, relative to its peak.
        const auto before = static_cast<std::size_t>(1000.0 + (d / c - 0.001) * fs);
        double pre = 0.0;
        for (std::size_t i = 0; i < before; ++i) pre = std::max(pre, static_cast<double>(std::abs(yw[0][i])));
        const double preDb = db20(pre / std::abs(yw[0][peak2]));
        metric("opóźnienie", "sygnał mokry wcześniej niż d/c - 1 ms [dB wzgl. szczytu] (fs " + std::to_string(static_cast<int>(fs)) + ")", preDb, "< -60");
        check(preDb < -60.0, "nic nie dociera przed dźwiękiem bezpośrednim (przyczynowość)");
    }
}

void testState() {
    std::printf("\n== Zapis i odczyt stanu (DAW)\n");
    const double fs = 48000.0;
    auto a = makeProcessor(fs, 512);
    settle(*a, 512);
    // Non-default values for every parameter.
    space::Random rng(42);
    for (auto* prm : a->getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(prm))
            r->setValueNotifyingHost(r->convertTo0to1(r->convertFrom0to1(static_cast<float>(0.15 + 0.7 * rng.uniform()))));
    // Keep the scene sensible and short to simulate.
    setParam(*a, pid::medium, 0.0f);
    setParam(*a, pid::length, 7.0f); setParam(*a, pid::width, 5.0f); setParam(*a, pid::height, 3.0f);
    setParam(*a, pid::quality, 1.0f);
    setParam(*a, pid::dry, -60.0f); setParam(*a, pid::wet, 0.0f);
    juce::MemoryBlock blob;
    a->getStateInformation(blob);
    metric("stan", "rozmiar zapisanego stanu [bajty]", static_cast<double>(blob.getSize()));

    auto b = makeProcessor(fs, 512);
    b->setStateInformation(blob.getData(), static_cast<int>(blob.getSize()));
    int mismatches = 0;
    auto pa = a->getParameters(), pb = b->getParameters();
    for (int i = 0; i < pa.size(); ++i)
        // 1e-6 of the normalised range: a value that lies on a float rounding edge of a skewed/snapped range can
        // move by one ULP when it is converted plain -> normalised -> plain on load (inaudible, see the IR check).
        if (std::abs(pa[i]->getValue() - pb[i]->getValue()) > 1e-6f) {
            ++mismatches;
            std::printf("     differs: %s %f vs %f\n", pa[i]->getName(64).toRawUTF8(), pa[i]->getValue(), pb[i]->getValue());
        }
    check(mismatches == 0, "wszystkie parametry odtworzone dokładnie (" + std::to_string(pa.size()) + " parametrów)");

    settle(*a, 512); settle(*b, 512);
    std::vector<float> x(static_cast<std::size_t>(0.6 * fs), 0.0f);
    x[0] = 1.0f;
    const auto ya = run(*a, x, 512), yb = run(*b, x, 512);
    double diff = 0.0, peak = 0.0;
    for (std::size_t c = 0; c < ya.size(); ++c)
        for (std::size_t i = 0; i < x.size(); ++i) { diff = std::max(diff, static_cast<double>(std::abs(ya[c][i] - yb[c][i]))); peak = std::max(peak, static_cast<double>(std::abs(ya[c][i]))); }
    metric("stan", "różnica odpowiedzi po odczycie stanu [dB wzgl. szczytu]", db20(diff / peak), "< -120 (identyczne)");
    check(diff <= 1e-6 * peak, "po odczycie stanu wtyczka brzmi identycznie (ta sama odpowiedź impulsowa)");

    // No drift between save/load cycles: after one load the saved state is a fixed point (byte-identical on
    // every further save/load). The first load may move a value on a float rounding edge by one ULP (above).
    juce::MemoryBlock blob2, blob3;
    b->getStateInformation(blob2);
    {
        auto b2 = makeProcessor(fs, 512);
        b2->setStateInformation(blob2.getData(), static_cast<int>(blob2.getSize()));
        b2->getStateInformation(blob3);
    }
    check(blob2 == blob3, "kolejne cykle zapis/odczyt stanu są identyczne bajt w bajt (brak dryfu)");

    // Partial (older version) state: missing parameters fall back to their defaults.
    auto c = makeProcessor(fs, 512);
    {
        juce::ValueTree t(c->state.state.getType());
        juce::ValueTree prm("PARAM");
        prm.setProperty("id", pid::length, nullptr);
        prm.setProperty("value", 12.5, nullptr);
        t.appendChild(prm, nullptr);
        juce::MemoryBlock mb;
        if (auto xml = t.createXml()) juce::AudioProcessor::copyXmlToBinary(*xml, mb);
        c->setStateInformation(mb.getData(), static_cast<int>(mb.getSize()));
    }
    const bool lengthOk = std::abs(c->state.getRawParameterValue(pid::length)->load() - 12.5f) < 1e-3f;
    const bool widthDefault = std::abs(c->state.getRawParameterValue(pid::width)->load() - 6.0f) < 1e-3f;
    check(lengthOk && widthDefault, "stan częściowy (starsza wersja): zapisane wartości wczytane, brakujące = domyślne");

    // Corrupt / foreign data must not crash or change anything.
    auto d = makeProcessor(fs, 512);
    const float before = d->state.getRawParameterValue(pid::length)->load();
    juce::MemoryBlock junk;
    space::Random jr(7);
    for (int i = 0; i < 3000; ++i) { const auto byte = static_cast<char>(jr.next() & 0xff); junk.append(&byte, 1); }
    d->setStateInformation(junk.getData(), static_cast<int>(junk.getSize()));
    d->setStateInformation(nullptr, 0);
    const char foreign[] = "<?xml version=\"1.0\"?><OTHER_PLUGIN a=\"1\"/>";
    d->setStateInformation(foreign, static_cast<int>(sizeof(foreign)));
    check(d->state.getRawParameterValue(pid::length)->load() == before, "uszkodzony lub obcy stan: brak awarii, parametry bez zmian");
}

void testClicks(std::map<std::string, double>& clickResults) {
    std::printf("\n== Trzaski przy automatyzacji i zmianach przestrzeni\n");
    const double fs = 48000.0;
    const int block = 256;
    auto p = makeProcessor(fs, block);
    setParam(*p, pid::dry, -6.0f);
    setParam(*p, pid::wet, -6.0f);
    settle(*p, block);
    const auto x = sine(fs, 440.0, quick ? 4.0 : 8.0, 0.5f);
    const long heap0 = rt.heap, locks0 = rt.locks;

    auto measure = [&](const std::string& name, const std::function<void(std::size_t)>& automation, double limitDb, bool knownIssue = false, bool expectNewIr = false) {
        setParam(*p, pid::medium, 0.0f); // every scenario starts in air (a previous one may end in vacuum)
        setParam(*p, pid::liquid, 0.0f); // ... and without a liquid
        setParam(*p, pid::freeSurface, 0.0f);
        settle(*p, block);
        std::vector<std::pair<std::size_t,int>> deliveries;
        int lastCount = p->getFullDelivered() + p->getDraftsDelivered();
        const auto y = run(*p, x, block, [&](std::size_t pos) {
            if (automation) automation(pos);
            const int cnt = p->getFullDelivered() + p->getDraftsDelivered();
            if (cnt != lastCount) { deliveries.push_back({pos, cnt}); lastCount = cnt; }
        });
        if (std::getenv("SPACE_CLICK_DIAG")) {
            HighPass4 hp(fs, 8000.0);
            double last = -1;
            for (std::size_t i = 0; i < y[0].size(); ++i) {
                const double h = std::abs(hp.process(y[0][i]));
                if (h > 0.5 * 1e-3 && i > 2400 && (i - last) > 2400) { std::printf("       HF burst at %.4f s level %.1f dB\n", i / fs, db20(h)); last = static_cast<double>(i); }
            }
            for (auto& d : deliveries) std::printf("       IR delivered before block at %.4f s\n", d.first / fs);
        }
        double worst = -300.0;
        for (const auto& ch : y) worst = std::max(worst, clickLevelDb(ch, fs));
        bool finite = true;
        for (const auto& ch : y) for (float v : ch) finite = finite && std::isfinite(v);
        clickResults[name] = worst;
        metric("trzaski", name + ": składowe > 8 kHz przy tonie 440 Hz [dB wzgl. szczytu]", worst, "< " + juce::String(limitDb, 0).toStdString());
        check(finite, name + ": wyjście skończone");
        if (expectNewIr) {
            metric("trzaski", name + ": nowe IR podmienione w trakcie tonu", static_cast<double>(deliveries.size()), ">= 2");
            check(deliveries.size() >= 2, name + ": w trakcie testu przyszły nowe IR (test nie jest pusty)");
        }
        check(worst < limitDb, name + ": bez trzasków", knownIssue);
    };

    measure("stałe parametry (odniesienie)", nullptr, -90.0);
    measure("automatyzacja Dry/Wet co blok (skoki do 20 dB)", [&](std::size_t pos) {
        const int k = static_cast<int>(pos / block);
        setParam(*p, pid::dry, (k % 7 < 3) ? -20.0f : 0.0f);
        setParam(*p, pid::wet, (k % 5 < 2) ? -26.0f : -6.0f);
    }, -70.0);

    // Scene changes: every change triggers a new simulation; the audio thread crossfades IRs.
    // The test pauses a little between blocks so the worker can deliver new IRs during the tone.
    auto sceneAutomation = [&](const std::vector<std::function<void()>>& steps) {
        return [&, steps](std::size_t pos) {
            const auto every = static_cast<std::size_t>(0.4 * fs) / block * block;
            if (pos % every == 0) steps[(pos / every) % steps.size()]();
            juce::Thread::sleep(4); // close to real time (a 256-sample block lasts 5.3 ms at 48 kHz)
        };
    };
    const int concrete = materialIndex("concrete_smooth"), wool = materialIndex("acoustic_mineral_wool");
    measure("zmiany sali (wymiary, materiały, pozycje) w trakcie tonu", sceneAutomation({
        [&] { setParam(*p, pid::length, 12.0f); }, [&] { setParam(*p, pid::walls, static_cast<float>(concrete)); },
        [&] { setParam(*p, pid::srcX, 0.4f); }, [&] { setParam(*p, pid::length, 7.0f); },
        [&] { setParam(*p, pid::walls, static_cast<float>(wool)); }, [&] { setParam(*p, pid::lisX, 0.6f); }}), -60.0, false, true);
    measure("zmiana ośrodka: powietrze / hel / próżnia / CO2", sceneAutomation({
        [&] { setParam(*p, pid::medium, 2.0f); }, [&] { setParam(*p, pid::medium, 1.0f); },
        [&] { setParam(*p, pid::medium, 6.0f); }, [&] { setParam(*p, pid::medium, 0.0f); }}), -60.0, false, true);
    measure("zmiana cieczy: woda / ciekły azot / kwas siarkowy / lustro cieczy / brak", sceneAutomation({
        [&] { setParam(*p, pid::liquid, 1.0f); }, [&] { setParam(*p, pid::liquid, 4.0f); },
        [&] { setParam(*p, pid::liquid, 13.0f); }, [&] { setParam(*p, pid::freeSurface, 1.0f); },
        [&] { setParam(*p, pid::liquidTemperature, 80.0f); }, [&] { setParam(*p, pid::liquid, 0.0f); }}), -60.0, false, true);
    measure("drobne ruchy słuchacza (wysokość +-1 cm)", sceneAutomation({
        [&] { setParam(*p, pid::lisZ, 0.452f); }, [&] { setParam(*p, pid::lisZ, 0.448f); }}), -60.0, false, true);
    measure("zmiana tylko długości sali 7 / 9 m", sceneAutomation({
        [&] { setParam(*p, pid::length, 9.0f); }, [&] { setParam(*p, pid::length, 7.0f); }}), -60.0, false, true);
    measure("przełączanie jakości szkic / pełna", sceneAutomation({
        [&] { setParam(*p, pid::quality, 0.0f); }, [&] { setParam(*p, pid::quality, 1.0f); }}), -60.0, false, true);

    metric("czas rzeczywisty", "alokacje pamięci w processBlock podczas testów trzasków", static_cast<double>(rt.heap - heap0), "0");
    if (kLockProbe) metric("czas rzeczywisty", "blokady (mutex) w processBlock podczas testów trzasków", static_cast<double>(rt.locks - locks0), "0");
}

// Every liquid: simulation runs, output finite and at a sensible level, no real-time violations; Dry/Wet
// and Bypass keep the level of the dry signal unchanged.
void testLiquids() {
    std::printf("\n== Ciecze: każde środowisko, poziomy, Dry/Wet, Bypass\n");
    const double fs = 48000.0;
    const int block = 256;
    auto p = makeProcessor(fs, block);
    setParam(*p, pid::dry, -60.0f);
    setParam(*p, pid::wet, 0.0f);
    setParam(*p, pid::length, 10.0f); setParam(*p, pid::width, 6.0f); setParam(*p, pid::height, 3.0f);
    const int concrete = materialIndex("concrete_smooth");
    setParam(*p, pid::walls, static_cast<float>(concrete)); setParam(*p, pid::floorMat, static_cast<float>(concrete));
    setParam(*p, pid::ceiling, static_cast<float>(concrete));
    settle(*p, block);
    const auto x = pinkNoise(fs, 1.0, 0.25f, 5);
    auto rms = [](const std::vector<float>& v) { double e = 0; for (float a : v) e += static_cast<double>(a) * a; return std::sqrt(e / std::max<std::size_t>(1, v.size())); };
    const double inRms = rms(x);
    const long heap0 = rt.heap, locks0 = rt.locks;
    const auto& names = liquidNames();
    for (int i = 0; i <= space::kNumLiquids; ++i) {
        setParam(*p, pid::liquid, static_cast<float>(i));
        const int before = p->getFullDelivered();
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        bool ok = true;
        while (p->getFullDelivered() == before || p->isSimulationBusy()) {
            if (juce::Time::getMillisecondCounterHiRes() - t0 > 120000.0) { ok = false; break; }
            juce::Thread::sleep(10);
        }
        const double simMs = juce::Time::getMillisecondCounterHiRes() - t0;
        settle(*p, block);
        const auto y = run(*p, x, block);
        bool finite = true;
        for (const auto& ch : y) for (float v : ch) finite = finite && std::isfinite(v);
        const double levelDb = db20(rms(y[0]) / inRms);
        const std::string n = names[i].toStdString();
        const double c = space::computeMedium(buildMedium(p->state)).speedOfSound.value;
        metric("ciecze", n + ": c [m/s]", c);
        metric("ciecze", n + ": czas symulacji pełnej jakości [s]", simMs / 1000.0);
        // Long tails sum up to a high level (air in a concrete room: about +10 dB); the check guards against blow-ups.
        metric("ciecze", n + ": poziom Wet (szum różowy) [dB wzgl. wejścia]", levelDb, "-40..+30");
        check(ok && p->getLastSimulationError().isEmpty(), n + ": symulacja zakończona bez błędu");
        check(finite, n + ": wyjście skończone");
        check(levelDb > -40.0 && levelDb < 30.0, n + ": poziom pogłosu w rozsądnych granicach (bez eksplozji)");
    }
    metric("czas rzeczywisty", "alokacje pamięci w processBlock podczas testu cieczy", static_cast<double>(rt.heap - heap0), "0");
    if (kLockProbe) metric("czas rzeczywisty", "blokady (mutex) w processBlock podczas testu cieczy", static_cast<double>(rt.locks - locks0), "0");

    // Dry/Wet and Bypass with a liquid (water, free surface): with Wet off the output is the dry signal at 0 dB,
    // and Bypass passes the input unchanged: switching the effect off never changes the dry level.
    setParam(*p, pid::liquid, 1.0f);
    setParam(*p, pid::freeSurface, 1.0f);
    settle(*p, block);
    setParam(*p, pid::dry, 0.0f);
    setParam(*p, pid::wet, -60.0f);
    run(*p, std::vector<float>(static_cast<std::size_t>(0.5 * fs), 0.0f), block); // gain ramps + tail of the previous test
    p->prepareToPlay(fs, block);
    const auto yDry = run(*p, x, block);
    double maxDiff = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) maxDiff = std::max(maxDiff, static_cast<double>(std::abs(yDry[0][i] - x[i])));
    metric("ciecze", "Wet wyłączony (-60 dB), Dry 0 dB: max różnica wyjście - wejście", maxDiff, "< 1e-6");
    check(maxDiff < 1e-6, "woda: Dry 0 dB i Wet wyłączony = sygnał wejściowy bez zmian (bit w bit)");
    juce::AudioBuffer<float> bb(2, block);
    juce::MidiBuffer midi;
    double bypassDiff = 0.0;
    for (std::size_t pos = 0; pos + static_cast<std::size_t>(block) <= x.size(); pos += static_cast<std::size_t>(block)) {
        for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < block; ++i) bb.setSample(ch, i, x[pos + static_cast<std::size_t>(i)]);
        p->processBlockBypassed(bb, midi);
        for (int i = 0; i < block; ++i) bypassDiff = std::max(bypassDiff, static_cast<double>(std::abs(bb.getSample(0, i) - x[pos + static_cast<std::size_t>(i)])));
    }
    metric("ciecze", "Bypass: max różnica wyjście - wejście", bypassDiff, "0");
    check(bypassDiff < 1e-9, "Bypass przepuszcza sygnał bez zmiany głośności");
    // Dry + Wet together: the dry part keeps its level (output = dry + wet, nothing scaled by the mix).
    setParam(*p, pid::wet, -6.0f);
    run(*p, std::vector<float>(static_cast<std::size_t>(0.3 * fs), 0.0f), block);
    p->prepareToPlay(fs, block); // both runs start from empty convolvers
    const auto yMix = run(*p, x, block);
    setParam(*p, pid::dry, -60.0f);
    run(*p, std::vector<float>(static_cast<std::size_t>(3.0 * fs), 0.0f), block);
    p->prepareToPlay(fs, block);
    const auto yWet = run(*p, x, block);
    double mixErr = 0.0;
    for (std::size_t i = static_cast<std::size_t>(0.05 * fs); i < x.size(); ++i)
        mixErr = std::max(mixErr, static_cast<double>(std::abs(yMix[0][i] - (x[i] + yWet[0][i]))));
    metric("ciecze", "Dry 0 dB + Wet -6 dB: max odchyłka od (sucho + mokro osobno)", mixErr, "< 1e-3");
    check(mixErr < 1e-3, "miks Dry/Wet = suma ścieżek: suchy sygnał zachowuje poziom");
    setParam(*p, pid::liquid, 0.0f);
    setParam(*p, pid::freeSurface, 0.0f);
}

void testLayouts() {
    std::printf("\n== Konfiguracje kanałów\n");
    const double fs = 48000.0;
    struct L { int in, out; const char* name; };
    for (const L l : {L{1, 1, "mono -> mono"}, L{1, 2, "mono -> stereo"}, L{2, 2, "stereo -> stereo"}}) {
        auto p = makeProcessor(fs, 512, l.in, l.out);
        check(p->getTotalNumInputChannels() == l.in && p->getTotalNumOutputChannels() == l.out, std::string(l.name) + ": układ szyn przyjęty");
        setParam(*p, pid::dry, -60.0f);
        setParam(*p, pid::wet, 0.0f);
        settle(*p, 512);
        std::vector<float> x(static_cast<std::size_t>(0.5 * fs), 0.0f);
        x[0] = 1.0f;
        const auto y = run(*p, x, 512);
        double e = 0.0;
        bool finite = true;
        for (const auto& ch : y) for (float v : ch) { e += static_cast<double>(v) * v; finite = finite && std::isfinite(v); }
        check(finite && e > 1e-6, std::string(l.name) + ": sygnał mokry obecny i skończony");
        if (l.out == 2) {
            double sll = 0, srr = 0, slr = 0;
            for (std::size_t i = static_cast<std::size_t>(0.1 * fs); i < x.size(); ++i) {
                sll += static_cast<double>(y[0][i]) * y[0][i]; srr += static_cast<double>(y[1][i]) * y[1][i]; slr += static_cast<double>(y[0][i]) * y[1][i];
            }
            const double corr = slr / std::sqrt(sll * srr);
            metric("stereo", std::string(l.name) + ": korelacja L/R ogona (od 100 ms)", corr, "< 0.3");
            check(std::abs(corr) < 0.3, std::string(l.name) + ": kanały L/R zdekorelowane w ogonie");
            metric("stereo", std::string(l.name) + ": balans L/R [dB]", 10.0 * std::log10(sll / srr), "|x| < 1.5");
        }
    }
}

struct CpuResult { double fs; int block; double meanPct, p99Pct, p999Pct, maxPct; };

std::vector<CpuResult> testCpu(const char* scenario, const std::function<void(SpaceReverbProcessor&)>& setup,
                               const std::vector<double>& rates, const std::vector<int>& blocks, double seconds) {
    std::printf("\n== Obciążenie CPU: %s\n", scenario);
    std::vector<CpuResult> out;
    for (double fs : rates) {
        auto p = makeProcessor(fs, blocks.back());
        setup(*p);
        const auto tSim = juce::Time::getMillisecondCounterHiRes();
        if (!settle(*p, blocks.back(), 300000)) { check(false, "symulacja zakończona (fs " + std::to_string(static_cast<int>(fs)) + ")"); continue; }
        const double simMs = juce::Time::getMillisecondCounterHiRes() - tSim;
        metric("symulacja", std::string(scenario) + ": czas do pełnej jakości przy " + std::to_string(static_cast<int>(fs)) + " Hz [ms]", simMs);
        for (int block : blocks) {
            p->prepareToPlay(fs, block); // same rate: keeps the IR, resets the convolvers
            const auto x = noise(fs, seconds, 0.25f, 3);
            juce::AudioBuffer<float> buf(2, block);
            std::vector<double> times;
            for (std::size_t pos = 0; pos + static_cast<std::size_t>(block) <= x.size(); pos += static_cast<std::size_t>(block)) {
                for (int c = 0; c < 2; ++c) buf.copyFrom(c, 0, x.data() + pos, block);
                const auto t0 = std::chrono::steady_clock::now();
                processTracked(*p, buf);
                times.push_back(std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
            }
            std::sort(times.begin(), times.end());
            const double budget = block / fs;
            double mean = 0.0;
            for (double t : times) mean += t;
            mean /= static_cast<double>(times.size());
            auto pct = [&](double q) { return 100.0 * times[static_cast<std::size_t>(q * static_cast<double>(times.size() - 1))] / budget; };
            const CpuResult r{fs, block, 100.0 * mean / budget, pct(0.99), pct(0.999), 100.0 * times.back() / budget};
            out.push_back(r);
            std::printf("     fs %6.0f  bufor %4d: średnio %6.2f %%  p99 %6.2f %%  p99.9 %6.2f %%  maks %7.2f %% budżetu bloku\n", fs, block, r.meanPct, r.p99Pct, r.p999Pct, r.maxPct);
        }
    }
    return out;
}

void testSoak(double seconds, bool realTime) {
    std::printf("\n== Długa praca (soak): %.0f s audio z automatyzacją%s\n", seconds, realTime ? ", w tempie czasu rzeczywistego" : "");
    const auto wallStart = std::chrono::steady_clock::now();
    const double fs = 48000.0;
    const int block = 256;
    auto p = makeProcessor(fs, block);
    setParam(*p, pid::dry, -6.0f);
    settle(*p, block);
    const long heap0 = rt.heap, locks0 = rt.locks;
    const int full0 = p->getFullDelivered(), drafts0 = p->getDraftsDelivered();
    space::Random rng(99);
    const int params[] = {0, 1, 2, 3}; // which kind of change
    juce::AudioBuffer<float> buf(2, block);
    const auto total = static_cast<std::size_t>(seconds * fs);
    const auto pink = pinkNoise(fs, 10.0, 0.5f, 5);
    double peak = 0.0;
    bool finite = true;
    long rssStart = -1;
    std::vector<double> minuteRms;
    double acc = 0.0;
    std::size_t accN = 0;
    for (std::size_t pos = 0; pos < total; pos += block) {
        if (pos % static_cast<std::size_t>(3.0 * fs) < static_cast<std::size_t>(block)) {
            switch (params[(pos / static_cast<std::size_t>(3.0 * fs)) % 4]) {
                case 0: setParam(*p, pid::length, static_cast<float>(4.0 + 10.0 * rng.uniform())); break;
                case 1: setParam(*p, pid::walls, static_cast<float>(static_cast<int>(rng.uniform() * 10.0))); break;
                case 2: setParam(*p, pid::srcX, static_cast<float>(0.1 + 0.4 * rng.uniform())); break;
                default: setParam(*p, pid::medium, rng.uniform() < 0.3 ? 2.0f : 0.0f); break;
            }
        }
        for (int c = 0; c < 2; ++c) buf.copyFrom(c, 0, pink.data() + (pos % (pink.size() - block)), block);
        setParam(*p, pid::wet, static_cast<float>(-12.0 + 6.0 * std::sin(static_cast<double>(pos) / fs)));
        processTracked(*p, buf);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < block; ++i) {
                const float v = buf.getSample(c, i);
                finite = finite && std::isfinite(v);
                peak = std::max(peak, static_cast<double>(std::abs(v)));
                acc += static_cast<double>(v) * v; ++accN;
            }
        if (accN >= static_cast<std::size_t>(60.0 * fs * 2)) { minuteRms.push_back(std::sqrt(acc / static_cast<double>(accN))); acc = 0.0; accN = 0; }
        if (realTime) {
            // Pace like a host: never run ahead of the wall clock.
            const double ahead = static_cast<double>(pos + block) / fs - std::chrono::duration<double>(std::chrono::steady_clock::now() - wallStart).count();
            if (ahead > 0.002) juce::Thread::sleep(static_cast<int>(ahead * 1000.0));
        } else if (pos % (64 * block) == 0) {
            juce::Thread::sleep(1); // give the worker some time
        }
        if (rssStart < 0 && pos > static_cast<std::size_t>(30.0 * fs)) rssStart = residentKb();
    }
    juce::Thread::sleep(500);
    settle(*p, block);
    const long rssEnd = residentKb();
    check(finite, "soak: wyjście zawsze skończone (brak NaN/inf)");
    metric("długa praca", "soak: szczyt wyjścia [dBFS] (wejście różowy szum -6 dBFS)", db20(peak), "< +6");
    check(peak < 2.0, "soak: brak niekontrolowanego wzrostu poziomu");
    metric("długa praca", "soak: nowych IR w trakcie (szkic + pełne)", static_cast<double>(p->getFullDelivered() - full0 + p->getDraftsDelivered() - drafts0));
    metric("czas rzeczywisty", "soak: alokacje pamięci w processBlock", static_cast<double>(rt.heap - heap0), "0");
    if (kLockProbe) metric("czas rzeczywisty", "soak: blokady (mutex) w processBlock", static_cast<double>(rt.locks - locks0), "0");
    if (rssStart > 0 && rssEnd > 0) {
        metric("długa praca", "soak: przyrost pamięci RSS od 30 s do końca [MB]", static_cast<double>(rssEnd - rssStart) / 1024.0, "< 64");
        check(rssEnd - rssStart < 64 * 1024, "soak: brak wycieku pamięci (zużyte zestawy IR są zwalniane)");
    }
}

void renderListening(const juce::File& dir) {
    std::printf("\n== Pliki do odsłuchu -> %s\n", dir.getFullPathName().toRawUTF8());
    dir.createDirectory();
    const double fs = 48000.0;
    const int block = 512;
    struct Scene { const char* folder; std::function<void(SpaceReverbProcessor&)> setup; };
    const int concrete = materialIndex("concrete_smooth"), plaster = materialIndex("plaster_smooth");
    const std::vector<Scene> scenes = {
        {"01_pokoj_domyslny", [](SpaceReverbProcessor&) {}},
        {"02_sala_betonowa_30x20x12", [&](SpaceReverbProcessor& p) {
            setParam(p, pid::length, 30.0f); setParam(p, pid::width, 20.0f); setParam(p, pid::height, 12.0f);
            setParam(p, pid::walls, static_cast<float>(concrete)); setParam(p, pid::ceiling, static_cast<float>(concrete)); }},
        {"03_pokoj_hel", [](SpaceReverbProcessor& p) { setParam(p, pid::medium, 2.0f); }},
        {"04_proznia", [](SpaceReverbProcessor& p) { setParam(p, pid::medium, 1.0f); }},
        {"05_sala_tynk_96kHz", [&](SpaceReverbProcessor& p) {
            setParam(p, pid::length, 16.0f); setParam(p, pid::width, 11.0f); setParam(p, pid::height, 6.0f);
            setParam(p, pid::walls, static_cast<float>(plaster)); }},
    };
    struct Signal { const char* name; std::vector<float> (*make)(double); };
    const std::vector<Signal> signals = {
        {"impuls", [](double f) { std::vector<float> x(static_cast<std::size_t>(0.5 * f), 0.0f); x[10] = 1.0f; return x; }},
        {"sweep_20Hz-20kHz", [](double f) { return logSweep(f, 6.0, 0.5f); }},
        {"szum_rozowy", [](double f) { return pinkNoise(f, 1.5, 0.5f, 3); }},
        {"perkusja", [](double f) { return drums(f, 4.0); }},
    };
    for (const auto& sc : scenes) {
        const double rate = juce::String(sc.folder).contains("96kHz") ? 96000.0 : fs;
        auto p = makeProcessor(rate, block);
        setParam(*p, pid::dry, -60.0f);
        setParam(*p, pid::wet, 0.0f);
        sc.setup(*p);
        juce::Thread::sleep(100);
        settle(*p, block, 300000);
        const auto sub = dir.getChildFile(sc.folder);
        sub.createDirectory();
        for (const auto& sg : signals) {
            auto x = sg.make(rate);
            x.resize(x.size() + static_cast<std::size_t>(15.0 * rate), 0.0f); // room for the longest tail (trimmed below)
            p->prepareToPlay(rate, block); // clean convolver state per file
            auto y = run(*p, x, block);
            // Trim trailing silence below -90 dBFS, keep 0.2 s.
            std::size_t last = 0;
            for (const auto& ch : y) for (std::size_t i = 0; i < ch.size(); ++i) if (std::abs(ch[i]) > 3e-5f) last = std::max(last, i);
            const auto len = std::min(x.size(), last + static_cast<std::size_t>(0.2 * rate));
            for (auto& ch : y) ch.resize(std::max<std::size_t>(len, 1));
            // Normalise each file to -1 dBFS peak (vacuum stays silent); the gain is printed.
            double pk = 0.0;
            for (const auto& ch : y) for (float v : ch) pk = std::max(pk, static_cast<double>(std::abs(v)));
            if (pk > 0.0) for (auto& ch : y) for (auto& v : ch) v = static_cast<float>(v * 0.89 / pk);
            const bool ok = writeWav(sub.getChildFile(juce::String(sg.name) + "_mokry.wav"), y, rate);
            std::vector<std::vector<float>> dryCh(2, std::vector<float>(sg.make(rate)));
            writeWav(sub.getChildFile(juce::String(sg.name) + "_suchy.wav"), dryCh, rate);
            std::printf("     %s/%s: %s (normalizacja %+.1f dB)\n", sc.folder, sg.name, ok ? "zapisano" : "BŁĄD", pk > 0 ? db20(0.89 / pk) : 0.0);
        }
    }
    // Automation demo: tone and drums while the room changes (listen for clicks; the processor's
    // own output, not normalised).
    {
        auto p = makeProcessor(fs, 256);
        setParam(*p, pid::dry, -6.0f);
        setParam(*p, pid::wet, -6.0f);
        settle(*p, 256);
        auto x = drums(fs, 12.0);
        const auto tone = sine(fs, 440.0, 12.0, 0.2f);
        for (std::size_t i = 0; i < x.size(); ++i) x[i] = 0.5f * x[i] + tone[i];
        const int concrete2 = materialIndex("concrete_smooth");
        const std::vector<std::function<void()>> steps = {
            [&] { setParam(*p, pid::length, 20.0f); }, [&] { setParam(*p, pid::walls, static_cast<float>(concrete2)); },
            [&] { setParam(*p, pid::medium, 2.0f); }, [&] { setParam(*p, pid::medium, 1.0f); },
            [&] { setParam(*p, pid::medium, 0.0f); }, [&] { setParam(*p, pid::length, 6.0f); }};
        const auto y = run(*p, x, 256, [&](std::size_t pos) {
            const auto every = static_cast<std::size_t>(2.0 * fs) / 256 * 256;
            if (pos > 0 && pos % every == 0) steps[(pos / every - 1) % steps.size()]();
            juce::Thread::sleep(2); // let the worker deliver IRs while "playing"
        });
        writeWav(dir.getChildFile("06_automatyzacja_ton_i_perkusja.wav"), y, fs);
        std::printf("     06_automatyzacja_ton_i_perkusja.wav: zapisano\n");
    }
}
} // namespace

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI juceInit;
    juce::String renderDir;
    bool renderOnly = false;
    for (int i = 1; i < argc; ++i) {
        const juce::String a(argv[i]);
        if (a == "--full") quick = false;
        else if (a == "--quick") quick = true;
        else if (a == "--render" && i + 1 < argc) renderDir = argv[++i];
        else if (a == "--render-only" && i + 1 < argc) { renderDir = argv[++i]; renderOnly = true; }
    }
    if (renderOnly) { renderListening(juce::File::getCurrentWorkingDirectory().getChildFile(renderDir)); return 0; }
    std::printf("SPACE REVERB – test jakości i wydajności wtyczki (%s)\n", quick ? "szybki" : "pełny");
    std::printf("Sonda blokad (mutex) w wątku audio: %s\n", kLockProbe ? "aktywna (Linux)" : "niedostępna na tej platformie");

    testLatency();
    testState();
    std::map<std::string, double> clicks;
    testClicks(clicks);
    testLiquids();
    testLayouts();

    const std::vector<double> rates = quick ? std::vector<double>{44100.0, 48000.0, 96000.0, 192000.0}
                                            : std::vector<double>{44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0};
    const std::vector<int> blocks = quick ? std::vector<int>{32, 128, 512, 2048} : std::vector<int>{32, 64, 128, 256, 512, 1024, 2048};
    const double cpuSeconds = quick ? 4.0 : 15.0;
    auto cpuDefault = testCpu("pokój domyślny 8x6x3.5 m", [](SpaceReverbProcessor&) {}, rates, blocks, cpuSeconds);
    const int concrete = materialIndex("concrete_smooth");
    auto cpuBig = testCpu("najcięższy przypadek: sala betonowa 50x40x25 m (IR do 15 s)", [&](SpaceReverbProcessor& p) {
        setParam(p, pid::length, 50.0f); setParam(p, pid::width, 40.0f); setParam(p, pid::height, 25.0f);
        setParam(p, pid::walls, static_cast<float>(concrete)); setParam(p, pid::floorMat, static_cast<float>(concrete));
        setParam(p, pid::ceiling, static_cast<float>(concrete)); }, quick ? std::vector<double>{48000.0, 192000.0} : rates, blocks, cpuSeconds);
    auto cpuLiquid = testCpu("ciecz: ciekły azot w zbiorniku stalowym 6x4x4 m (długi ogon)", [&](SpaceReverbProcessor& p) {
        const int steel = materialIndex("metal_smooth");
        setParam(p, pid::length, 6.0f); setParam(p, pid::width, 4.0f); setParam(p, pid::height, 4.0f);
        setParam(p, pid::walls, static_cast<float>(steel)); setParam(p, pid::floorMat, static_cast<float>(steel));
        setParam(p, pid::ceiling, static_cast<float>(steel)); setParam(p, pid::liquid, 4.0f); }, {48000.0, 96000.0},
        quick ? std::vector<int>{64, 512} : blocks, cpuSeconds);
    for (const auto& r : cpuLiquid) {
        const std::string cfg = "ciekły azot, " + std::to_string(static_cast<int>(r.fs)) + " Hz, bufor " + std::to_string(r.block);
        metric("cpu", cfg + ": średnio [% czasu bloku]", r.meanPct, "< 100, cel < 50");
        metric("cpu", cfg + ": najgorszy 1 blok na 1000 (p99.9) [% czasu bloku]", r.p999Pct, "< 100");
        check(r.p999Pct < 100.0, cfg + ": bez przekroczeń czasu bloku");
    }
    double worstMean = 0.0;
    int overruns = 0, overrunsUpTo96k = 0;
    for (int k = 0; k < 2; ++k)
        for (const auto& r : k == 0 ? cpuDefault : cpuBig) {
            const std::string tag = k == 0 ? "pokój domyślny" : "sala 50x40x25 beton";
            const std::string cfg = tag + ", " + std::to_string(static_cast<int>(r.fs)) + " Hz, bufor " + std::to_string(r.block);
            metric("cpu", cfg + ": średnio [% czasu bloku]", r.meanPct, "< 100, cel < 50");
            metric("cpu", cfg + ": najgorszy 1 blok na 1000 (p99.9) [% czasu bloku]", r.p999Pct, "< 100");
            worstMean = std::max(worstMean, r.meanPct);
            if (r.p999Pct > 100.0) { ++overruns; if (r.fs <= 96000.0) ++overrunsUpTo96k; }
        }
    // Hard limit: real time must be possible on one core. Above 50 % the configuration is heavy for a
    // real session (recorded, flagged as a known issue: 15 s IRs at 176.4/192 kHz).
    check(worstMean < 100.0, "średnie obciążenie jednego rdzenia < 100 % czasu bloku we wszystkich konfiguracjach");
    metric("cpu", "najwyższe średnie obciążenie jednego rdzenia [% czasu bloku]", worstMean, "< 50 (cel)");
    check(worstMean < 50.0, "średnie obciążenie jednego rdzenia < 50 % czasu bloku (cel)", true);
    metric("cpu", "konfiguracje, w których 0.1 % bloków przekracza czas bloku (ryzyko trzasków)", overruns, "0");
    // Up to 96 kHz no configuration may overrun (fixed in PR #10). At 176.4/192 kHz with 15 s IRs the
    // margin on shared CI machines is small, so overruns there are recorded, not fatal.
    check(overrunsUpTo96k == 0, "do 96 kHz żaden blok (p99.9) nie przekracza czasu bloku");
    if (overruns > overrunsUpTo96k)
        std::printf("[UWAGA] %d konfiguracji 176,4/192 kHz przekracza czas bloku w 0,1 %% bloków na tej maszynie\n", overruns - overrunsUpTo96k);

    testSoak(quick ? 60.0 : 600.0, !quick);

    metric("czas rzeczywisty", "processBlock: wywołań łącznie", static_cast<double>(rt.blocks));
    metric("czas rzeczywisty", "processBlock: alokacje pamięci łącznie", static_cast<double>(rt.heap), "0");
    if (kLockProbe) metric("czas rzeczywisty", "processBlock: blokady mutex łącznie", static_cast<double>(rt.locks), "0");
    check(rt.heap == 0, "brak alokacji pamięci w wątku audio (processBlock)");
    if (kLockProbe) check(rt.locks == 0, "brak blokad (mutex) w wątku audio (processBlock)");

    if (renderDir.isNotEmpty()) renderListening(juce::File::getCurrentWorkingDirectory().getChildFile(renderDir));

    std::printf("\n%s (%d błędów, %d znanych błędów zgłoszonych do naprawy)\n", failures == 0 ? "WSZYSTKO OK" : "SĄ BŁĘDY", failures, knownIssues);
    return failures == 0 ? 0 : 1;
}
