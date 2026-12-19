// LIQUID WAVE GENERATOR: audit measurement (docs/reports/audit-2026-12.md, point 6E).
//
//   SpaceReverbWaveAudit [--csv file] [--seconds s] [--render dir --input file.wav]
//
// --render: listening files in the default mix: generator off, the earlier defaults, the current defaults.
//
// Identical input through two identical plugin instances: generator OFF vs ON. Only the generator
// settings differ. Measured on the whole output (Dry + Wet, as a user hears it) and on the reverb alone:
//   RMS of the difference, largest sample difference, correlation, octave-band spectrum difference,
//   impulse response difference (impulses at several moments), level / balance variation over time,
//   and the wave signal read at the probe point.
// Cases: plugin defaults (only "on" switched), every wave type, frequency, amplitude, damping, probe distance.
// The audibility judgement uses published just-noticeable differences (see the report), printed beside each case.
#include "../Source/PluginProcessor.h"
#include "../Source/SceneParameters.h"
#include "space/core/Random.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

using namespace spacereverb;

namespace {
int failures = 0;
std::FILE* csv = nullptr;

void check(bool ok, const std::string& what) {
    std::printf("[%s] %s\n", ok ? "OK" : "FAIL", what.c_str());
    std::fflush(stdout);
    if (!ok) ++failures;
}
double db20(double x) { return 20.0 * std::log10(std::max(x, 1e-30)); }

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
    juce::MidiBuffer midi;
    for (int i = 0; i < static_cast<int>(0.3 * p.getSampleRate() / block) + 2; ++i) { buf.clear(); p.processBlock(buf, midi); }
    return true;
}

using Stereo = std::vector<std::vector<float>>;

struct ProbeStats { float mLo = 1e9f, mHi = -1e9f, wetLo = 1e9f, wetHi = -1e9f, panLo = 1e9f, panHi = -1e9f; };

Stereo run(SpaceReverbProcessor& p, const Stereo& x, int block, ProbeStats* ps = nullptr) {
    Stereo y(2, std::vector<float>(x[0].size(), 0.0f));
    juce::AudioBuffer<float> buf(2, block);
    juce::MidiBuffer midi;
    for (std::size_t pos = 0; pos < x[0].size(); pos += static_cast<std::size_t>(block)) {
        const int n = static_cast<int>(std::min<std::size_t>(static_cast<std::size_t>(block), x[0].size() - pos));
        buf.setSize(2, n, false, false, true);
        for (int c = 0; c < 2; ++c) buf.copyFrom(c, 0, x[static_cast<std::size_t>(c)].data() + pos, n);
        p.processBlock(buf, midi);
        for (int c = 0; c < 2; ++c) std::copy(buf.getReadPointer(c), buf.getReadPointer(c) + n, y[static_cast<std::size_t>(c)].data() + pos);
        space::modulation::ModulationReadout ro;
        if (ps != nullptr && p.readWaveReadout(ro)) {
            ps->mLo = std::min(ps->mLo, ro.m); ps->mHi = std::max(ps->mHi, ro.m);
            ps->wetLo = std::min(ps->wetLo, ro.wetDb); ps->wetHi = std::max(ps->wetHi, ro.wetDb);
            ps->panLo = std::min(ps->panLo, ro.pan); ps->panHi = std::max(ps->panHi, ro.pan);
        }
    }
    return y;
}

/** Test signal: pink noise with drum-like bursts (decaying noise hits every 0.5 s), the same for both instances. */
Stereo programme(double fs, double seconds, std::uint64_t seed) {
    space::Random rng(seed);
    std::vector<float> x(static_cast<std::size_t>(seconds * fs));
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double w = 2.0 * rng.uniform() - 1.0;
        b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520;
        b3 = 0.86650 * b3 + w * 0.3104856; b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
        const double pink = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362;
        b6 = w * 0.115926;
        const double t = static_cast<double>(i) / fs, tb = std::fmod(t, 0.5);
        const double hit = std::exp(-tb / 0.03) * (2.0 * rng.uniform() - 1.0);
        x[i] = static_cast<float>((0.02 * pink + 0.3 * hit) * std::min({1.0, t / 0.01, (seconds - t) / 0.01}));
    }
    return {x, x};
}

double rms(const std::vector<float>& x, std::size_t a, std::size_t b) {
    double s = 0.0;
    for (auto i = a; i < b; ++i) s += static_cast<double>(x[i]) * x[i];
    return std::sqrt(s / static_cast<double>(std::max<std::size_t>(1, b - a)));
}

