#include "PluginEditor.h"

namespace spacereverb {

SpaceReverbEditor::SpaceReverbEditor(SpaceReverbProcessor& p)
    : AudioProcessorEditor(p), processor(p), generic(p) {
    title.setText("SPACE REVERB  -  stage 2b prototype (shoebox, air / vacuum)", juce::dontSendNotification);
    title.setFont(juce::FontOptions(16.0f, juce::Font::bold));
    status.setJustificationType(juce::Justification::topLeft);
    status.setFont(juce::FontOptions(13.0f));
    addAndMakeVisible(title);
    addAndMakeVisible(status);
    addAndMakeVisible(generic);
    setResizable(true, true);
    setSize(640, 760);
    startTimerHz(4);
}

void SpaceReverbEditor::paint(juce::Graphics& g) { g.fillAll(juce::Colour(0xff15171c)); }

void SpaceReverbEditor::resized() {
    auto r = getLocalBounds().reduced(10);
    title.setBounds(r.removeFromTop(24));
    status.setBounds(r.removeFromTop(48));
    generic.setBounds(r);
}

void SpaceReverbEditor::timerCallback() {
    const auto s = processor.getEngineStatus();
    status.setColour(juce::Label::textColourId, s.startsWith("VACUUM") ? juce::Colours::orange : juce::Colours::lightgrey);
    if (status.getText() != s) status.setText(s, juce::dontSendNotification);
}

} // namespace spacereverb
