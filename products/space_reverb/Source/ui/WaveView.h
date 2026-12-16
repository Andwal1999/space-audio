#pragma once
#include "space/modulation/WaveModulator.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <vector>

namespace spacereverb::ui {

/** Colour of wave source 0..3 (also used by the source tabs). */
juce::Colour waveSourceColour(int index);

/**
 * The liquid surface of the wave generator, drawn from a copy of the generator state (the same
 * function the audio thread reads at the probe). Sources and the probe can be dragged with the mouse.
 * Message thread only; the image is computed at a reduced resolution and scaled smoothly.
 */
class WaveView : public juce::Component {
public:
    WaveView();
    void setState(const space::modulation::WaveState& s, bool generatorOn, const std::array<bool, 4>& sourceOn);
    void setSelected(int index) { selected = index; repaint(); }

    /** Drag of a source (0..3) or of the probe (4): position in the basin, -1..1. */
    std::function<void(int which, float x, float y)> onMove;
    std::function<void(int which)> onDragStart, onDragEnd, onSelect;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;

private:
    juce::Rectangle<float> basinArea() const;
    juce::Point<float> toScreen(float x, float y) const;
    juce::Point<float> toBasin(juce::Point<float> p) const;
    int hitTest(juce::Point<float> p) const;
    void renderSurface();

    space::modulation::WaveState state{};
    bool on = false;
    std::array<bool, 4> sourceOn{};
    juce::Image surface;
    std::vector<float> heights;
    int selected = 0, dragging = -1, hover = -1;
};

/**
 * Modulation signal over the last seconds (from the audio thread's history) and the present value
 * of each modulated reverb parameter.
 */
class WaveScope : public juce::Component {
public:
    void push(const std::vector<float>& values, double stepRate);
    void setReadout(const space::modulation::ModulationReadout& r, const space::modulation::ModulationDepths& d, bool on);
    void paint(juce::Graphics& g) override;

private:
    double decimAcc = 0.0;
    float decimMin = 1e9f, decimMax = -1e9f;
    std::vector<std::pair<float, float>> ranges;  // min/max per display column source
    space::modulation::ModulationReadout readout{};
    space::modulation::ModulationDepths depths{};
    bool on = false;
};

} // namespace spacereverb::ui
