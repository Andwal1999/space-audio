#pragma once
#include "../PluginProcessor.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <vector>

namespace spacereverb::ui {

/**
 * Side panel with the sections ROOM / MATERIALS / MEDIUM / SOURCE / LISTENER / MIX.
 * Each control is attached to a plugin parameter and carries a short description of what it
 * changes physically. BASIC mode hides the secondary controls; nothing is ever disabled silently.
 */
class ControlPanel : public juce::Component {
public:
    explicit ControlPanel(SpaceReverbProcessor& p);
    ~ControlPanel() override;

    void setAdvanced(bool a);
    /** Message thread: update computed read-outs (medium properties, positions in metres). */
    void refresh(const VisualSnapshotPtr& snapshot);

    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    struct Row;
    struct Section;
    void showSection(int index);
    void layoutSection();

    SpaceReverbProcessor& processor;
    std::vector<std::unique_ptr<Section>> sections;
    std::vector<std::unique_ptr<juce::TextButton>> tabs;
    juce::Viewport viewport;
    juce::Component content;
    int current = 0;
    bool advanced = false;
    bool creativeMode = false;
    int lastShape = -1;
    VisualSnapshotPtr snapshot;
};

} // namespace spacereverb::ui
