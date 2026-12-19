#pragma once
#include "../PluginProcessor.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <vector>

namespace spacereverb::ui {

/**
 * Top bar of the editor: product name, preset browser (arrows, list, save, more: delete / folder),
 * A/B comparison, undo / redo, the PHYSICAL / CREATIVE mode switch and the help (?) and settings
 * buttons (handled by the editor). Message thread only.
 */
/** Small square button with a drawn icon (no font glyphs: they are missing in some system fonts). */
class IconButton : public juce::TextButton {
public:
    enum class Icon { Prev, Next, More, Undo, Redo, Settings };
    explicit IconButton(Icon i) : icon(i) {}
    void paintButton(juce::Graphics& g, bool over, bool down) override;
private:
    Icon icon;
};

class PresetBar : public juce::Component {
public:
    explicit PresetBar(SpaceReverbProcessor& p);
    ~PresetBar() override;

    /** Called by the editor timer: preset name / "(modified)", mode buttons, list after external changes. */
    void refresh();

    void resized() override;
    void paint(juce::Graphics& g) override;

    std::function<void()> onHelp, onSettings;
    void setHelpActive(bool on) { helpButton.setToggleState(on, juce::dontSendNotification); }
    juce::Button& getSettingsButton() { return settingsButton; }

private:
    void step(int delta);
    void showMoreMenu();
    void rebuildList();
    void choose(int itemId);
    void askSave();
    void save(const juce::String& name);
    void askDelete();
    const Preset* selected() const;

    SpaceReverbProcessor& processor;
    juce::ComboBox box;
    IconButton prevButton{IconButton::Icon::Prev}, nextButton{IconButton::Icon::Next}, moreButton{IconButton::Icon::More},
        undoButton{IconButton::Icon::Undo}, redoButton{IconButton::Icon::Redo}, settingsButton{IconButton::Icon::Settings};
    juce::TextButton saveButton, aButton, bButton, physicalButton, creativeButton, helpButton;
    std::vector<int> order;   // item ids in menu order, for the arrows
    std::unique_ptr<juce::ParameterAttachment> modeAttachment;
    juce::String shownText;
    int userCount = -1;
};

} // namespace spacereverb::ui