/** Octave-band energies (63 Hz .. 16 kHz) of a segment, via one FFT. */
std::vector<double> octaveEnergies(const std::vector<float>& x, std::size_t a, std::size_t b, double fs) {
    int order = 1;
    while ((1u << order) < b - a) ++order;
    juce::dsp::FFT fft(order);
    std::vector<float> buf(static_cast<std::size_t>(2 << order), 0.0f);
    std::copy(x.begin() + static_cast<long>(a), x.begin() + static_cast<long>(b), buf.begin());
    fft.performFrequencyOnlyForwardTransform(buf.data());
    std::vector<double> out;
    const std::size_t n = std::size_t{1} << order;
    for (double fc = 63.0; fc < 17000.0; fc *= 2.0) {
        double e = 0.0;
        for (std::size_t k = 1; k < n / 2; ++k) {
            const double f = static_cast<double>(k) * fs / static_cast<double>(n);
            if (f >= fc / std::sqrt(2.0) && f < fc * std::sqrt(2.0)) e += static_cast<double>(buf[k]) * buf[k];
        }
        out.push_back(e);
    }
    return out;
}

struct Comparison {
    double diffRmsDb = 0, maxDiffDbfs = 0, correlation = 1, spectrumMaxDb = 0, levelRangeOn = 0, levelRangeOff = 0, balanceRangeOn = 0,
           balanceRangeOff = 0, meanLevelDb = 0;
};

/** Range (max - min) of a per-window dB measure after `skipS`. */
double rangeDbOf(const Stereo& y, double fs, double skipS, double winS, const std::function<double(std::size_t, std::size_t)>& f) {
    double lo = 1e300, hi = -1e300;
    const auto w = static_cast<std::size_t>(winS * fs);
    for (std::size_t a = static_cast<std::size_t>(skipS * fs); a + w <= y[0].size(); a += w) {
        const double v = db20(f(a, a + w));
        lo = std::min(lo, v); hi = std::max(hi, v);
    }
    return hi - lo;
}

Comparison compare(const Stereo& off, const Stereo& on, double fs, double skipS) {
    Comparison c;
    const auto a = static_cast<std::size_t>(skipS * fs), n = off[0].size();
    double dd = 0, ss = 0, xy = 0, xx = 0, yy = 0, md = 0;
    for (int ch = 0; ch < 2; ++ch)
        for (std::size_t i = a; i < n; ++i) {
            const double x = off[static_cast<std::size_t>(ch)][i], y = on[static_cast<std::size_t>(ch)][i];
            dd += (y - x) * (y - x); ss += x * x; xy += x * y; xx += x * x; yy += y * y; md = std::max(md, std::abs(y - x));
        }
    c.diffRmsDb = 10.0 * std::log10(std::max(dd, 1e-30) / std::max(ss, 1e-30));
    c.maxDiffDbfs = db20(md);
    c.correlation = xy / std::sqrt(std::max(xx * yy, 1e-60));
    c.meanLevelDb = 10.0 * std::log10(std::max(yy, 1e-30) / std::max(xx, 1e-30));
    // Long-term spectrum (sum of L and R): largest octave-band difference.
    const auto eOff = octaveEnergies(off[0], a, n, fs), eOn = octaveEnergies(on[0], a, n, fs);
    for (std::size_t k = 0; k < eOff.size(); ++k) c.spectrumMaxDb = std::max(c.spectrumMaxDb, std::abs(10.0 * std::log10(std::max(eOn[k], 1e-30) / std::max(eOff[k], 1e-30))));
    // Time variation: level in 100 ms windows; L/R balance in 100 ms windows.
    auto level = [](const Stereo& y) { return [&y](std::size_t p, std::size_t q) { return rms(y[0], p, q) + rms(y[1], p, q); }; };
    auto balance = [](const Stereo& y) { return [&y](std::size_t p, std::size_t q) { return rms(y[0], p, q) / std::max(rms(y[1], p, q), 1e-12); }; };
    c.levelRangeOn = rangeDbOf(on, fs, skipS, 0.1, level(on));
    c.levelRangeOff = rangeDbOf(off, fs, skipS, 0.1, level(off));
    c.balanceRangeOn = rangeDbOf(on, fs, skipS, 0.1, balance(on));
    c.balanceRangeOff = rangeDbOf(off, fs, skipS, 0.1, balance(off));
    return c;
}

