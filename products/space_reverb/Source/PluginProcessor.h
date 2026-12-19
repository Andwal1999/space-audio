#pragma once
#include "Presets.h"
#include "SimulationWorker.h"
#include "VisualSnapshot.h"
#include "wave/WaveParameters.h"
#include "space/modulation/WaveModulator.h"
#include "eq/EqParameters.h"
#include "eq/SpectrumTap.h"
#include "space/render/ParametricEq.h"
#include "space/render/Convolver.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <functional>
#include <atomic>
#include <memory>
#include <limits>
#include <mutex>

namespace spacereverb {

/**
 * SPACE REVERB processor (stage 2b). The audio thread only convolves and mixes; simulation runs
 * in SimulationWorker. New convolver sets arrive through `pending` and are crossfaded in.
 * Latency: 0 samples.
 */
class SpaceReverbProcessor : public juce::AudioProcessor, private juce::AudioProcessorValueTreeState::Listener {
public:
    SpaceReverbProcessor();
    ~SpaceReverbProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "SPACE REVERB"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 15.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    /** Worker thread: hand a finished set to the audio thread (replaces a set not yet taken). */
    void submitConvolvers(std::unique_ptr<space::render::ConvolverSet> set);
    /**
     * Worker thread: feed a new set with the recent input (the history ring written by the audio
     * thread), wait until the audio thread can take it, bring it up to date and hand it over.
     * A new IR then continues the reverb of what was already played instead of starting from
     * silence, so the crossfade has nothing to click on.
     */
    bool primeAndSubmit(std::unique_ptr<space::render::ConvolverSet> set, const std::function<bool()>& shouldStop);
    /**
     * Worker thread: hand over a set of a newly loaded space as a spill-over: no priming, no crossfade of
     * the outputs. The audio thread fades the input over from the old set to the new one (80 ms); the old
     * set's reverb then rings out naturally to its end while the new space builds up from the switch on.
     */
    void submitSpillover(std::unique_ptr<space::render::ConvolverSet> set);
    /** Diagnostics for tests: switch timings of the worker, sets handed over, cache hits. */
    SimulationWorker::Timing getLastSwitchTiming() const { return worker.getLastTiming(); }
    int getCancelledSimulations() const { return worker.getCancelledRuns(); }
    int getSimulationCacheHits() const { return worker.getCacheHits(); }
    /** Audio thread counter: sets that became audible (taken over). */
    int getSetsTakenOver() const { return setsTakenOver.load(); }
    bool isSpilloverRinging() const { return ringingActive.load(); }
    /** Worker thread: delete sets the audio thread has finished with. */
    void freeRetiredSets();
    double getCurrentSampleRate() const { return currentRate.load(); }
    juce::String getEngineStatus() const { return worker.getStatus(); }
    int getDraftsDelivered() const { return worker.getDraftsDelivered(); }
    int getFullDelivered() const { return worker.getFullDelivered(); }
    bool isSimulationBusy() const { return worker.isBusy(); }
    juce::String getLastSimulationError() const { return worker.getLastError(); }

    /** Worker thread: publish what the editor draws. Never called from or read by the audio thread. */
    void publishVisualSnapshot(VisualSnapshotPtr s);
    /** Message thread: the latest snapshot (may be null before the first simulation). */
    VisualSnapshotPtr getVisualSnapshot() const;

    /** Message thread: undo history of parameter changes (Cofnij / Ponów). Declared before `state`, which uses it. */
    juce::UndoManager undoManager{30000, 60};
    juce::AudioProcessorValueTreeState state;

    /**
     * Message thread: A/B comparison. The current settings are kept in the active slot and the other
     * slot is loaded (on first use the other slot starts as a copy of the current settings). The slots
     * live only while the plugin instance exists; the session stores the settings that are active.
     */
    void selectComparisonSlot(int slot);
    int getComparisonSlot() const { return comparisonSlot; }

    /** Message thread: newest wave surface state published by the audio thread (false if none new). */
    bool readWaveState(space::modulation::WaveState& out) { return waveStateOut.read(out); }
    /** Message thread: newest values of the modulated reverb stages (false if none new). */
    bool readWaveReadout(space::modulation::ModulationReadout& out) { return waveReadoutOut.read(out); }
    /** Message thread: modulation signal history (one value per generator step). */
    const space::modulation::FloatHistory& getWaveHistory() const { return waveHistory; }
    /** Generator steps per second at the current sample rate. */
    double getWaveStepRate() const { return currentRate.load() / space::modulation::WaveModulator::kControlInterval; }

    /** Message thread: built-in and user presets. */
    PresetManager& getPresets() { return presets; }

