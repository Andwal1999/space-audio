#include "PluginEditor.h"
#include <algorithm>
#include "SceneParameters.h"
#include "ui/Strings.h"

namespace spacereverb {

using i18n::tr;
using i18n::trf;

namespace {
juce::String localNumber(double v, int decimals) { return i18n::number(v, decimals); }
} // namespace

SpaceReverbEditor::SpaceReverbEditor(SpaceReverbProcessor& p)
    : AudioProcessorEditor(p), processor(p), presetBar(p), roomView(p), controls(p), wavePage(p), eqView(p) {
    setLookAndFeel(&lookAndFeel);

    status.setFont(juce::FontOptions(12.5f));
    status.setMinimumHorizontalScale(1.0f); // wrap to a second line instead of squeezing the text
    status.setJustificationType(juce::Justification::centredLeft);
    status.setColour(juce::Label::textColourId, ui::colours::textDim);
    addAndMakeVisible(status);

    basicButton.setButtonText(tr("basic"));
    advancedButton.setButtonText(tr("advanced"));
    basicButton.setTooltip(tr("basic.tip"));
    advancedButton.setTooltip(tr("advanced.tip"));
    basicButton.onClick = [this] { setAdvanced(false); };
    advancedButton.onClick = [this] { setAdvanced(true); };
    addAndMakeVisible(basicButton);
    addAndMakeVisible(advancedButton);

    addAndMakeVisible(presetBar);
    addAndMakeVisible(roomView);
    addAndMakeVisible(controls);
    addAndMakeVisible(response);
    addChildComponent(eqView);

    spaceTab.setButtonText(tr("view.space"));
    eqTab.setButtonText(tr("view.eq"));
    spaceTab.setTooltip(tr("view.space.tip"));
    eqTab.setTooltip(tr("view.eq.tip"));
    spaceTab.onClick = [this] { showEq(false); };
    eqTab.onClick = [this] { showEq(true); };
    // LIQUID WAVE GENERATOR: third main view (its own control panel; the room keeps working).
    wavesButton.setButtonText(tr("wave.button"));
    wavesButton.setTooltip(tr("wave.button.tip"));
    wavesButton.setClickingTogglesState(false);
    wavesButton.onClick = [this] { showWaves(!wavesShown); };
    addChildComponent(wavePage);
    addAndMakeVisible(spaceTab);
    addAndMakeVisible(eqTab);
    addAndMakeVisible(wavesButton);
    showEq(false);

    setAdvanced(false);
    setResizable(true, true);
    setResizeLimits(980, 640, 2600, 1700);
    setSize(1200, 780);
    timerCallback();
    startTimerHz(30);
}

SpaceReverbEditor::~SpaceReverbEditor() {
    stopTimer();
    setLookAndFeel(nullptr);
}

void SpaceReverbEditor::setAdvanced(bool a) {
    advanced = a;
    basicButton.setToggleState(!a, juce::dontSendNotification);
    advancedButton.setToggleState(a, juce::dontSendNotification);
    roomView.setAdvanced(a);
    controls.setAdvanced(a);
    response.setAdvanced(a);
    wavePage.setAdvanced(a);
    resized();
}

void SpaceReverbEditor::showWaves(bool w) {
    // Clicking FALE again returns to the view shown before (space or equalizers).
    wavesShown = w;
    updateViews();
    if (w) wavePage.refresh();
}

void SpaceReverbEditor::showEq(bool eq) {
    wavesShown = false;
    eqShown = eq;
    updateViews();
}

void SpaceReverbEditor::updateViews() {
    spaceTab.setToggleState(!wavesShown && !eqShown, juce::dontSendNotification);
    eqTab.setToggleState(!wavesShown && eqShown, juce::dontSendNotification);
    wavesButton.setToggleState(wavesShown, juce::dontSendNotification);
    wavePage.setVisible(wavesShown);
    controls.setVisible(!wavesShown);
    roomView.setVisible(!wavesShown && !eqShown);
    response.setVisible(!wavesShown && !eqShown);
    eqView.setVisible(!wavesShown && eqShown);
    resized();
}

void SpaceReverbEditor::paint(juce::Graphics& g) {
    g.fillAll(ui::colours::background);
    auto head = getLocalBounds().removeFromTop(52).reduced(16, 0);
    g.setColour(ui::colours::text);
    g.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    g.drawText(tr("title"), head.removeFromLeft(190), juce::Justification::centredLeft);
    g.setColour(ui::colours::textDim);
    g.setFont(juce::FontOptions(12.0f));
    g.drawText(tr("subtitle"), head.removeFromLeft(200).withTrimmedTop(6), juce::Justification::centredLeft);
    g.setColour(ui::colours::outline);
    g.drawHorizontalLine(52, 0.0f, static_cast<float>(getWidth()));
}

void SpaceReverbEditor::resized() {
    auto r = getLocalBounds();
    auto head = r.removeFromTop(52).reduced(16, 12);
    head.removeFromLeft(400);
    advancedButton.setBounds(head.removeFromRight(130));
    head.removeFromRight(6);
    basicButton.setBounds(head.removeFromRight(120));
    head.removeFromRight(16);
    status.setBounds(head);
    r.removeFromTop(1);
    presetBar.setBounds(r.removeFromTop(40));

    // The wave page brings its own control panel, so it takes the full width under the view tabs.
    if (!wavesShown) controls.setBounds(r.removeFromRight(juce::jlimit(320, 420, getWidth() / 4)));
    auto tabs = r.removeFromTop(34).reduced(12, 4);
    spaceTab.setBounds(tabs.removeFromLeft(190));
    tabs.removeFromLeft(6);
    eqTab.setBounds(tabs.removeFromLeft(190));
    tabs.removeFromLeft(6);
    wavesButton.setBounds(tabs.removeFromLeft(190));
    wavePage.setBounds(r);
    eqView.setBounds(r);
    response.setBounds(r.removeFromBottom(advanced ? 240 : 200));
    roomView.setBounds(r);
}

void SpaceReverbEditor::updateStatus(const VisualSnapshotPtr& s) {
    const bool vacuum = !selectedLiquid(processor.state) && juce::roundToInt(processor.state.getRawParameterValue(pid::medium)->load()) == 1;
    const bool busy = processor.isSimulationBusy();
    const auto error = processor.getLastSimulationError();
    juce::String text, tip;
    juce::Colour colour = ui::colours::textDim;

    if (error.isNotEmpty()) {
        text = trf("status.error", {error});
        colour = juce::Colours::red.withSaturation(0.6f);
    } else if (vacuum) {
        text = tr("status.vacuum");
        colour = ui::colours::warning;
    } else if (s == nullptr) {
        text = busy ? tr("status.computing") : tr("status.starting");
    } else {
        if (busy) text = s->draft ? tr("status.draft") : tr("status.computing");
        else text = s->draft ? tr("status.draftOnly") : tr("status.full");
        if (!s->silent)
            text << "   |   "
                 << trf("status.summary", {localNumber(s->volume, 1), localNumber(s->medium.speedOfSound.value, 1),
                                           localNumber(s->decay[4].t30S, 2), juce::String(juce::roundToInt(s->elapsedS * 1000.0))});
        colour = busy ? ui::colours::textDim : ui::colours::text;
        for (const auto& w : s->warnings) {
            // Medium notes carry stable keys: use the engine's Polish text for them.
            juce::String t;
            const auto& mn = s->medium.notes;
            const auto it = std::find(mn.begin(), mn.end(), w);
            if (i18n::language() == i18n::Language::Polish && it != mn.end())
                t = mediumNotePl(s->medium.noteKeys[static_cast<std::size_t>(it - mn.begin())]);
            if (t.isEmpty()) t = i18n::trName(juce::String::fromUTF8(w.c_str()));
            tip << trf("status.warning", {t}) << "\n";
        }
        // A tail cut by the 15 s limit changes what is heard: say it in the status line itself.
        const bool truncated = std::any_of(s->warnings.begin(), s->warnings.end(),
                                           [](const std::string& w) { return w.find("15 s impulse-response limit") != std::string::npos; });
        if (truncated) {
            text << "   |   " << tr("status.truncated");
            colour = ui::colours::warning;
        }
        if (!s->warnings.empty()) text << "   |   " << trf("status.notes", {juce::String(static_cast<int>(s->warnings.size()))});
        if (s->creativeActive) {
            text = tr("status.creative") + "   |   " + text;
            if (!busy) colour = ui::colours::creative.brighter(0.3f);
        }
    }
    if (status.getText() != text) status.setText(text, juce::dontSendNotification);
    status.setColour(juce::Label::textColourId, colour);
    status.setTooltip(tip.trim());
}

void SpaceReverbEditor::timerCallback() {
    const auto s = processor.getVisualSnapshot();
    presetBar.refresh();
    if (wavesShown) {}
    else if (eqShown) eqView.refresh();
    else {
        roomView.refresh(s);
        response.setSnapshot(s);
    }
    if (s != lastSnapshot) {
        controls.refresh(s);
        lastSnapshot = s;
    } else {
        controls.refresh(s); // cheap: keeps position read-outs in metres current while the room is resized
    }
    updateStatus(s);
    if (wavesShown) wavePage.refresh();
    // The FALE button glows while the generator modulates the reverb (also from the room page).
    const bool wavesOn = processor.state.getRawParameterValue(wpid::enabled)->load() > 0.5f;
    wavesButton.setColour(juce::TextButton::textColourOffId, wavesOn ? ui::colours::accent : ui::colours::textDim);
    wavesButton.setColour(juce::TextButton::textColourOnId, wavesOn ? ui::colours::accent.brighter(0.4f) : ui::colours::text);
}

} // namespace spacereverb
