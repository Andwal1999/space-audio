#pragma once
#include "PluginProcessor.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace spacereverb {

/** Stage-2b editor: engine status line on top of JUCE's generic parameter editor. */
class SpaceReverbEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit SpaceReverbEditor(SpaceReverbProcessor& p);
    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    void timerCallback() override;
    SpaceReverbProcessor& processor;
    juce::Label title, status;
    juce::GenericAudioProcessorEditor generic;
};

} // namespace spacereverb
