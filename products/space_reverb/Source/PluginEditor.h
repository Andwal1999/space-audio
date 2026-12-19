#pragma once
#include "PluginProcessor.h"
#include "ui/ControlPanel.h"
#include "ui/MacroBar.h"
#include "ui/SignalChain.h"
#include "ui/EqView.h"
#include "ui/PresetBar.h"
#include "ui/ResponseView.h"
#include "ui/RoomView3D.h"
#include "ui/Theme.h"
#include "ui/WavePage.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace spacereverb {

/** One-line summary of the simulated response under the 3D view; a click opens or closes the full plot. */
class AnalysisBar : public juce::Component, public juce::SettableTooltipClient {
public:
    std::function<void()> onClick;
    bool expanded = false;
    juce::String text;
    void paint(juce::Graphics& g) override;
    void mouseUp(const juce::MouseEvent& e) override { if (e.mouseWasClicked() && onClick) onClick(); }
};

/** Help line at the bottom: the description of the control under the mouse. */
class HelpBar : public juce::Component {
public:
    void setText(const juce::String& t) { if (t != text) { text = t; repaint(); } }
    void paint(juce::Graphics& g) override;
private:
    juce::String text;
};

/**
 * SPACE REVERB editor: top bar (presets, A/B, undo, mode, help, settings), signal chain of the
 * modules, main view (3D space with the inspector, equalizers or waves), macro knobs and the help bar.
 * All texts come from ui/Strings (Polish by default).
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
    void mouseEnter(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;
    void mouseDown(const juce::MouseEvent& e) override;

    /** Test hooks (editor snapshot tool): the same actions as the buttons. */
    void selectBlock(int block);
    void setAdvanced(bool a);
    void setLearnMode(bool on);
    void setAnalysisExpanded(bool on);

private:
    void timerCallback() override;
    void showSettingsMenu();
    void updateStatus(const VisualSnapshotPtr& s);

    SpaceReverbProcessor& processor;
    ui::SpaceLookAndFeel lookAndFeel;
    ui::PresetBar presetBar;
    ui::SignalChain chain;
    ui::RoomView3D roomView;
    ui::ControlPanel controls;
    ui::ResponseView response;
    AnalysisBar analysis;
    ui::WavePage wavePage;
    ui::EqView eqView;
    ui::MacroBar macros;
    HelpBar help;
    int block = ui::SignalChain::Space;
    bool advanced = false;
    bool learn = false;
    VisualSnapshotPtr lastSnapshot;
};

} // namespace spacereverb