    /** Analyser taps of the equalizers (audio thread writes, editor reads; lock-free). */
    eq::SpectrumTaps& getSpectrumTaps() { return spectrum; }

private:
    PresetManager presets{state};
    std::array<juce::ValueTree, 2> comparison;
    int comparisonSlot = 0;
    void parameterChanged(const juce::String& id, float) override;
    void renderWet(space::render::ConvolverSet* set, const float* in, float* l, float* r, int n);

    mutable std::mutex snapshotLock;   // worker <-> message thread only
    VisualSnapshotPtr snapshot;
    SimulationWorker worker;
    std::atomic<double> currentRate{0.0};

    std::atomic<space::render::ConvolverSet*> pending{nullptr};
    // Sets the audio thread has finished with, waiting to be deleted by the worker. Several slots so
    // the audio thread never has to hold on to an old set while the worker is busy simulating.
    static constexpr int kRetiredSlots = 8;
    std::array<std::atomic<space::render::ConvolverSet*>, kRetiredSlots> retired{};
    space::render::ConvolverSet* current = nullptr;   // audio thread only
    space::render::ConvolverSet* previous = nullptr;  // audio thread only, fading out
    space::render::ConvolverSet* incoming = nullptr;  // audio thread only, catching up with the input before its crossfade
    int fadePos = 0, fadeLen = 1;
    // Spill-over (preset change): the replaced set rings out with its input faded to zero.
    space::render::ConvolverSet* ringing = nullptr;   // audio thread only
    std::int64_t ringRemaining = 0;                   // audio thread only: samples until its output is zero
    int spillLen = 1;                                 // input crossfade old -> new, samples
    std::int64_t spillEnd = 0;                        // audio thread: absolute index where both input fades are done
    std::int64_t spillOldAt = 0;                      // audio thread: where the old space's input starts to fade out
    static constexpr std::int64_t kNoSpill = std::numeric_limits<std::int64_t>::min();      // never spilled: history used as is
    static constexpr std::int64_t kSpillPending = std::numeric_limits<std::int64_t>::max(); // handed over, not yet taken: no history
    std::atomic<std::int64_t> spillAt{kNoSpill}; // absolute input index of the last spill-over
    std::atomic<int> setsTakenOver{0};
    std::atomic<bool> ringingActive{false};
    std::vector<float> inNew, inOld, ringL, ringR, zeros;  // audio thread scratch
    bool previousMuted = false;                       // audio thread: `previous` was ringing out (input is zero)
    /** Input-crossfade gain of the new set at absolute input index i (0 before the last spill-over). */
    float spillGain(std::int64_t i, std::int64_t at) const {
        if (at == kNoSpill) return 1.0f;
        if (i < at) return 0.0f;
        const auto k = i - at;
        if (k >= spillLen) return 1.0f;
        const float x = (static_cast<float>(k) + 0.5f) / static_cast<float>(spillLen);
        return 0.5f - 0.5f * std::cos(juce::MathConstants<float>::pi * x);
    }

    // Input history (mono convolver input) for priming new sets. Written only by the audio thread;
    // read by the worker without blocking the audio thread (samples are addressed by absolute index).
    std::vector<float> ring;
    std::size_t ringMask = 0;
    std::atomic<std::int64_t> written{0};      // absolute index of the next sample the audio thread writes
    std::atomic<bool> readyForNext{true};      // audio thread: no crossfade, no catch-up, nothing pending
    std::mutex ringLock;                       // worker <-> prepareToPlay only (never the audio thread)
    std::vector<float> catchIn, catchOut;      // audio thread scratch for catching up
    void readHistory(std::int64_t from, std::int64_t to, float* dst) const;
    void feedFromHistory(space::render::ConvolverSet& set, std::int64_t to, float* scratchIn, float* scratchOut, std::size_t chunk) const;

    // Equalizers: INPUT before everything (dry and reverb feed), REVERB on the wet signal only.
    space::render::ParametricEq inputEq, reverbEq;   // audio thread only (after prepareToPlay)
    eq::EqRefs inputEqRefs, reverbEqRefs;
    eq::SpectrumTaps spectrum;

    int maxBlock = 0;
    std::vector<float> mono, wetL, wetR, prevL, prevR;
    juce::SmoothedValue<float> dryGain, wetGain;

    // LIQUID WAVE GENERATOR: runs on the audio thread (allocation-free); the editor gets copies.
    WaveParameterReader waveParams{state};
    space::modulation::WaveSettings waveSettings;
    space::modulation::ModulationDepths waveDepths;
    space::modulation::WaveModulator waves;
    space::modulation::LatestValue<space::modulation::WaveState> waveStateOut;
    space::modulation::LatestValue<space::modulation::ModulationReadout> waveReadoutOut;
    space::modulation::FloatHistory waveHistory;
};

} // namespace spacereverb
