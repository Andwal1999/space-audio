#pragma once
#include "../PluginProcessor.h"
#include "WaveView.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <vector>

namespace spacereverb::ui {

/**
 * FALE page of the editor: the liquid surface (WaveView), the modulation scope and the controls of
 * the LIQUID WAVE GENERATOR (four sources, mixing, modulation depths of the reverb).
 *
 * Threading: message thread only. It reads parameters (atomics) and copies the audio thread
 * publishes (generator state, readout, history); it never waits for the audio thread. When the
 * audio thread is not advancing the waves (generator off, host stopped), the page animates its own
 * copy of the generator from the last state, so the surface keeps moving and shows what the waves
 * will do.
 */
class WavePage : public juce::Component {
public:
    explicit WavePage(SpaceReverbProcessor& p);
    ~WavePage() override;

    /** Editor timer (30 Hz), only while the page is visible. */
    void refresh();
    void setAdvanced(bool a);
    /** Learn mode: descriptions under the controls (otherwise they are tooltips, shown in the help bar). */
    void setLearnMode(bool on);

    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    struct Row;
    Row& addRow(const juce::String& id, int group, bool advancedOnly);
    void selectSource(int index);
    void layoutPanel();
    void moveFromView(int which, float x, float y);
    juce::RangedAudioParameter* param(const juce::String& id) const;

    SpaceReverbProcessor& processor;
    WaveView view;
    WaveScope scope;
    juce::Viewport viewport;
    juce::Component content;
    std::vector<std::unique_ptr<Row>> rows;
    std::vector<std::unique_ptr<juce::TextButton>> sourceTabs;
    std::unique_ptr<juce::Component> generatorTitle, sourceTitle, modTitle, note;
    int selected = 0;
    bool advanced = false;
    bool learn = false;

    WaveParameterReader reader;
    space::modulation::WaveGenerator localGenerator;
    space::modulation::WaveState lastState{};
    std::uint64_t lastSteps = ~std::uint64_t{0};
    double lastAudioMs = 0.0, lastTickMs = 0.0;
    bool localMode = false;
    std::uint64_t historyPos = 0;
    std::vector<float> historyTmp;
};

} // namespace spacereverb::ui
