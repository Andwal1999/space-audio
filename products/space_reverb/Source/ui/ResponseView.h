#pragma once
#include "../VisualSnapshot.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace spacereverb::ui {

/**
 * Bottom panel: envelope of the simulated impulse response (left microphone) with the broadband
 * Schroeder energy decay curve, and in ADVANCED mode the decay times per octave band and the
 * analytic room modes. Everything comes from the last VisualSnapshot (message thread only).
 */
class ResponseView : public juce::Component {
public:
    void setSnapshot(const VisualSnapshotPtr& s);
    void setAdvanced(bool a) { advanced = a; repaint(); }
    void paint(juce::Graphics& g) override;

private:
    void drawPlot(juce::Graphics& g, juce::Rectangle<int> r) const;
    void drawBands(juce::Graphics& g, juce::Rectangle<int> r) const;
    VisualSnapshotPtr snapshot;
    bool advanced = false;
};

} // namespace spacereverb::ui
