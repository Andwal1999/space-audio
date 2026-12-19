#include "WavePage.h"
#include "Strings.h"
#include "Theme.h"
#include <cmath>

namespace spacereverb::ui {

using namespace space::modulation;
using i18n::tr;

namespace {
double parseNumber(const juce::String& text) {
    return text.replaceCharacter(',', '.').retainCharacters("0123456789.-+eE").getDoubleValue();
}

/** Word-wrapped text measured and drawn with the same TextLayout (same look as the side panel). */
class Text : public juce::Component {
public:
    Text(const juce::String& t, juce::Font f, juce::Colour c) : text(t), font(f), colour(c) { setInterceptsMouseClicks(false, false); }
    int heightFor(int width) const { return text.isEmpty() ? 0 : static_cast<int>(std::ceil(layout(width).getHeight())) + 2; }
    void paint(juce::Graphics& g) override { layout(getWidth()).draw(g, getLocalBounds().toFloat()); }

private:
    juce::TextLayout layout(int width) const {
        juce::AttributedString as;
        as.append(text, font, colour);
        as.setWordWrap(juce::AttributedString::byWord);
        juce::TextLayout tl;
        tl.createLayout(as, static_cast<float>(juce::jmax(10, width)));
        return tl;
    }
    juce::String text;
    juce::Font font;
    juce::Colour colour;
};

Text* asText(const std::unique_ptr<juce::Component>& c) { return static_cast<Text*>(c.get()); }

/** Display decimals and unit of a generator parameter. */
void format(const juce::String& id, int& decimals, juce::String& unit) {
    decimals = 1;
    if (id.endsWith("_freq")) { decimals = 2; unit = " Hz"; }
    else if (id.endsWith("_speed")) { decimals = 2; unit = " " + tr("wave.unit.speed"); }
    else if (id.endsWith("_phase")) { decimals = 0; unit = juce::String::fromUTF8("°"); }
    else if (id.endsWith("_amp") || id.endsWith("_damping") || id.endsWith("_turbulence") || id == wpid::modWidth || id == wpid::modPan) { decimals = 0; unit = " %"; }
    else if (id.endsWith("_x") || id.endsWith("_y")) { decimals = 2; unit = ""; }
    else if (id == wpid::modWet || id == wpid::modBrightness) unit = " dB";
    else if (id == wpid::modDelay) unit = " ms";
}
} // namespace

struct WavePage::Row {
    juce::String id;
    int group = -1;          // -1 generator, 0..3 source, 4 modulation, 5 probe
    bool advancedOnly = false;
    juce::Label name;
    std::unique_ptr<Text> help;
    std::unique_ptr<juce::Slider> slider;
    std::unique_ptr<juce::ComboBox> combo;
    std::unique_ptr<juce::ToggleButton> toggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sa;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ca;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> ba;
    juce::Component* control() const {
        return slider ? static_cast<juce::Component*>(slider.get()) : combo ? static_cast<juce::Component*>(combo.get()) : toggle.get();
    }
};

WavePage::WavePage(SpaceReverbProcessor& p) : processor(p), reader(p.state) {
    addAndMakeVisible(view);
    addAndMakeVisible(scope);
    viewport.setViewedComponent(&content, false);
    viewport.setScrollBarsShown(true, false);
    viewport.setScrollBarThickness(8);
    addAndMakeVisible(viewport);

    auto title = [this](const char* key, juce::Colour c) {
        auto t = std::make_unique<Text>(tr(key), juce::Font(juce::FontOptions(12.5f, juce::Font::bold)), c);
        content.addAndMakeVisible(*t);
        return t;
    };
    generatorTitle = title("wave.panel.generator", colours::accent);
    addRow(wpid::enabled, -1, false);
    addRow(wpid::mix, -1, false);

    sourceTitle = title("wave.panel.sources", colours::accent);
    for (int i = 0; i < kMaxWaveSources; ++i) {
        auto b = std::make_unique<juce::TextButton>(i18n::trf("wave.tab", {juce::String(i + 1)}));
        b->setColour(juce::TextButton::textColourOffId, waveSourceColour(i));
        b->setColour(juce::TextButton::textColourOnId, waveSourceColour(i).brighter(0.4f));
        b->setColour(juce::TextButton::buttonOnColourId, waveSourceColour(i).withAlpha(0.25f));
        b->onClick = [this, i] { selectSource(i); };
        content.addAndMakeVisible(*b);
        sourceTabs.push_back(std::move(b));
        for (const char* f : wpid::kSourceFields) {
            const juce::String field = f;
            addRow(wpid::source(i, f), i, field == "x" || field == "y");
        }
    }

    modTitle = title("wave.panel.modulation", colours::creative.brighter(0.2f));
    for (const char* id : {wpid::modWet, wpid::modBrightness, wpid::modWidth, wpid::modPan, wpid::modDelay}) addRow(id, 4, false);
    addRow(wpid::probeX, 5, true);
    addRow(wpid::probeY, 5, true);
    note = std::make_unique<Text>(tr("wave.panel.note"), juce::Font(juce::FontOptions(11.5f, juce::Font::italic)), colours::warning.withAlpha(0.8f));
    content.addAndMakeVisible(*note);

    view.onSelect = [this](int i) { selectSource(i); };
    view.onMove = [this](int which, float x, float y) { moveFromView(which, x, y); };
    view.onDragStart = [this](int which) {
        const auto xId = which == 4 ? juce::String(wpid::probeX) : wpid::source(which, "x");
        const auto yId = which == 4 ? juce::String(wpid::probeY) : wpid::source(which, "y");
        if (auto* px = param(xId)) px->beginChangeGesture();
        if (auto* py = param(yId)) py->beginChangeGesture();
    };
    view.onDragEnd = [this](int which) {
        const auto xId = which == 4 ? juce::String(wpid::probeX) : wpid::source(which, "x");
        const auto yId = which == 4 ? juce::String(wpid::probeY) : wpid::source(which, "y");
        if (auto* px = param(xId)) px->endChangeGesture();
        if (auto* py = param(yId)) py->endChangeGesture();
    };

    WaveSettings s;
    ModulationDepths d;
    reader.read(s, d);
    s.enabled = true;
    localGenerator.reset(s);
    lastState = localGenerator.state();
    selectSource(0);
}

WavePage::~WavePage() = default;

juce::RangedAudioParameter* WavePage::param(const juce::String& id) const { return processor.state.getParameter(id); }

WavePage::Row& WavePage::addRow(const juce::String& id, int group, bool advancedOnly) {
    auto row = std::make_unique<Row>();
    row->id = id;
    row->group = group;
    row->advancedOnly = advancedOnly;
    auto* prm = param(id);
    jassert(prm != nullptr);
    // Source rows are shown under the source tab: the name without "Fala n:".
    juce::String nameKey = id;
    if (group >= 0 && group < kMaxWaveSources) nameKey = "wave.field." + id.fromFirstOccurrenceOf("_", false, false);
    row->name.setText(tr(nameKey.toRawUTF8()), juce::dontSendNotification);
    row->name.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    row->name.setBorderSize({0, 0, 0, 0});
    if (group >= 0 && group < kMaxWaveSources) row->name.setColour(juce::Label::textColourId, waveSourceColour(group).brighter(0.3f));
    const juce::String helpKey = "help." + nameKey;
    row->help = std::make_unique<Text>(tr(helpKey.toRawUTF8()), juce::Font(juce::FontOptions(12.0f)), colours::textDim);

    if (dynamic_cast<juce::AudioParameterBool*>(prm) != nullptr) {
        row->toggle = std::make_unique<juce::ToggleButton>(tr("on"));
        row->ba = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, id, *row->toggle);
    } else if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(prm)) {
        row->combo = std::make_unique<juce::ComboBox>();
        for (int i = 0; i < choice->choices.size(); ++i) row->combo->addItem(choice->choices[i], i + 1);
        row->ca = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.state, id, *row->combo);
    } else {
        auto& s = *(row->slider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight));
        s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 92, 20);
        row->sa = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state, id, s);
        int decimals = 1;
        juce::String unit;
        format(id, decimals, unit);
        s.textFromValueFunction = [decimals, unit](double v) { return i18n::number(v, decimals) + unit; };
        s.valueFromTextFunction = [](const juce::String& t) { return parseNumber(t); };
        s.setDoubleClickReturnValue(true, prm->convertFrom0to1(prm->getDefaultValue()));
        s.updateText();
        if (group >= 0 && group < kMaxWaveSources) s.setColour(juce::Slider::trackColourId, waveSourceColour(group));
        if (group == 4) s.setColour(juce::Slider::trackColourId, colours::creative);
    }
    // The description is the tooltip of the row (help bar); learn mode writes it under the control.
    const auto tip = row->name.getText() + ": " + tr(helpKey.toRawUTF8());
    row->name.setTooltip(tip);
    if (auto* t = dynamic_cast<juce::SettableTooltipClient*>(row->control())) t->setTooltip(tip);
    row->name.setFont(juce::FontOptions(12.5f));
    row->name.setMinimumHorizontalScale(0.8f);
    content.addAndMakeVisible(row->name);
    content.addChildComponent(*row->help);
    content.addAndMakeVisible(*row->control());
    rows.push_back(std::move(row));
    return *rows.back();
}

