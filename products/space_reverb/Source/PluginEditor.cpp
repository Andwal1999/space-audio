#include "PluginEditor.h"
#include <algorithm>
#include "SceneParameters.h"
#include "ui/Strings.h"

namespace spacereverb {

using i18n::tr;
using i18n::trf;

namespace {
juce::String localNumber(double v, int decimals) { return i18n::number(v, decimals); }
constexpr int kBaseW = 1200, kBaseH = 780;
} // namespace

void AnalysisBar::paint(juce::Graphics& g) {
    g.fillAll(ui::colours::panel.darker(0.25f));
    g.setColour(ui::colours::outline);
    g.drawHorizontalLine(0, 0.0f, static_cast<float>(getWidth()));
    auto r = getLocalBounds().reduced(12, 0);
    juce::Path arrow;
    const float cx = static_cast<float>(r.getX()) + 4.0f, cy = static_cast<float>(getHeight()) * 0.5f;
    if (expanded) arrow.addTriangle(cx - 4.0f, cy - 2.5f, cx + 4.0f, cy - 2.5f, cx, cy + 3.5f);
    else arrow.addTriangle(cx - 2.5f, cy - 4.0f, cx - 2.5f, cy + 4.0f, cx + 3.5f, cy);
    g.setColour(ui::colours::textDim);
    g.fillPath(arrow);
    r.removeFromLeft(14);
    g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    g.drawText(tr("analysis.title"), r.removeFromLeft(70), juce::Justification::centredLeft);
    g.setColour(isMouseOver() ? ui::colours::text : ui::colours::text.darker(0.15f));
    g.setFont(juce::FontOptions(12.0f));
    g.drawFittedText(text, r, juce::Justification::centredLeft, 1, 0.9f);
}

void HelpBar::paint(juce::Graphics& g) {
    g.fillAll(ui::colours::background.darker(0.3f));
    g.setColour(ui::colours::outline);
    g.drawHorizontalLine(0, 0.0f, static_cast<float>(getWidth()));
    auto r = getLocalBounds().reduced(12, 4);
    g.setColour(ui::colours::accent);
    g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    g.drawText("?", r.removeFromLeft(16), juce::Justification::centredLeft);
    g.setColour(ui::colours::text.darker(0.2f));
    g.setFont(juce::FontOptions(12.0f));
    g.drawFittedText(text, r, juce::Justification::centredLeft, 2, 0.9f);
}

SpaceReverbEditor::SpaceReverbEditor(SpaceReverbProcessor& p)
    : AudioProcessorEditor(p), processor(p), presetBar(p), chain(p), roomView(p), controls(p), wavePage(p), eqView(p), macros(p) {
    setLookAndFeel(&lookAndFeel);

    presetBar.onHelp = [this] { setLearnMode(!learn); };
    presetBar.onSettings = [this] { showSettingsMenu(); };
    chain.onSelect = [this](int b) { selectBlock(b); };
    analysis.onClick = [this] { setAnalysisExpanded(!analysis.expanded); };
    analysis.setTooltip(tr("analysis.tip"));
    eqView.setTabsVisible(false);

    addAndMakeVisible(presetBar);
    addAndMakeVisible(chain);
    addAndMakeVisible(roomView);
    addAndMakeVisible(controls);
    addChildComponent(response);
    addAndMakeVisible(analysis);
    addChildComponent(wavePage);
    addChildComponent(eqView);
    addAndMakeVisible(macros);
    addAndMakeVisible(help);
    help.setText(tr("help.idle"));

    // The help bar follows the mouse over every control; a click starts a new undo step.
    addMouseListener(this, true);

    setAdvanced(false);
    selectBlock(ui::SignalChain::Space);
    setResizable(true, true);
    setResizeLimits(980, 640, 2600, 1700);
    setSize(kBaseW, kBaseH);
    timerCallback();
    startTimerHz(30);
}

SpaceReverbEditor::~SpaceReverbEditor() {
    stopTimer();
    removeMouseListener(this);
    setLookAndFeel(nullptr);
}

void SpaceReverbEditor::setAdvanced(bool a) {
    advanced = a;
    roomView.setAdvanced(a);
    controls.setAdvanced(a);
    response.setAdvanced(a);
    wavePage.setAdvanced(a);
    resized();
}

void SpaceReverbEditor::setLearnMode(bool on) {
    learn = on;
    presetBar.setHelpActive(on);
    controls.setLearnMode(on);
    wavePage.setLearnMode(on);
    help.setText(tr(on ? "help.learn" : "help.idle"));
}

void SpaceReverbEditor::setAnalysisExpanded(bool on) {
    analysis.expanded = on;
    if (on) response.setSnapshot(processor.getVisualSnapshot());
    analysis.repaint();
    resized();
}

void SpaceReverbEditor::selectBlock(int b) {
    using SC = ui::SignalChain;
    block = juce::jlimit(0, SC::kNumBlocks - 1, b);
    chain.setSelected(block);
    const bool space = block == SC::Space || block == SC::Mix;
    const bool eqBlock = block == SC::InputEq || block == SC::ReverbEq;
    if (eqBlock) eqView.show(block == SC::InputEq ? 0 : 1);
    eqView.setVisible(eqBlock);
    wavePage.setVisible(block == SC::Waves);
    if (block == SC::Waves) wavePage.refresh();
    roomView.setVisible(space);
    analysis.setVisible(space);
    controls.setVisible(space);
    controls.setPage(block == SC::Mix ? ui::ControlPanel::Page::Mix : ui::ControlPanel::Page::Space);
    resized();
}

void SpaceReverbEditor::showSettingsMenu() {
    juce::PopupMenu m;
    const int quality = juce::roundToInt(processor.state.getRawParameterValue(pid::quality)->load());
    juce::PopupMenu q;
    q.addItem(11, tr("Draft"), true, quality == 0);
    q.addItem(12, tr("Full"), true, quality == 1);
    m.addSubMenu(tr("quality"), q);
    juce::PopupMenu sizes;
    const int percents[] = {85, 100, 125, 150};
    const int nowPercent = juce::roundToInt(100.0 * getWidth() / kBaseW);
    for (int i = 0; i < 4; ++i) sizes.addItem(21 + i, juce::String(percents[i]) + " %", true, std::abs(nowPercent - percents[i]) <= 2);
    m.addSubMenu(tr("settings.size"), sizes);
    m.addSeparator();
    m.addItem(31, tr("settings.allParams"), true, advanced);
    m.addItem(32, tr("settings.learn"), true, learn);
    juce::Component::SafePointer<SpaceReverbEditor> safe(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&presetBar.getSettingsButton()), [safe, percents](int r) {
        if (safe == nullptr || r == 0) return;
        if (r == 11 || r == 12)
            if (auto* prm = safe->processor.state.getParameter(pid::quality)) {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost(prm->convertTo0to1(static_cast<float>(r - 11)));
                prm->endChangeGesture();
            }
        if (r >= 21 && r <= 24) {
            const double f = percents[r - 21] / 100.0;
            safe->setSize(juce::roundToInt(kBaseW * f), juce::roundToInt(kBaseH * f));
        }
        if (r == 31) safe->setAdvanced(!safe->advanced);
        if (r == 32) safe->setLearnMode(!safe->learn);
    });
}

