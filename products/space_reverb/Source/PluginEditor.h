#pragma once
#include "PluginProcessor.h"
#include "ui/ControlPanel.h"
#include "ui/EqView.h"
#include "ui/PresetBar.h"
#include "ui/ResponseView.h"
#include "ui/RoomView3D.h"
#include "ui/Theme.h"
#include "ui/WavePage.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace spacereverb {

/**
 * SPACE REVERB editor (stage 7/8): 3D room view, side panel with the scene parameters and the
 * impulse response / decay panel. All texts come from ui/Strings (Polish by default).
 *
 * Threading: the editor runs on the message thread only. It reads parameters (atomics) and the
 * latest VisualSnapshot published by the simulation worker; it never talks to the audio thread.
 */
class SpaceReverbEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit SpaceReverbEditor(SpaceReverbProcessor& p);
    ~SpaceReverbEditor() override;
    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    void timerCallback() override;
    void setAdvanced(bool a);
    void showWaves(bool w);
    void showEq(bool eq);
    void updateViews();   // space / equalizers / waves: exactly one main view
    void updateStatus(const VisualSnapshotPtr& s);

    SpaceReverbProcessor& processor;
    ui::SpaceLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips{this, 600};
    juce::Label status;
    juce::TextButton basicButton, advancedButton, wavesButton;
    ui::PresetBar presetBar;
    ui::RoomView3D roomView;
    ui::ControlPanel controls;
    ui::ResponseView response;
    ui::WavePage wavePage;
    bool wavesShown = false;
    ui::EqView eqView;
    juce::TextButton spaceTab, eqTab;   // main view: 3D space, the equalizers or the waves (wavesButton)
    bool advanced = false;
    bool eqShown = false;
    VisualSnapshotPtr lastSnapshot;
};

} // namespace spacereverb
