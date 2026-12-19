#pragma once
#include "../PluginProcessor.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <vector>

namespace spacereverb::ui {

/**
 * Row of big knobs under the main view: SIZE, DISTANCE, STEREO, DRY, WET (+ DECAY STRETCH and
 * DENSITY in CREATIVE mode). Every knob only moves existing plugin parameters (no extra effect):
 * SIZE scales length, width and height together, DISTANCE moves the listener along the line from the
 * source, the others are attached to one parameter each. Message thread only.
 */
class MacroBar : public juce::Component {
public:
    explicit MacroBar(SpaceReverbProcessor& p);
    ~MacroBar() override;

    /** Editor timer: follow parameter changes made elsewhere (3D view, inspector, presets, automation). */
    void refresh();

    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    struct Knob;
    Knob& add(const juce::String& titleKey, const juce::String& helpKey, bool creative);
    void applySize(double cubeRootVolume);
    void applyDistance(double share);
    double currentSize() const;
    double distanceRange(double& now) const;

    SpaceReverbProcessor& processor;
    std::vector<std::unique_ptr<Knob>> knobs;
    Knob* size = nullptr;
    Knob* distance = nullptr;
    bool creativeMode = false;
};

/** Knob drawing used by the macro bar. */
class MacroLookAndFeel : public juce::LookAndFeel_V4 {
public:
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
};

} // namespace spacereverb::ui