void SpaceReverbEditor::mouseEnter(const juce::MouseEvent& e) {
    // Description of the control under the mouse: its tooltip (or a parent's), the 3D view's hint.
    for (auto* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent()) {
        if (c == &roomView) { help.setText(tr("view.hint")); return; }
        if (auto* t = dynamic_cast<juce::TooltipClient*>(c)) {
            const auto text = t->getTooltip();
            if (text.isNotEmpty()) { help.setText(text); return; }
        }
    }
}

void SpaceReverbEditor::mouseExit(const juce::MouseEvent& e) {
    if (e.eventComponent == this) help.setText(tr(learn ? "help.learn" : "help.idle"));
}

void SpaceReverbEditor::mouseDown(const juce::MouseEvent&) {
    // One undo step per mouse gesture: everything changed until the next click is undone together.
    processor.undoManager.beginNewTransaction();
}

void SpaceReverbEditor::paint(juce::Graphics& g) {
    g.fillAll(ui::colours::background);
}

void SpaceReverbEditor::resized() {
    using SC = ui::SignalChain;
    auto r = getLocalBounds();
    presetBar.setBounds(r.removeFromTop(48));
    chain.setBounds(r.removeFromTop(42));
    help.setBounds(r.removeFromBottom(38));
    macros.setBounds(r.removeFromBottom(104));

    if (block == SC::Waves) { wavePage.setBounds(r); return; }
    if (block == SC::InputEq || block == SC::ReverbEq) { eqView.setBounds(r); return; }
    controls.setBounds(r.removeFromRight(juce::jlimit(330, 420, getWidth() / 4)));
    analysis.setBounds(r.removeFromBottom(28));
    response.setVisible(analysis.expanded);
    if (analysis.expanded) response.setBounds(r.removeFromBottom(advanced ? 240 : 200));
    roomView.setBounds(r);
}

void SpaceReverbEditor::updateStatus(const VisualSnapshotPtr& s) {
    const bool vacuum = !selectedLiquid(processor.state) && juce::roundToInt(processor.state.getRawParameterValue(pid::medium)->load()) == 1;
    const bool busy = processor.isSimulationBusy();
    const auto error = processor.getLastSimulationError();
    juce::String text, tip, summary;
    juce::Colour colour = ui::colours::textDim;
    auto& status = chain.statusLabel();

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
            summary = trf("analysis.summary", {localNumber(s->decay[4].t30S, 2), localNumber(s->decay[4].edtS, 2), localNumber(s->volume, 1),
                                               localNumber(s->medium.speedOfSound.value, 1), juce::String(juce::roundToInt(s->elapsedS * 1000.0))});
        colour = busy ? ui::colours::textDim : ui::colours::text.darker(0.2f);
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
    status.setTooltip(tip.trim().isNotEmpty() ? tip.trim() : tr("status.tip"));
    if (vacuum) summary = tr("status.vacuum");
    if (analysis.text != summary) { analysis.text = summary; analysis.repaint(); }
}

void SpaceReverbEditor::timerCallback() {
    using SC = ui::SignalChain;
    const auto s = processor.getVisualSnapshot();
    presetBar.refresh();
    chain.refresh();
    macros.refresh();
    if (block == SC::Waves) wavePage.refresh();
    else if (block == SC::InputEq || block == SC::ReverbEq) eqView.refresh();
    else {
        roomView.refresh(s);
        if (analysis.expanded) response.setSnapshot(s);
        controls.refresh(s); // cheap: keeps position read-outs in metres current while the room is resized
    }
    lastSnapshot = s;
    updateStatus(s);
}

} // namespace spacereverb
