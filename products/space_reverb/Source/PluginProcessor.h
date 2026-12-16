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
    void primeAndSubmit(std::unique_ptr<space::render::ConvolverSet> set, const std::function<bool()>& shouldStop);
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

    juce::AudioProcessorValueTreeState state;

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
