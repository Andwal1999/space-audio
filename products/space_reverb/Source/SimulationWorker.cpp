#include "SimulationWorker.h"
#include "PluginProcessor.h"
#include "SceneParameters.h"
#include "VisualSnapshot.h"
#include "space/acoustics/Analysis.h"
#include "space/acoustics/Simulator.h"

namespace spacereverb {

SimulationWorker::SimulationWorker(SpaceReverbProcessor& p) : juce::Thread("SPACE simulation"), processor(p) {}
SimulationWorker::~SimulationWorker() { stopThread(4000); }

void SimulationWorker::markDirty() {
    lastChangeMs = juce::Time::currentTimeMillis();
    dirty = true;
    notify();
}

juce::String SimulationWorker::getStatus() const {
    const juce::ScopedLock sl(statusLock);
    return status;
}

juce::String SimulationWorker::getLastError() const {
    const juce::ScopedLock sl(statusLock);
    return lastError;
}

void SimulationWorker::setStatus(const juce::String& s) {
    const juce::ScopedLock sl(statusLock);
    status = s;
}

void SimulationWorker::run() {
    while (!threadShouldExit()) {
        processor.freeRetiredSets();
        wait(20);
        if (!dirty || processor.getCurrentSampleRate() <= 0.0) continue;
        if (juce::Time::currentTimeMillis() - lastChangeMs.load() < 40) continue;
        busy = true;
        dirty = false;

        const bool full = juce::roundToInt(processor.state.getRawParameterValue(pid::quality)->load()) == 1;
        simulateOnce(true);
        if (full && !dirty && !threadShouldExit()) simulateOnce(false);
        busy = false;
    }
}

void SimulationWorker::simulateOnce(bool draft) {
    const double fs = processor.getCurrentSampleRate();
    const auto scene = buildScene(processor.state, fs, draft);
    setStatus(draft ? "Simulating (draft)..." : "Simulating (full quality)...");
    try {
        const auto result = space::simulate(scene);
        auto set = std::make_unique<space::render::ConvolverSet>();
        set->silent = result.silent;
        if (!result.silent) {
            for (const auto& r : result.receivers) {
                std::vector<float> ir(r.ir.begin(), r.ir.end());
                set->channels.push_back(std::make_unique<space::render::Convolver>(ir));
            }
        }
        processor.primeAndSubmit(std::move(set), [this] { return threadShouldExit(); });
        ++(draft ? drafts : fulls);
        // Data for the editor (drawn on the message thread; the audio thread never sees it).
        processor.publishVisualSnapshot(makeVisualSnapshot(scene, result, draft, ++sequence));
        {
            const juce::ScopedLock sl(statusLock);
            lastError.clear();
        }

        juce::String s;
        if (result.silent) {
            s = "VACUUM: sound does not propagate as an acoustic wave. The simulated path is silent (Dry is outside the simulation).";
        } else if (draft) {
            s << "Draft quality (computing full quality...) | IR " << juce::String(result.lengthS, 2)
              << " s, draft computed in " << juce::String(juce::roundToInt(result.elapsedS * 1000.0)) << " ms";
        } else {
            const auto d = space::analyseDecay(result.receivers[0].ir, fs);
            s << "Full quality"
              << " | V = " << juce::String(result.room.volume(), 1) << " m3"
              << " | c = " << juce::String(result.medium.speedOfSound.value, 1) << " m/s"
              << " | T30 @1 kHz (computed from model) = " << juce::String(d[4].t30S, 2) << " s"
              << " | IR " << juce::String(result.lengthS, 2) << " s, computed in " << juce::String(juce::roundToInt(result.elapsedS * 1000.0)) << " ms";
            if (!result.warnings.empty() && result.medium.speedOfSound.confidence != space::Confidence::Analytic)
                s << " | values extrapolated (outside model range)";
        }
        setStatus(s);
    } catch (const std::exception& e) {
        setStatus(juce::String("Simulation error: ") + e.what());
        const juce::ScopedLock sl(statusLock);
        lastError = juce::String::fromUTF8(e.what());
    }
}

} // namespace spacereverb
