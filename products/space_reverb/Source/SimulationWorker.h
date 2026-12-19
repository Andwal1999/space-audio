#pragma once
#include "VisualSnapshot.h"
#include "space/render/Convolver.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <list>
#include <string>

namespace spacereverb {

class SpaceReverbProcessor;

/**
 * Background thread that turns the current parameters into impulse responses and convolvers.
 * The audio thread never waits for it: results are handed over through an atomic pointer.
 * Settles 200 ms after the last change, renders a draft first, then (if selected) full quality.
 */
class SimulationWorker : public juce::Thread {
public:
    explicit SimulationWorker(SpaceReverbProcessor& p);
    ~SimulationWorker() override;

    void markDirty();
    /**
     * A whole new space was loaded (preset, DAW state): the next result is handed over as a spill-over
     * (the old reverb rings out naturally, the new one starts from the switch), a running simulation of the
     * old settings is stopped at once, and an already simulated result of the new settings is reused.
     */
    void markPresetChange();
    void run() override;

    /** Times of the last parameter change -> audible result (for tests and diagnostics), ms. */
    struct Timing {
        double sceneMs = 0, simulateMs = 0, convolverMs = 0, primeMs = 0, totalMs = 0;
        bool fromCache = false, draft = false, spillover = false;
    };
    Timing getLastTiming() const;
    int getCancelledRuns() const { return cancelledRuns.load(); }
    int getCacheHits() const { return cacheHits.load(); }

    /** Human-readable engine status for the editor (message thread). */
    juce::String getStatus() const;
    /** Number of draft / full-quality IR sets delivered so far (for tests and diagnostics). */
    int getDraftsDelivered() const { return drafts.load(); }
    int getFullDelivered() const { return fulls.load(); }
    /** True while a simulation is running or a parameter change is waiting to be simulated. */
    bool isBusy() const { return busy.load() || dirty.load(); }
    /** Last simulation error (empty when the last run succeeded). */
    juce::String getLastError() const;

private:
    /** Returns false if the run was cancelled (a newer change arrived) or failed. */
    bool simulateOnce(bool draft);
    void cancelIfStale(bool presetChange);
    void setStatus(const juce::String& s);

    SpaceReverbProcessor& processor;
    std::atomic<bool> dirty{true}, busy{false};
    std::atomic<bool> cancel{false};         // raised to stop the running simulation (it is stale)
    std::atomic<bool> runningFull{false};    // the running simulation is a full-quality one
    std::atomic<bool> spillNext{false};      // hand the next result over as a spill-over (preset change)
    std::atomic<juce::int64> changeStartMs{0};
    std::atomic<int> cancelledRuns{0}, cacheHits{0};
    mutable juce::CriticalSection timingLock;
    Timing lastTiming;

    // Recently simulated results (impulse responses + what the editor draws), most recent first, keyed by
    // the complete scene description. Switching back to a preset or setting heard a moment ago is then
    // immediate. Only the worker thread touches it.
    struct CacheEntry {
        std::string key;
        double sampleRate = 0.0;
        bool draft = false, silent = false;
        std::vector<std::vector<float>> irs;
        VisualSnapshotPtr snapshot;
        juce::String status;
        std::size_t bytes = 0;
    };
    std::list<CacheEntry> cache;
    std::size_t cacheBytes = 0;
    static constexpr std::size_t kCacheMaxBytes = 96u << 20;   // ~8 long stereo halls at 48 kHz
    static constexpr std::size_t kCacheMaxEntries = 16;
    const CacheEntry* findCached(const std::string& key, double fs, bool draftAcceptable);
    void addToCache(CacheEntry e);
    std::atomic<int> sequence{0};
    std::atomic<int> drafts{0}, fulls{0};
    std::atomic<juce::int64> lastChangeMs{0};
    mutable juce::CriticalSection statusLock;
    juce::String status{"Starting..."};
    juce::String lastError;
};

} // namespace spacereverb
