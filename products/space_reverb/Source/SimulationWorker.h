#pragma once
#include "space/render/Convolver.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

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
    void run() override;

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
    void simulateOnce(bool draft);
    void setStatus(const juce::String& s);

    SpaceReverbProcessor& processor;
    std::atomic<bool> dirty{true}, busy{false};
    std::atomic<int> sequence{0};
    std::atomic<int> drafts{0}, fulls{0};
    std::atomic<juce::int64> lastChangeMs{0};
    mutable juce::CriticalSection statusLock;
    juce::String status{"Starting..."};
    juce::String lastError;
};

} // namespace spacereverb
