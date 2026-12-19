// Preset switching in real time (audit 2026-12, docs/reports/audit-2026-12.md, section "Zmiana presetu").
//
//   SpaceReverbPresetSwitchBench [--fs 48000] [--block 256] [--csv FILE]
//
// The real processor runs on its own thread paced like an audio device (one block every block duration),
// with a 440 Hz tone on the input. The main thread applies presets like the editor does. Measured per
// switch: time of PresetManager::apply, time until the first new impulse response is handed to the audio
// thread (the reverb starts to change: draft, or a full result straight away), time until the full-quality
// response is in place, the longest audio callback and callbacks over the real-time budget during the switch,
// clicks (components above 8 kHz in the output; the input is a pure tone, so anything there is a
// discontinuity) and the largest jump of the reverb level between 20 ms windows.
// Uses only interfaces that exist in older versions too, so the same program measures before and after.
#include "../Source/PluginProcessor.h"
#include "../Source/SceneParameters.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <ctime>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>

using namespace spacereverb;
using Clock = std::chrono::steady_clock;

namespace {
double ms(Clock::time_point a, Clock::time_point b) { return std::chrono::duration<double, std::milli>(b - a).count(); }
double db(double x) { return 20.0 * std::log10(std::max(x, 1e-30)); }

/** CPU time used by the calling thread [ms]: a long callback with a short CPU time was preempted (machine load), not slow. */
double threadCpuMs() {
#if defined(__linux__)
    timespec ts{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) == 0) return static_cast<double>(ts.tv_sec) * 1e3 + static_cast<double>(ts.tv_nsec) * 1e-6;
#endif
    return -1.0;
}

struct Engine {
    SpaceReverbProcessor& p;
    double fs;
    int block;
    std::atomic<bool> run{true};
    std::thread thread;
    std::mutex lock;
    std::vector<float> out;               // left output, whole run
    std::vector<double> callbackMs;       // per block (wall clock)
    std::vector<double> callbackCpuMs;    // per block, CPU time of the audio thread (Linux; = wall elsewhere)
    std::atomic<std::int64_t> blocks{0};

    Engine(SpaceReverbProcessor& proc, double rate, int blk) : p(proc), fs(rate), block(blk) {
        p.setPlayConfigDetails(2, 2, fs, block);
        p.prepareToPlay(fs, block);
        thread = std::thread([this] { loop(); });
    }
    ~Engine() { run = false; thread.join(); }

    void loop() {
        juce::AudioBuffer<float> buf(2, block);
        juce::MidiBuffer midi;
        const auto period = std::chrono::duration<double>(static_cast<double>(block) / fs);
        auto next = Clock::now();
        double phase = 0.0;
        while (run) {
            for (int i = 0; i < block; ++i) {
                const float v = 0.25f * static_cast<float>(std::sin(phase));
                phase += 2.0 * juce::MathConstants<double>::pi * 440.0 / fs;
                buf.setSample(0, i, v);
                buf.setSample(1, i, v);
            }
            const auto t0 = Clock::now();
            const double c0 = threadCpuMs();
            p.processBlock(buf, midi);
            const auto t1 = Clock::now();
            const double c1 = threadCpuMs();
            {
                const std::lock_guard<std::mutex> g(lock);
                out.insert(out.end(), buf.getReadPointer(0), buf.getReadPointer(0) + block);
                callbackMs.push_back(ms(t0, t1));
                callbackCpuMs.push_back(c0 >= 0.0 ? c1 - c0 : ms(t0, t1));
            }
            ++blocks;
            next += std::chrono::duration_cast<Clock::duration>(period);
            std::this_thread::sleep_until(next);
        }
    }
    std::int64_t position() { const std::lock_guard<std::mutex> g(lock); return static_cast<std::int64_t>(out.size()); }
};

void setParam(SpaceReverbProcessor& p, const juce::String& id, float plain) {
    auto* prm = p.state.getParameter(id);
    prm->setValueNotifyingHost(prm->convertTo0to1(plain));
}

const Preset* find(SpaceReverbProcessor& p, const char* utf8) {
    const auto name = juce::String::fromUTF8(utf8);
    for (const auto& pr : p.getPresets().builtins()) if (pr.name == name) return &pr;
    std::printf("brak presetu: %s\n", utf8);
    return nullptr;
}

bool waitIdle(SpaceReverbProcessor& p, double timeoutS) {
    const auto t0 = Clock::now();
    juce::Thread::sleep(60);
    while (p.isSimulationBusy()) {
        if (ms(t0, Clock::now()) > timeoutS * 1000.0) return false;
        juce::Thread::sleep(5);
    }
    juce::Thread::sleep(300); // crossfade finished
    return true;
}

struct Result {
    juce::String label;
    double applyMs = 0, firstMs = -1, fullMs = -1, maxCallbackMs = 0, maxCallbackCpuMs = 0, clickDb = -200, jumpDb = 0;
    int overruns = 0;
};

