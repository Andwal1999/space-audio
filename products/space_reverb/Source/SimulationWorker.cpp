#include "SimulationWorker.h"
#include "PluginProcessor.h"
#include "SceneParameters.h"
#include "VisualSnapshot.h"
#include "space/acoustics/Analysis.h"
#include "space/acoustics/Simulator.h"
#include <limits>

namespace spacereverb {

SimulationWorker::SimulationWorker(SpaceReverbProcessor& p) : juce::Thread("SPACE simulation"), processor(p) {}
SimulationWorker::~SimulationWorker() { stopThread(4000); }

void SimulationWorker::markDirty() {
    const auto now = juce::Time::currentTimeMillis();
    if (!dirty.load() && !busy.load()) changeStartMs = now;
    lastChangeMs = now;
    dirty = true;
    cancelIfStale(false);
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

void SimulationWorker::markPresetChange() {
    // Set before the parameters change, so every markDirty() of this load already sees it.
    spillNext = true;
    cancel = true; // whatever runs now belongs to the old space
    if (!dirty.load()) changeStartMs = juce::Time::currentTimeMillis();
    markDirty();
}

void SimulationWorker::cancelIfStale(bool presetChange) {
    // A full-quality run of settings that have just changed is never wanted: stop it. A draft is allowed to
    // finish during an ordinary parameter drag (it is short and keeps the sound following the control),
    // but not when a whole new space was loaded.
    if (presetChange || runningFull.load()) cancel = true;
}

SimulationWorker::Timing SimulationWorker::getLastTiming() const {
    const juce::ScopedLock sl(timingLock);
    return lastTiming;
}

const SimulationWorker::CacheEntry* SimulationWorker::findCached(const std::string& key, double fs, bool draftAcceptable) {
    for (auto it = cache.begin(); it != cache.end(); ++it)
        if (it->key == key && it->sampleRate == fs && (draftAcceptable || !it->draft)) {
            cache.splice(cache.begin(), cache, it); // most recently used first
            return &cache.front();
        }
    return nullptr;
}

void SimulationWorker::addToCache(CacheEntry e) {
    for (auto it = cache.begin(); it != cache.end(); ++it)
        if (it->key == e.key && it->sampleRate == e.sampleRate) { cacheBytes -= it->bytes; cache.erase(it); break; }
    for (const auto& ir : e.irs) e.bytes += ir.size() * sizeof(float);
    if (e.bytes > kCacheMaxBytes / 2) return; // a single huge result (192 kHz, 15 s) is not worth keeping
    cacheBytes += e.bytes;
    cache.push_front(std::move(e));
    while (!cache.empty() && (cacheBytes > kCacheMaxBytes || cache.size() > kCacheMaxEntries)) {
        cacheBytes -= cache.back().bytes;
        cache.pop_back();
    }
}

void SimulationWorker::run() {
    while (!threadShouldExit()) {
        processor.freeRetiredSets();
        wait(20);
        if (!dirty || processor.getCurrentSampleRate() <= 0.0) continue;
        if (juce::Time::currentTimeMillis() - lastChangeMs.load() < 40) continue;
        busy = true;
        dirty = false;
        cancel = false;

        const bool full = juce::roundToInt(processor.state.getRawParameterValue(pid::quality)->load()) == 1;
        // The draft is skipped when the full-quality result of these settings is already known (cache).
        if (simulateOnce(true) && full && !dirty && !threadShouldExit()) simulateOnce(false);
        busy = false;
    }
}

bool SimulationWorker::simulateOnce(bool draft) {
    const double fs = processor.getCurrentSampleRate();
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    Timing timing;
    timing.draft = draft;
    auto scene = buildScene(processor.state, fs, draft);
    scene.simulation.cancel = &cancel;
    const auto key = space::sceneToJson(scene);
    // A full-quality result of the same settings serves a draft request too (and makes the full run unnecessary).
    std::string fullKey;
    if (draft) fullKey = space::sceneToJson(buildScene(processor.state, fs, false));
    timing.sceneMs = juce::Time::getMillisecondCounterHiRes() - t0;

    auto deliver = [&](std::unique_ptr<space::render::ConvolverSet> set, const VisualSnapshotPtr& snap, const juce::String& st) {
        const bool spill = spillNext.exchange(false);
        timing.spillover = spill;
        const auto tp = juce::Time::getMillisecondCounterHiRes();
        const bool handed = spill ? (processor.submitSpillover(std::move(set)), true)
                                  : processor.primeAndSubmit(std::move(set), [this] { return threadShouldExit() || cancel.load(); });
        timing.primeMs = juce::Time::getMillisecondCounterHiRes() - tp;
        if (!handed) { if (spill) spillNext = true; ++cancelledRuns; return false; }
        timing.totalMs = juce::Time::currentTimeMillis() - static_cast<double>(changeStartMs.load());
        {
            const juce::ScopedLock sl(timingLock);
            lastTiming = timing;
        }
        ++(timing.draft ? drafts : fulls);
        processor.publishVisualSnapshot(snap);
        setStatus(st);
        const juce::ScopedLock sl(statusLock);
        lastError.clear();
        return true;
    };
    auto makeSet = [](const std::vector<std::vector<float>>& irs, bool silent) {
        auto set = std::make_unique<space::render::ConvolverSet>();
        set->silent = silent;
        if (!silent) {
            std::int64_t onset = std::numeric_limits<std::int64_t>::max();
            for (const auto& ir : irs) {
                float peak = 0.0f;
                for (float v : ir) peak = std::max(peak, std::abs(v));
                std::size_t k = 0;
                while (k < ir.size() && std::abs(ir[k]) <= 1e-4f * peak) ++k;
                onset = std::min(onset, static_cast<std::int64_t>(k));
                set->channels.push_back(std::make_unique<space::render::Convolver>(ir));
            }
            set->onsetSamples = irs.empty() ? 0 : onset;
        }
        return set;
    };

    const CacheEntry* hit = draft ? findCached(fullKey, fs, false) : nullptr;
    if (hit == nullptr) hit = findCached(key, fs, draft);
    if (hit != nullptr) {
        ++cacheHits;
        timing.fromCache = true;
        timing.draft = hit->draft;
        const auto tc = juce::Time::getMillisecondCounterHiRes();
        auto set = makeSet(hit->irs, hit->silent);
        timing.convolverMs = juce::Time::getMillisecondCounterHiRes() - tc;
        const bool ok = deliver(std::move(set), hit->snapshot, hit->status);
        // A cached full-quality result needs no further run.
        return ok && hit->draft;
    }

    runningFull = !draft;
    setStatus(draft ? "Simulating (draft)..." : "Simulating (full quality)...");
    try {
        const auto ts = juce::Time::getMillisecondCounterHiRes();
        const auto result = space::simulate(scene);
        timing.simulateMs = juce::Time::getMillisecondCounterHiRes() - ts;
        runningFull = false;
        CacheEntry entry;
        entry.key = key;
        entry.sampleRate = fs;
        entry.draft = draft;
        entry.silent = result.silent;
        if (!result.silent)
            for (const auto& r : result.receivers) entry.irs.emplace_back(r.ir.begin(), r.ir.end());
        const auto tc = juce::Time::getMillisecondCounterHiRes();
        auto set = makeSet(entry.irs, entry.silent);
        timing.convolverMs = juce::Time::getMillisecondCounterHiRes() - tc;
        // Data for the editor (drawn on the message thread; the audio thread never sees it).
        entry.snapshot = makeVisualSnapshot(scene, result, draft, ++sequence);

        juce::String s;
        if (result.silent) {
            s = "VACUUM: sound does not propagate as an acoustic wave. The simulated path is silent (Dry is outside the simulation).";
        } else if (draft) {
            s << "Draft quality (computing full quality...) | IR " << juce::String(result.lengthS, 2)
              << " s, draft computed in " << juce::String(juce::roundToInt(result.elapsedS * 1000.0)) << " ms";
        } else {
            s << "Full quality"
              << " | V = " << juce::String(result.room.volume(), 1) << " m3"
              << " | c = " << juce::String(result.medium.speedOfSound.value, 1) << " m/s"
              << " | T30 @1 kHz (computed from model) = " << juce::String(entry.snapshot->decay[4].t30S, 2) << " s"
              << " | IR " << juce::String(result.lengthS, 2) << " s, computed in " << juce::String(juce::roundToInt(result.elapsedS * 1000.0)) << " ms";
            if (!result.warnings.empty() && result.medium.speedOfSound.confidence != space::Confidence::Analytic)
                s << " | values extrapolated (outside model range)";
        }
        entry.status = s;
        const auto snap = entry.snapshot;
        // Cached before the hand-over: even a result overtaken by a newer change is worth keeping (the user
        // may come back to it).
        addToCache(std::move(entry));
        return deliver(std::move(set), snap, s);
    } catch (const space::SimulationCancelled&) {
        runningFull = false;
        ++cancelledRuns;
        return false;
    } catch (const std::exception& e) {
        runningFull = false;
        setStatus(juce::String("Simulation error: ") + e.what());
        const juce::ScopedLock sl(statusLock);
        lastError = juce::String::fromUTF8(e.what());
        return false;
    }
}

} // namespace spacereverb
