// Headless smoke test of the SPACE REVERB processor: simulation arrives, wet signal is a decaying
// reverb, vacuum gives exact silence on the wet path, parameter changes crossfade without clicks.
#include "../Source/PluginProcessor.h"
#include "../Source/SceneParameters.h"
#include "space/materials/MaterialLibrary.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>
#include <functional>
#include <cstdio>

using namespace spacereverb;

static int failures = 0;
static void check(bool ok, const char* what) {
    std::printf("[%s] %s\n", ok ? "OK" : "FAIL", what);
    if (!ok) ++failures;
}

static bool waitForStatus(SpaceReverbProcessor& p, const char* prefix, int timeoutMs) {
    const auto t0 = juce::Time::getMillisecondCounter();
    while (juce::Time::getMillisecondCounter() - t0 < static_cast<juce::uint32>(timeoutMs)) {
        if (p.getEngineStatus().startsWith(prefix)) return true;
        juce::Thread::sleep(20);
    }
    return false;
}

static bool waitForCount(const std::function<int()>& count, int target, int timeoutMs) {
    const auto t0 = juce::Time::getMillisecondCounter();
    while (juce::Time::getMillisecondCounter() - t0 < static_cast<juce::uint32>(timeoutMs)) {
        if (count() >= target) return true;
        juce::Thread::sleep(1);
    }
    return false;
}

static void setParam(SpaceReverbProcessor& p, const char* id, float plainValue) {
    auto* prm = p.state.getParameter(id);
    prm->setValueNotifyingHost(prm->convertTo0to1(plainValue));
}

// Feed an impulse and return per-channel output energy in [from, to) seconds (wet only, dry muted).
static double energyAfterImpulse(SpaceReverbProcessor& p, double from, double to, float* peakJump = nullptr) {
    const int block = 256, fs = 48000;
    const int total = static_cast<int>(to * fs);
    juce::AudioBuffer<float> buf(2, block);
    juce::MidiBuffer midi;
    double e = 0.0;
    float prev = 0.0f, maxJump = 0.0f;
    for (int pos = 0; pos < total; pos += block) {
        buf.clear();
        if (pos == 0) { buf.setSample(0, 0, 1.0f); buf.setSample(1, 0, 1.0f); }
        p.processBlock(buf, midi);
        for (int i = 0; i < block; ++i) {
            const double t = static_cast<double>(pos + i) / fs;
            const float v = buf.getSample(0, i);
            if (t >= from && t < to) e += static_cast<double>(v) * v;
            maxJump = std::max(maxJump, std::abs(v - prev));
            prev = v;
        }
    }
    if (peakJump) *peakJump = maxJump;
    return e;
}