/** Level variation of the ON output divided by the OFF output in 100 ms windows: the modulation itself. */
double modulationDepthDb(const Stereo& off, const Stereo& on, double fs, double skipS) {
    double lo = 1e300, hi = -1e300;
    const auto w = static_cast<std::size_t>(0.1 * fs);
    for (std::size_t a = static_cast<std::size_t>(skipS * fs); a + w <= off[0].size(); a += w) {
        const double r = db20((rms(on[0], a, a + w) + rms(on[1], a, a + w)) / std::max(rms(off[0], a, a + w) + rms(off[1], a, a + w), 1e-12));
        lo = std::min(lo, r); hi = std::max(hi, r);
    }
    return hi - lo;
}

/** Balance (L/R) variation of ON relative to OFF in 100 ms windows. */
double balanceDepthDb(const Stereo& off, const Stereo& on, double fs, double skipS) {
    double lo = 1e300, hi = -1e300;
    const auto w = static_cast<std::size_t>(0.1 * fs);
    for (std::size_t a = static_cast<std::size_t>(skipS * fs); a + w <= off[0].size(); a += w) {
        const double bOn = rms(on[0], a, a + w) / std::max(rms(on[1], a, a + w), 1e-12);
        const double bOff = rms(off[0], a, a + w) / std::max(rms(off[1], a, a + w), 1e-12);
        const double r = db20(bOn / bOff);
        lo = std::min(lo, r); hi = std::max(hi, r);
    }
    return hi - lo;
}

struct Case {
    std::string name;
    std::function<void(SpaceReverbProcessor&)> setup;
};

struct Rig {
    double fs = 48000.0;
    int block = 256;
    std::unique_ptr<SpaceReverbProcessor> off, on;
};

/** Both instances with identical room and mix; only the generator settings of `on` change per case. */
Rig makeRig(float dryDb, float wetDb) {
    Rig r;
    r.off = makeProcessor(r.fs, r.block);
    r.on = makeProcessor(r.fs, r.block);
    for (auto* p : {r.off.get(), r.on.get()}) { setParam(*p, pid::dry, dryDb); setParam(*p, pid::wet, wetDb); }
    check(settle(*r.off, r.block) && settle(*r.on, r.block), "symulacja gotowa (obie instancje)");
    return r;
}

/** The generator of `p` back to plugin defaults (every wave parameter to its default value). */
void waveDefaults(SpaceReverbProcessor& p) {
    for (auto* prm : p.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*>(prm))
            if (isWaveParameter(rp->getParameterID())) rp->setValueNotifyingHost(rp->getDefaultValue());
}

void runCase(Rig& rig, const Case& c, const Stereo& x, const char* mixName) {
    waveDefaults(*rig.on);
    setParam(*rig.on, wpid::enabled, 1.0f);
    c.setup(*rig.on);
    // Same pre-roll for both, so their convolvers hold the same input history.
    const auto pre = programme(rig.fs, 1.0, 5);
    run(*rig.off, pre, rig.block);
    run(*rig.on, pre, rig.block);
    ProbeStats ps;
    const auto yOff = run(*rig.off, x, rig.block);
    const auto yOn = run(*rig.on, x, rig.block, &ps);
    const auto cmp = compare(yOff, yOn, rig.fs, 0.5);
    const double mod = modulationDepthDb(yOff, yOn, rig.fs, 0.5), bal = balanceDepthDb(yOff, yOn, rig.fs, 0.5);
    std::printf("  %-44s m %5.2f..%5.2f | różnica RMS %6.1f dB, maks %6.1f dBFS, korelacja %.4f, widmo maks %4.2f dB | "
                "modulacja poziomu %5.2f dB p-p, balans L/P %5.2f dB p-p | śr. poziom %+5.2f dB\n",
                c.name.c_str(), ps.mLo, ps.mHi, cmp.diffRmsDb, cmp.maxDiffDbfs, cmp.correlation, cmp.spectrumMaxDb, mod, bal, cmp.meanLevelDb);
    if (csv != nullptr)
        std::fprintf(csv, "%s;%s;%.3f;%.3f;%.2f;%.2f;%.5f;%.2f;%.2f;%.2f;%.2f\n", mixName, c.name.c_str(), ps.mLo, ps.mHi, cmp.diffRmsDb,
                     cmp.maxDiffDbfs, cmp.correlation, cmp.spectrumMaxDb, mod, bal, cmp.meanLevelDb);
}