// High-pass (4th order Butterworth, 8 kHz) peak of out[from, to) relative to the peak of the whole window.
double clickAtMs = 0.0;
double clickLevel(const std::vector<float>& x, std::size_t from, std::size_t to, double fs) {
    juce::dsp::IIR::Coefficients<float>::Ptr c1 = juce::dsp::IIR::Coefficients<float>::makeHighPass(fs, 8000.0f, 0.5412f);
    juce::dsp::IIR::Coefficients<float>::Ptr c2 = juce::dsp::IIR::Coefficients<float>::makeHighPass(fs, 8000.0f, 1.3066f);
    juce::dsp::IIR::Filter<float> f1(c1), f2(c2);
    double hp = 0.0, peak = 0.0;
    const std::size_t settle = static_cast<std::size_t>(0.02 * fs);
    for (std::size_t i = from; i < to && i < x.size(); ++i) {
        const float y = f2.processSample(f1.processSample(x[i]));
        if (i >= from + settle && std::abs(y) > hp) { hp = std::abs(y); clickAtMs = 1000.0 * static_cast<double>(i - from) / fs; }
        peak = std::max(peak, static_cast<double>(std::abs(x[i])));
    }
    return db(hp / std::max(peak, 1e-30));
}

// Largest change of the RMS level between consecutive 20 ms windows (dB).
double levelJump(const std::vector<float>& x, std::size_t from, std::size_t to, double fs) {
    const auto w = static_cast<std::size_t>(0.02 * fs);
    double prev = -1.0, worst = 0.0;
    for (std::size_t a = from; a + w <= to && a + w <= x.size(); a += w) {
        double e = 0.0;
        for (std::size_t i = a; i < a + w; ++i) e += static_cast<double>(x[i]) * x[i];
        const double r = std::sqrt(e / static_cast<double>(w));
        if (prev > 1e-6 && r > 1e-6) worst = std::max(worst, std::abs(db(r / prev)));
        prev = r;
    }
    return worst;
}

Result switchTo(SpaceReverbProcessor& p, Engine& e, const Preset& preset, const juce::String& label, double timeoutS = 60.0) {
    Result r;
    r.label = label;
    const int d0 = p.getDraftsDelivered(), f0 = p.getFullDelivered();
    const auto start = e.position();
    std::size_t cb0;
    { const std::lock_guard<std::mutex> g(e.lock); cb0 = e.callbackMs.size(); }
    const auto t0 = Clock::now();
    p.getPresets().apply(preset);
    r.applyMs = ms(t0, Clock::now());
    while (ms(t0, Clock::now()) < timeoutS * 1000.0) {
        const bool first = p.getDraftsDelivered() > d0 || p.getFullDelivered() > f0;
        if (first && r.firstMs < 0) r.firstMs = ms(t0, Clock::now());
        if (p.getFullDelivered() > f0) { r.fullMs = ms(t0, Clock::now()); break; }
        juce::Thread::sleep(1);
    }
    juce::Thread::sleep(400);
    const auto end = e.position();
    const double budget = 1000.0 * e.block / e.fs;
    {
        const std::lock_guard<std::mutex> g(e.lock);
        for (std::size_t i = cb0; i < e.callbackMs.size(); ++i) {
            r.maxCallbackMs = std::max(r.maxCallbackMs, e.callbackMs[i]);
            r.maxCallbackCpuMs = std::max(r.maxCallbackCpuMs, e.callbackCpuMs[i]);
            if (e.callbackMs[i] > budget) ++r.overruns;
        }
        if (std::getenv("SPACE_BENCH_DEBUG")) std::printf("    (start przełączenia: próbka %lld)\n", static_cast<long long>(start));
        r.clickDb = clickLevel(e.out, static_cast<std::size_t>(start), static_cast<std::size_t>(end), e.fs);
        r.jumpDb = levelJump(e.out, static_cast<std::size_t>(start), static_cast<std::size_t>(end), e.fs);
    }
    return r;
}

