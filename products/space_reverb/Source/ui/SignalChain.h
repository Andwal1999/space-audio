#pragma once
#include "../PluginProcessor.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>
#include <memory>

namespace spacereverb::ui {

/**
 * Strip under the top bar: the plugin's modules in the order the sound goes through them
 * (INPUT EQ -> SPACE -> WAVES -> REVERB EQ -> MIX). Clicking a block opens it in the main view; the
 * round switch of a block turns the module on or off (its existing on/off parameter). The short
 * engine status sits on the right. Message thread only.
 */
class SignalChain : public juce::Component {
public:
    enum Block { InputEq = 0, Space, Waves, ReverbEq, Mix, kNumBlocks };

    explicit SignalChain(SpaceReverbProcessor& p);
    ~SignalChain() override;

    std::function<void(int)> onSelect;
    void setSelected(int block);
    int getSelected() const { return selected; }
    /** Editor timer: switch states, CREATIVE marker. */
    void refresh();
    juce::Label& statusLabel() { return status; }

    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    class BlockButton;
    SpaceReverbProcessor& processor;
    std::array<std::unique_ptr<BlockButton>, kNumBlocks> blocks;
    juce::Label status;
    int selected = Space;
};

} // namespace spacereverb::ui