/** Impulse responses of the whole plugin taken at several moments: the generator makes them differ over time. */
void impulseResponses(Rig& rig, const std::function<void(SpaceReverbProcessor&)>& setup, const char* name) {
    waveDefaults(*rig.on);
    setParam(*rig.on, wpid::enabled, 1.0f);
    setup(*rig.on);
    const double fs = rig.fs;
    const auto len = static_cast<std::size_t>(1.5 * fs);
    Stereo silence(2, std::vector<float>(static_cast<std::size_t>(2.0 * fs), 0.0f));
    run(*rig.off, silence, rig.block);
    run(*rig.on, silence, rig.block);
    std::vector<Stereo> irsOn, irsOff;
    for (int k = 0; k < 4; ++k) {
        Stereo imp(2, std::vector<float>(len + static_cast<std::size_t>(0.37 * fs * k), 0.0f)); // impulses at different wave phases
        const std::size_t at = imp[0].size() - len;
        imp[0][at] = imp[1][at] = 1.0f;
        auto yOff = run(*rig.off, imp, rig.block), yOn = run(*rig.on, imp, rig.block);
        for (auto* y : {&yOff, &yOn}) for (auto& ch : *y) ch.erase(ch.begin(), ch.begin() + static_cast<long>(at));
        irsOff.push_back(yOff);
        irsOn.push_back(yOn);
    }
    double worstVsOff = -300, worstSpread = -300;
    for (int k = 0; k < 4; ++k) {
        const auto c = compare(irsOff[static_cast<std::size_t>(k)], irsOn[static_cast<std::size_t>(k)], fs, 0.0);
        worstVsOff = std::max(worstVsOff, c.diffRmsDb);
        const auto s = compare(irsOn[0], irsOn[static_cast<std::size_t>(k)], fs, 0.0);
        if (k > 0) worstSpread = std::max(worstSpread, s.diffRmsDb);
    }
    // The same for the OFF instance: its IR does not change with time.
    double offSpread = -300;
    for (int k = 1; k < 4; ++k) offSpread = std::max(offSpread, compare(irsOff[0], irsOff[static_cast<std::size_t>(k)], fs, 0.0).diffRmsDb);
    std::printf("  %-44s IR wł. vs wył.: różnica %6.1f dB | IR wł. w różnych chwilach: %6.1f dB | IR wył. w różnych chwilach: %6.1f dB\n",
                name, worstVsOff, worstSpread, offSpread);
    if (csv != nullptr) std::fprintf(csv, "IR;%s;%.2f;%.2f;%.2f\n", name, worstVsOff, worstSpread, offSpread);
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

/** Listening files in the plugin's default room and mix: off, earlier defaults (before the audit), current defaults. */
void render(const juce::File& dir, const juce::File& input) {
    const double fs = 48000.0;
    const int block = 256;
    Stereo x;
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r(fm.createReaderFor(input));
    if (r == nullptr || std::abs(r->sampleRate - fs) > 1.0) { check(false, "plik wejściowy 48 kHz: " + input.getFullPathName().toStdString()); return; }
    juce::AudioBuffer<float> b(2, static_cast<int>(r->lengthInSamples));
    r->read(&b, 0, b.getNumSamples(), 0, true, true);
    x = {std::vector<float>(b.getReadPointer(0), b.getReadPointer(0) + b.getNumSamples()),
         std::vector<float>(b.getReadPointer(1), b.getReadPointer(1) + b.getNumSamples())};
    for (auto& ch : x) ch.resize(ch.size() + static_cast<std::size_t>(2.0 * fs), 0.0f);
    dir.createDirectory();
    const auto stem = input.getFileNameWithoutExtension();
    struct Variant { const char* file; std::function<void(SpaceReverbProcessor&)> setup; };
    const Variant variants[] = {
        {"1_generator_wylaczony", [](SpaceReverbProcessor& p) { setParam(p, wpid::enabled, 0.0f); }},
        {"2_dawne_domyslne", [](SpaceReverbProcessor& p) {
             setParam(p, wpid::enabled, 1.0f);
             setParam(p, wpid::probeX, 0.35f); setParam(p, wpid::probeY, -0.1f); setParam(p, wpid::source(0, "damping"), 20.0f);
             setParam(p, wpid::modWet, 4.0f); setParam(p, wpid::modBrightness, 0.0f); setParam(p, wpid::modWidth, 0.0f); setParam(p, wpid::modPan, 30.0f); }},
        {"3_nowe_domyslne", [](SpaceReverbProcessor& p) { setParam(p, wpid::enabled, 1.0f); }},
    };
    for (const auto& v : variants) {
        auto p = makeProcessor(fs, block);
        v.setup(*p);
        check(settle(*p, block), std::string("symulacja gotowa: ") + v.file);
        const auto y = run(*p, x, block);
        check(writeWav(dir.getChildFile(stem + "_" + v.file + ".wav"), y, fs), std::string("zapisano ") + v.file);
    }
}

std::vector<Case> cases() {
    std::vector<Case> v;
    v.push_back({"domyślne (tylko włączony)", [](SpaceReverbProcessor&) {}});
    const char* types[] = {"sinusoida", "koncentryczna", "zmarszczki", "uderzeniowa", "interferencja", "turbulencja", "wir"};
    for (int t = 0; t < 7; ++t)
        v.push_back({std::string("rodzaj: ") + types[t], [t](SpaceReverbProcessor& p) { setParam(p, wpid::source(0, "type"), static_cast<float>(t)); }});
    for (float f : {0.05f, 0.2f, 2.0f, 8.0f})
        v.push_back({"częstotliwość " + juce::String(f, 2).toStdString() + " Hz", [f](SpaceReverbProcessor& p) { setParam(p, wpid::source(0, "freq"), f); }});
    for (float a : {10.0f, 50.0f, 100.0f})
        v.push_back({"amplituda " + std::to_string(static_cast<int>(a)) + " %", [a](SpaceReverbProcessor& p) { setParam(p, wpid::source(0, "amp"), a); }});
    for (float d : {0.0f, 60.0f})
        v.push_back({"tłumienie " + std::to_string(static_cast<int>(d)) + " %", [d](SpaceReverbProcessor& p) { setParam(p, wpid::source(0, "damping"), d); }});
    v.push_back({"punkt odczytu przy źródle fali", [](SpaceReverbProcessor& p) { setParam(p, wpid::probeX, -0.45f); setParam(p, wpid::probeY, 0.0f); }});
    v.push_back({"głębokość poziomu 12 dB", [](SpaceReverbProcessor& p) { setParam(p, wpid::modWet, 12.0f); }});
    v.push_back({"wszystkie cele (poziom, jasność, szer., pozycja, opóźn.)", [](SpaceReverbProcessor& p) {
                     setParam(p, wpid::modBrightness, 6.0f); setParam(p, wpid::modWidth, 50.0f); setParam(p, wpid::modDelay, 10.0f); }});
    return v;
}
} // namespace

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI juceInit;
    double seconds = 8.0;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--csv" && i + 1 < argc) csv = std::fopen(argv[++i], "w");
        else if (a == "--seconds" && i + 1 < argc) seconds = std::atof(argv[++i]);
        else if (a == "--render" && i + 2 < argc) {
            const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(argv[++i]));
            std::string in;
            if (std::string(argv[i + 1]) == "--input" && i + 2 < argc) { in = argv[i + 2]; i += 2; }
            render(dir, juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(in.c_str())));
            return failures == 0 ? 0 : 1;
        }
    }
    if (csv != nullptr) std::fprintf(csv, "miks;przypadek;m_min;m_max;roznica_rms_db;maks_roznica_dbfs;korelacja;widmo_maks_db;modulacja_pp_db;balans_pp_db;sredni_poziom_db\n");
    const auto x = programme(48000.0, seconds, 3);

    struct Mix { const char* name; float dry, wet; };
    for (const Mix& mix : {Mix{"domyślny miks (Dry 0 dB, Wet -6 dB)", 0.0f, -6.0f}, Mix{"sam pogłos (Dry wył., Wet -6 dB)", -60.0f, -6.0f}}) {
        std::printf("\n== %s\n", mix.name);
        auto rig = makeRig(mix.dry, mix.wet);
        // Sanity: both instances off = identical output (the comparison measures only the generator).
        {
            const auto a = run(*rig.off, x, rig.block), b = run(*rig.on, x, rig.block);
            const auto c = compare(a, b, rig.fs, 0.0);
            check(c.maxDiffDbfs < -200.0, std::string("dwie instancje bez generatora dają identyczne wyjście (różnica ") + juce::String(c.maxDiffDbfs, 1).toStdString() + " dBFS)");
        }
        for (const auto& c : cases()) runCase(rig, c, x, mix.name);
        impulseResponses(rig, [](SpaceReverbProcessor&) {}, "odpowiedź impulsowa, ustawienia domyślne");
        impulseResponses(rig, [](SpaceReverbProcessor& p) { setParam(p, wpid::modWet, 12.0f); setParam(p, wpid::modDelay, 10.0f); },
                         "odpowiedź impulsowa, poziom 12 dB + opóźn. 10 ms");
    }
    if (csv != nullptr) std::fclose(csv);
    std::printf("\nWYNIK: %s (%d błędów)\n", failures == 0 ? "OK" : "BŁĘDY", failures);
    return failures == 0 ? 0 : 1;
}