void WavePage::selectSource(int index) {
    selected = juce::jlimit(0, kMaxWaveSources - 1, index);
    for (int i = 0; i < kMaxWaveSources; ++i) sourceTabs[static_cast<std::size_t>(i)]->setToggleState(i == selected, juce::dontSendNotification);
    view.setSelected(selected);
    layoutPanel();
}

void WavePage::setAdvanced(bool a) {
    advanced = a;
    layoutPanel();
}

void WavePage::setLearnMode(bool on) {
    learn = on;
    layoutPanel();
}

void WavePage::moveFromView(int which, float x, float y) {
    const auto xId = which == 4 ? juce::String(wpid::probeX) : wpid::source(which, "x");
    const auto yId = which == 4 ? juce::String(wpid::probeY) : wpid::source(which, "y");
    if (auto* px = param(xId)) px->setValueNotifyingHost(px->convertTo0to1(x));
    if (auto* py = param(yId)) py->setValueNotifyingHost(py->convertTo0to1(y));
}

void WavePage::paint(juce::Graphics& g) {
    g.fillAll(colours::background);
    g.setColour(colours::panel);
    g.fillRect(viewport.getBounds().expanded(10, 10).withRight(getWidth()));
    g.setColour(colours::outline);
    g.drawVerticalLine(viewport.getX() - 10, 0.0f, static_cast<float>(getHeight()));
}

