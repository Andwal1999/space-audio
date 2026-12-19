#pragma once
#include "../PluginProcessor.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <vector>

namespace spacereverb::ui {

/**
 * Inspector on the right of the editor: collapsible sections (shape and dimensions, materials,
 * medium, positions, creative, mix), one compact row per parameter (name, control, value).
 * Secondary parameters sit under each section's "More" link. The description of a control is its
 * tooltip (shown in the editor's help bar); in learn mode ("?") it is also written under the row.
 * Nothing is ever disabled silently: creative controls appear only in CREATIVE mode.
 */
class ControlPanel : public juce::Component {
public:
    /** What the inspector shows: the space (room, materials, medium, positions, creative) or the mix. */
    enum class Page { Space, Mix };

    explicit ControlPanel(SpaceReverbProcessor& p);
    ~ControlPanel() override;

    void setPage(Page p);
    /** Show every secondary parameter in all sections (settings menu: "all parameters"). */
    void setAdvanced(bool a);
    /** Learn mode: descriptions and section notes written under the controls. */
    void setLearnMode(bool on);
    /** Message thread: update computed read-outs (medium properties, positions in metres, summaries). */
    void refresh(const VisualSnapshotPtr& snapshot);

    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    struct Row;
    struct Section;
    class Header;
    void layoutSections();
    bool rowApplies(const Row& r) const;
    juce::String summaryFor(const Section& s) const;

    SpaceReverbProcessor& processor;
    std::vector<std::unique_ptr<Section>> sections;
    juce::Viewport viewport;
    juce::Component content;
    Page page = Page::Space;
    bool advanced = false;
    bool learn = false;
    bool creativeMode = false;
    int lastShape = -1;
    juce::String lastLiquidKey;
    VisualSnapshotPtr snapshot;
};

} // namespace spacereverb::ui
