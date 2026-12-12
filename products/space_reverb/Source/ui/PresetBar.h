#pragma once
#include "../PluginProcessor.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace spacereverb::ui {

/**
 * Strip under the header: preset browser (built-in + own presets, save, delete, folder) and the
 * PHYSICAL / CREATIVE mode switch. Message thread only.
 */
class PresetBar : public juce::Component {
public:
    explicit PresetBar(SpaceReverbProcessor& p);
    ~PresetBar() override;

    /** Called by the editor timer: preset name / "(modified)", mode buttons, list after external changes. */
    void refresh();

    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    void rebuildList();
    void choose(int itemId);
    void askSave();
    void save(const juce::String& name);
    void askDelete();
    const Preset* selected() const;

    SpaceReverbProcessor& processor;
    juce::Label presetLabel, modeLabel;
    juce::ComboBox box;
    juce::TextButton saveButton, deleteButton, folderButton, physicalButton, creativeButton;
    std::unique_ptr<juce::ParameterAttachment> modeAttachment;
    juce::String shownText;
    int userCount = -1;
};

} // namespace spacereverb::ui