void WavePage::resized() {
    auto r = getLocalBounds();
    auto panel = r.removeFromRight(juce::jlimit(320, 420, getParentWidth() > 0 ? getParentWidth() / 4 : 360));
    viewport.setBounds(panel.reduced(10, 10));
    scope.setBounds(r.removeFromBottom(150));
    view.setBounds(r);
    layoutPanel();
}

void WavePage::layoutPanel() {
    const int w = juce::jmax(100, viewport.getWidth() - 12);
    int y = 4;
    auto place = [&](juce::Component& c, int h, int gap) { c.setBounds(0, y, w, h); c.setVisible(true); y += h + gap; };
    auto placeRows = [&](int group, bool visible) {
        for (auto& r : rows) {
            if (r->group != group) continue;
            const bool show = visible && (advanced || !r->advancedOnly);
            for (auto* c : {r->control(), static_cast<juce::Component*>(&r->name)}) c->setVisible(show);
            r->help->setVisible(show && learn);
            if (!show) continue;
            // Compact row as in the inspector: name, then the control with its value.
            const int nameW = juce::jlimit(96, 150, w * 38 / 100);
            r->name.setBounds(0, y, nameW - 6, 26);
            r->control()->setBounds(nameW, y + 1, w - nameW, 24);
            y += 28;
            if (learn) {
                const int h = r->help->heightFor(w);
                r->help->setBounds(0, y, w, h);
                y += h + 10;
            }
        }
    };
    place(*generatorTitle, asText(generatorTitle)->heightFor(w), 8);
    placeRows(-1, true);
    place(*sourceTitle, asText(sourceTitle)->heightFor(w), 6);
    {
        const int tw = w / kMaxWaveSources;
        for (int i = 0; i < kMaxWaveSources; ++i) sourceTabs[static_cast<std::size_t>(i)]->setBounds(i * tw, y, tw - 4, 26);
        y += 36;
    }
    for (int i = 0; i < kMaxWaveSources; ++i) placeRows(i, i == selected);
    y += 6;
    place(*modTitle, asText(modTitle)->heightFor(w), 8);
    placeRows(4, true);
    placeRows(5, true);
    place(*note, asText(note)->heightFor(w), 8);
    content.setSize(w, y + 8);
}

void WavePage::refresh() {
    const double now = juce::Time::getMillisecondCounterHiRes();
    WaveSettings settings;
    ModulationDepths depths;
    reader.read(settings, depths);
    std::array<bool, 4> srcOn{};
    for (int i = 0; i < kMaxWaveSources; ++i) srcOn[static_cast<std::size_t>(i)] = settings.sources[static_cast<std::size_t>(i)].enabled;

    WaveState s;
    if (processor.readWaveState(s) && s.steps != lastSteps) {
        lastSteps = s.steps;
        lastState = s;
        lastAudioMs = now;
        localMode = false;
    }
    if (now - lastAudioMs > 150.0) {
        // The audio thread is not moving the waves (generator off or host stopped): animate a local
        // copy from the last state, as if the generator were on, so the surface shows what it will do.
        if (!localMode) {
            localGenerator.setState(lastState);
            localMode = true;
            lastTickMs = now;
        }
        auto vis = settings;
        vis.enabled = true;
        localGenerator.step(vis, static_cast<float>(juce::jlimit(0.0, 0.1, (now - lastTickMs) / 1000.0)));
        lastTickMs = now;
        view.setState(localGenerator.state(), settings.enabled, srcOn);
    } else {
        view.setState(lastState, settings.enabled, srcOn);
    }

    historyTmp.clear();
    historyPos = processor.getWaveHistory().readSince(historyPos, historyTmp);
    if (!historyTmp.empty()) scope.push(historyTmp, processor.getWaveStepRate());
    ModulationReadout ro;
    if (processor.readWaveReadout(ro) || !settings.enabled) scope.setReadout(settings.enabled ? ro : ModulationReadout{}, depths, settings.enabled);

    for (int i = 0; i < kMaxWaveSources; ++i) {
        auto& b = *sourceTabs[static_cast<std::size_t>(i)];
        const auto text = i18n::trf(srcOn[static_cast<std::size_t>(i)] ? "wave.tab.on" : "wave.tab", {juce::String(i + 1)});
        if (b.getButtonText() != text) b.setButtonText(text);
    }
}

} // namespace spacereverb::ui