int main() {
    juce::ScopedJuceInitialiser_GUI juceInit;
    std::unique_ptr<SpaceReverbProcessor> p(static_cast<SpaceReverbProcessor*>(createPluginFilter()));
    p->setPlayConfigDetails(2, 2, 48000.0, 256);
    p->prepareToPlay(48000.0, 256);
    setParam(*p, pid::dry, -60.0f);
    setParam(*p, pid::wet, 0.0f);

    const auto tStart = juce::Time::getMillisecondCounterHiRes();
    auto drafts = [&] { return p->getDraftsDelivered(); };
    auto fulls = [&] { return p->getFullDelivered(); };
    check(waitForCount(drafts, 1, 20000), "draft simulation arrived");
    const double draftMs = juce::Time::getMillisecondCounterHiRes() - tStart;
    check(waitForCount(fulls, 1, 60000), "full-quality simulation finished");
    const double fullMs = juce::Time::getMillisecondCounterHiRes() - tStart;
    std::printf("     TIMING after start: draft audible after %.0f ms, full quality after %.0f ms\n", draftMs, fullMs);
    std::printf("     status: %s\n", p->getEngineStatus().toRawUTF8());
    juce::Thread::sleep(100);
    energyAfterImpulse(*p, 0, 0.5); // let any crossfade finish
    const double early = energyAfterImpulse(*p, 0.0, 0.1);
    const double late = energyAfterImpulse(*p, 0.3, 0.4);
    std::printf("     wet energy 0-100 ms: %.3e, 300-400 ms: %.3e\n", early, late);
    check(early > 1e-6, "wet output present after an impulse");
    check(late < early, "wet output decays");

    // Materials: a hard room must ring much longer than the same room with absorbent surfaces.
    {
        auto lateEnergyWith = [&](const char* material) {
            const int idx = space::materials::MaterialLibrary::builtin().indexOf(material);
            const int f0 = fulls();
            setParam(*p, pid::walls, static_cast<float>(idx));
            setParam(*p, pid::floorMat, static_cast<float>(idx));
            setParam(*p, pid::ceiling, static_cast<float>(idx));
            waitForCount(fulls, f0 + 1, 60000);
            juce::Thread::sleep(100);
            energyAfterImpulse(*p, 0, 0.5);
            return energyAfterImpulse(*p, 0.3, 0.4);
        };
        const double hard = lateEnergyWith("concrete_smooth");
        const double soft = lateEnergyWith("acoustic_mineral_wool");
        std::printf("     late wet energy 300-400 ms: concrete %.3e, mineral wool %.3e\n", hard, soft);
        check(hard > 100.0 * soft, "materials change the sound (concrete rings far longer than mineral wool)");
        // Custom porous absorber on every surface, driven by its sliders.
        const int f0 = fulls();
        setParam(*p, pid::walls, static_cast<float>(customMaterialIndex()));
        setParam(*p, pid::floorMat, static_cast<float>(customMaterialIndex()));
        setParam(*p, pid::ceiling, static_cast<float>(customMaterialIndex()));
        check(waitForCount(fulls, f0 + 1, 60000), "custom absorber simulated");
        const double thin = (juce::Thread::sleep(100), energyAfterImpulse(*p, 0, 0.5), energyAfterImpulse(*p, 0.1, 0.2));
        const int f1 = fulls();
        setParam(*p, pid::customThickness, 200.0f);
        check(waitForCount(fulls, f1 + 1, 60000), "custom absorber re-simulated after a thickness change");
        const double thick = (juce::Thread::sleep(100), energyAfterImpulse(*p, 0, 0.5), energyAfterImpulse(*p, 0.1, 0.2));
        std::printf("     wet energy 100-200 ms: custom 50 mm %.3e, 200 mm %.3e\n", thin, thick);
        check(thick < thin, "thicker custom absorber absorbs more");
    }

    setParam(*p, pid::medium, 1.0f); // vacuum
    check(waitForStatus(*p, "VACUUM", 20000), "vacuum status shown");
    juce::Thread::sleep(100);
    energyAfterImpulse(*p, 0, 0.5);  // crossfade to silence
    const double vac = energyAfterImpulse(*p, 0.0, 1.0);
    std::printf("     vacuum wet energy: %.3e\n", vac);
    check(vac == 0.0, "vacuum: wet path is exactly silent");

    // Gases: the speed of sound used by the simulation follows the selected gas.
    struct GasCase { float index; const char* expectC; const char* what; };
    const GasCase gases[] = {{2.0f, "c = 98", "helium: c ~ 986 m/s used by the simulation"},
                             {6.0f, "c = 26", "CO2: c ~ 267 m/s used by the simulation"}};
    for (const auto& g : gases) {
        const int fBefore = fulls();
        setParam(*p, pid::medium, g.index);
        waitForCount(fulls, fBefore + 1, 60000);
        waitForStatus(*p, "Full quality", 60000);
        std::printf("     status: %s\n", p->getEngineStatus().toRawUTF8());
        check(p->getEngineStatus().contains(g.expectC), g.what);
    }
    {
        // Admixture: 50 % helium in air lies between the two.
        const int fBefore = fulls();
        setParam(*p, pid::medium, 0.0f);
        setParam(*p, pid::admixture, 2.0f); // Hel
        setParam(*p, pid::admixtureFraction, 50.0f);
        waitForCount(fulls, fBefore + 1, 60000);
        juce::Thread::sleep(300);
        waitForStatus(*p, "Full quality", 60000);
        const auto st = buildMedium(p->state);
        check(st.type == space::MediumType::Mixture && st.composition.size() == 2, "admixture builds a two-gas mixture");
        setParam(*p, pid::admixtureFraction, 0.0f);
        setParam(*p, pid::admixture, 0.0f);
    }

    setParam(*p, pid::medium, 0.0f);
    waitForStatus(*p, "Full quality", 60000);
    juce::Thread::sleep(200);
    const int d0 = drafts(), f0 = fulls();
    const auto tChange = juce::Time::getMillisecondCounterHiRes();
    setParam(*p, pid::length, 20.0f);
    check(waitForCount(drafts, d0 + 1, 20000), "draft after room change");
    const double changeDraftMs = juce::Time::getMillisecondCounterHiRes() - tChange;
    check(waitForCount(fulls, f0 + 1, 60000), "re-simulation after room change");
    std::printf("     TIMING after a room change: draft after %.0f ms, full quality after %.0f ms\n",
                changeDraftMs, juce::Time::getMillisecondCounterHiRes() - tChange);
    float jump = 0.0f;
    energyAfterImpulse(*p, 0.0, 1.0, &jump);
    std::printf("     largest sample-to-sample step: %.4f\n", jump);
    check(std::isfinite(jump) && jump < 2.0f, "no NaN/inf or runaway output");

    p->releaseResources();
    std::printf("%s\n", failures == 0 ? "ALL OK" : "FAILURES");
    return failures == 0 ? 0 : 1;
}
