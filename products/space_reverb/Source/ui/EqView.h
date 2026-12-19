#pragma once
#include "../PluginProcessor.h"
#include "../eq/EqParameters.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>
#include <vector>

namespace spacereverb::ui {

/**
 * Real-time spectrum of two analyser taps (before / after an equalizer). Runs on the message
 * thread: pulls samples from the lock-free taps, FFT 8192 with a Hann window, peak-hold with a
 * slow fall. Never touches the audio thread.
 */
class SpectrumAnalyser {
public:
    static constexpr int kOrder = 13, kSize = 1 << kOrder;
    SpectrumAnalyser();
    /** Pulls new samples; recomputes the spectrum when there were any. */
    void update(eq::SpectrumTap& tap);
    /** Display level in dBFS (sine at full scale = 0 dB) at frequency f, maximum over [f0, f1]. */
    float levelDb(double f0, double f1, double sampleRate) const;
    void clear();

private:
    juce::dsp::FFT fft{kOrder};
    std::vector<float> history, window, work, display, scratch;
    int writePos = 0, fresh = 0;
};

/** Frequency response of one equalizer with draggable band nodes and the analyser behind it. */
class EqCurve : public juce::Component {
public:
    EqCurve(SpaceReverbProcessor& p, eq::Target t);
    void refresh(bool analyse);
    void paint(juce::Graphics& g) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;

    int getSelectedBand() const { return selected; }
    void setSelectedBand(int band) { if (selected != band) { selected = band; repaint(); } }
    std::function<void(int)> onSelect;

    static juce::Colour bandColour(int band);

private:
    juce::Rectangle<float> plotArea() const;
    float freqToX(double f) const;
    double xToFreq(float x) const;
    float dbToY(double db) const;
    double yToDb(float y) const;
    juce::Point<float> nodePosition(int band) const;
    int hitNode(juce::Point<float> p) const;
    void select(int band);
    void setParam(int band, const char* field, float plain);
    void showBandMenu(int band);
    double sampleRate() const;

    SpaceReverbProcessor& processor;
    eq::Target target;
    eq::EqRefs refs;
    SpectrumAnalyser before, after;
    bool analyserOn = false;
    int selected = -1, hovered = -1, dragging = -1;
};

/** One band's controls: on, shape, frequency, gain, Q, slope (all attached to parameters). */
class EqBandStrip : public juce::Component {
public:
    EqBandStrip(SpaceReverbProcessor& p, eq::Target t, int band);
    void refresh(bool selected);
    void resized() override;
    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent&) override { if (onSelect) onSelect(band); }
    std::function<void(int)> onSelect;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    SpaceReverbProcessor& processor;
    eq::Target target;
    int band;
    bool isSelected = false;
    juce::ToggleButton on;
    juce::ComboBox type, slope;
    juce::Slider freq, gain, q;
    juce::Label freqLabel, gainLabel, qLabel, slopeLabel;
    std::unique_ptr<ButtonAttachment> onA;
    std::unique_ptr<ComboAttachment> typeA, slopeA;
    std::unique_ptr<SliderAttachment> freqA, gainA, qA;
};

/** One equalizer: on/off, output gain, the curve and the band strips. */
class EqPage : public juce::Component {
public:
    EqPage(SpaceReverbProcessor& p, eq::Target t);
    void refresh(bool analyse);
    void resized() override;

private:
    eq::Target target;
    juce::ToggleButton on;
    juce::Slider output;
    juce::Label outputLabel, help;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onA;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outputA;
    EqCurve curve;
    std::vector<std::unique_ptr<EqBandStrip>> strips;
    int selectedBand = -1;
};

/** The KOREKCJA (EQ) view: choice of the INPUT or REVERB equalizer, analyser switch, the page. */
class EqView : public juce::Component {
public:
    explicit EqView(SpaceReverbProcessor& p);
    ~EqView() override;
    /** Message thread, from the editor timer. */
    void refresh();
    void resized() override;
    void paint(juce::Graphics& g) override;
    void visibilityChanged() override;
    /** 0 = INPUT, 1 = REVERB equalizer. The editor's signal chain picks the page, so the view's own tabs are hidden. */
    void show(int page);
    void setTabsVisible(bool v) { inputTab.setVisible(v); reverbTab.setVisible(v); }

private:
    SpaceReverbProcessor& processor;
    juce::TextButton inputTab, reverbTab;
    juce::ToggleButton analyser;
    EqPage inputPage, reverbPage;
    int current = 0;
};

} // namespace spacereverb::ui