void print(const Result& r, FILE* csv) {
    if (std::getenv("SPACE_BENCH_DEBUG")) std::printf("    (najsilniejszy trzask %.1f ms po kliknięciu)\n", clickAtMs);
    std::printf("  %-58s apply %6.1f ms | pierwsza zmiana %7.0f ms | pełna jakość %7.0f ms | callback max %5.2f ms (CPU %5.2f ms), przekroczeń %d | trzaski %6.1f dB | skok poziomu %4.1f dB\n",
                r.label.toRawUTF8(), r.applyMs, r.firstMs, r.fullMs, r.maxCallbackMs, r.maxCallbackCpuMs, r.overruns, r.clickDb, r.jumpDb);
    if (csv) std::fprintf(csv, "%s;%.1f;%.0f;%.0f;%.2f;%d;%.1f;%.1f\n", r.label.toRawUTF8(), r.applyMs, r.firstMs, r.fullMs, r.maxCallbackMs, r.overruns, r.clickDb, r.jumpDb);
}
} // namespace

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI juceInit;
    juce::StringArray args;
    for (int i = 1; i < argc; ++i) args.add(juce::String::fromUTF8(argv[i]));
    const double fs = args.contains("--fs") ? args[args.indexOf("--fs") + 1].getDoubleValue() : 48000.0;
    const int block = args.contains("--block") ? args[args.indexOf("--block") + 1].getIntValue() : 256;
    FILE* csv = args.contains("--csv") ? std::fopen(args[args.indexOf("--csv") + 1].toRawUTF8(), "w") : nullptr;
    if (csv) std::fprintf(csv, "zmiana;apply_ms;pierwsza_zmiana_ms;pelna_jakosc_ms;callback_max_ms;przekroczenia;trzaski_db;skok_db\n");

    std::unique_ptr<SpaceReverbProcessor> p(static_cast<SpaceReverbProcessor*>(createPluginFilter()));
    setParam(*p, pid::dry, -60.0f); // the reverb alone: the switch is what is heard
    setParam(*p, pid::wet, 0.0f);
    Engine e(*p, fs, block);
    std::printf("SPACE REVERB – zmiana presetu w czasie rzeczywistym, fs %.0f Hz, bufor %d (budżet %.2f ms)\n", fs, block, 1000.0 * block / fs);
    if (!waitIdle(*p, 60.0)) std::printf("  (start: symulacja nie skończyła się w 60 s)\n");

    struct Step { const char* from; const char* to; const char* what; };
    const Step steps[] = {
        {"Małe studio", "Salon", "to samo środowisko (powietrze), mała -> mała sala"},
        {"Salon", "Kabina wokalna", "to samo środowisko, lekka -> najlżejsza"},
        {"Kabina wokalna", "Katedra", "lekka -> ciężka (duża sala, długi ogon)"},
        {"Katedra", "Hala przemysłowa", "ciężka -> ciężka"},
        {"Hala przemysłowa", "Basen pod wodą", "powietrze -> woda (inne środowisko)"},
        {"Basen pod wodą", "Kamienna komora z helem", "woda -> hel"},
        {"Kamienna komora z helem", "Zbiornik z ciekłym azotem", "hel -> ciekły azot"},
        {"Zbiornik z ciekłym azotem", "Endless Hall", "ciecz -> tryb kreatywny, najcięższy"},
        {"Endless Hall", "Małe studio", "najcięższy -> lekki"},
    };
    std::vector<Result> all;
    const int maxSteps = args.contains("--steps") ? args[args.indexOf("--steps") + 1].getIntValue() : 1000;
    int stepNo = 0;
    for (const auto& s : steps) {
        if (++stepNo > maxSteps) break;
        const auto* a = find(*p, s.from);
        const auto* b = find(*p, s.to);
        if (!a || !b) continue;
        p->getPresets().apply(*a);
        waitIdle(*p, 90.0);
        all.push_back(switchTo(*p, e, *b, juce::String::fromUTF8(s.from) + " -> " + juce::String::fromUTF8(s.to) + " (" + juce::String::fromUTF8(s.what) + ")"));
        print(all.back(), csv);
        waitIdle(*p, 90.0);
    }

    if (const char* dump = std::getenv("SPACE_BENCH_DUMP")) {
        const std::lock_guard<std::mutex> g(e.lock);
        if (FILE* f = std::fopen(dump, "wb")) { std::fwrite(e.out.data(), sizeof(float), e.out.size(), f); std::fclose(f); }
    }
    if (maxSteps < 1000) return 0;
    // Back to a preset heard a moment ago (A -> B -> A).
    if (const auto* a = find(*p, "Katedra"))
        if (const auto* b = find(*p, "Salon")) {
            p->getPresets().apply(*a); waitIdle(*p, 90.0);
            p->getPresets().apply(*b); waitIdle(*p, 90.0);
            all.push_back(switchTo(*p, e, *a, juce::String::fromUTF8("powrót: Katedra -> Salon -> Katedra")));
            print(all.back(), csv);
            waitIdle(*p, 90.0);
        }

    // Browsing: five presets clicked 300 ms apart, time until the last one is in full quality.
    {
        const char* names[] = {"Hala przemysłowa", "Katedra", "Endless Hall", "Kamienna komora", "Salon"};
        if (const auto* start = find(*p, "Małe studio")) { p->getPresets().apply(*start); waitIdle(*p, 90.0); }
        const auto t0 = Clock::now();
        const int f0 = p->getFullDelivered();
        for (int i = 0; i < 4; ++i) { if (const auto* q = find(*p, names[i])) p->getPresets().apply(*q); juce::Thread::sleep(300); }
        Result r;
        if (const auto* last = find(*p, names[4])) r = switchTo(*p, e, *last, juce::String::fromUTF8("przeglądanie: 5 presetów co 300 ms, czas od ostatniego kliknięcia"));
        r.label << juce::String::fromUTF8(" (pełne wyniki w trakcie: ") << (p->getFullDelivered() - f0 - 1) << juce::String::fromUTF8(", całość ") << juce::String(ms(t0, Clock::now()) / 1000.0, 1) << " s)";
        all.push_back(r);
        print(r, csv);
    }
    if (csv) std::fclose(csv);
    return 0;
}
