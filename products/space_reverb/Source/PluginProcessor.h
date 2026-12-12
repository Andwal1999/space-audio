#pragma once
#include "Presets.h"
#include "SimulationWorker.h"
#include "VisualSnapshot.h"
#include "space/render/Convolver.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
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

    /** Message thread: built-in and user presets. */
    PresetManager& getPresets() { return presets; }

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
    int fadePos = 0, fadeLen = 1;

    int maxBlock = 0;
    std::vector<float> mono, wetL, wetR, prevL, prevR;
    juce::SmoothedValue<float> dryGain, wetGain;
};

} // namespace spacereverb
