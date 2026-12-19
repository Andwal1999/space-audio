#include "ControlPanel.h"
#include "../SceneParameters.h"
#include "Strings.h"
#include "Theme.h"
#include <cmath>

namespace spacereverb::ui {

using i18n::tr;

namespace {
juce::String localNumber(double v, int decimals) { return i18n::number(v, decimals); }

double parseNumber(const juce::String& text) {
    return text.replaceCharacter(',', '.').retainCharacters("0123456789.-+eE").getDoubleValue();
}

const juce::Font helpFont() { return juce::Font(juce::FontOptions(12.0f)); }

/** Word-wrapped text measured and drawn with the same TextLayout, so its height is always right. */
class WrappedText : public juce::Component {
public:
    void setText(const juce::String& t) { text = t; repaint(); }
    const juce::String& getText() const { return text; }
    void setFont(const juce::Font& f) { font = f; }
    void setColour(juce::Colour c) { colour = c; }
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
    juce::Font font = helpFont();
    juce::Colour colour = colours::textDim;
};

/** Coloured bar left of a row: PHYSICAL or CREATIVE parameter (dashed look for secondary ones). */
class KindMarker : public juce::Component {
public:
    void setColour(juce::Colour c) { colour = c; repaint(); }
    void setDashed(bool d) { dashed = d; repaint(); }
    void paint(juce::Graphics& g) override {
        if (colour.isTransparent()) return;
        g.setColour(colour);
        if (!dashed) { g.fillRoundedRectangle(getLocalBounds().toFloat(), 1.0f); return; }
        for (int y = 0; y < getHeight(); y += 6) g.fillRect(0, y, getWidth(), juce::jmin(3, getHeight() - y));
    }
private:
    juce::Colour colour = juce::Colours::transparentBlack;
    bool dashed = false;
};

/** "More (n)" / "Less" link under a section. */
class LinkButton : public juce::Button {
public:
    LinkButton() : juce::Button({}) {}
    void paintButton(juce::Graphics& g, bool over, bool) override {
        g.setColour(over ? colours::accent.brighter(0.3f) : colours::accent);
        g.setFont(juce::FontOptions(12.0f));
        g.drawText(getButtonText(), getLocalBounds(), juce::Justification::centredLeft);
    }
};
} // namespace

/** Section title: arrow, title, summary of the values while the section is closed. Click toggles. */
class ControlPanel::Header : public juce::Component, public juce::SettableTooltipClient {
public:
    std::function<void()> onClick;
    juce::String title, summary;
    juce::Colour colour = colours::text;
    bool open = true;
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds();
        if (isMouseOver()) { g.setColour(colours::panelRaised); g.fillRoundedRectangle(r.toFloat(), 4.0f); }
        r.removeFromLeft(4);
        juce::Path arrow;
        const float cx = static_cast<float>(r.getX()) + 5.0f, cy = static_cast<float>(r.getCentreY());
        if (open) arrow.addTriangle(cx - 4.0f, cy - 2.5f, cx + 4.0f, cy - 2.5f, cx, cy + 3.5f);
        else arrow.addTriangle(cx - 2.5f, cy - 4.0f, cx - 2.5f, cy + 4.0f, cx + 3.5f, cy);
        g.setColour(colours::textDim);
        g.fillPath(arrow);
        r.removeFromLeft(16);
        g.setColour(colour);
        const juce::Font f(juce::FontOptions(12.5f, juce::Font::bold));
        g.setFont(f);
        const int tw = juce::jmin(r.getWidth(), juce::roundToInt(juce::GlyphArrangement::getStringWidth(f, title)) + 4);
        g.drawText(title, r.removeFromLeft(tw), juce::Justification::centredLeft);
        if (!open && summary.isNotEmpty()) {
            g.setColour(colours::textDim);
            g.setFont(juce::FontOptions(12.0f));
            g.drawFittedText(summary, r.withTrimmedLeft(10).withTrimmedRight(4), juce::Justification::centredRight, 1, 0.85f);
        }
    }
    void mouseUp(const juce::MouseEvent& e) override { if (e.mouseWasClicked() && onClick) onClick(); }
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
};

struct ControlPanel::Row {
    juce::String id;
    bool advancedOnly = false;
    bool creative = false;
    KindMarker marker;
    juce::Label name;
    WrappedText help;
    juce::Component* control = nullptr;
    std::unique_ptr<juce::Slider> slider;
    std::unique_ptr<juce::ComboBox> combo;
    std::unique_ptr<juce::ToggleButton> toggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachment;
};

struct ControlPanel::Section {
    juce::String titleKey;
    enum class Kind { Physical, Creative, Other } kind = Kind::Physical;
    Page page = Page::Space;
    bool open = true;
    bool showMore = false;
    Header header;
    WrappedText legend;     // learn mode: PHYSICAL / CREATIVE meaning
    std::vector<std::unique_ptr<Row>> rows;
    LinkButton more;
    WrappedText note;       // learn mode: fixed remark under the section (may be empty)
    WrappedText computed;   // read-outs computed by the engine (may be empty)
};

ControlPanel::ControlPanel(SpaceReverbProcessor& p) : processor(p) {
    struct Def { const char* id; bool adv; };
    struct SectionDef { const char* title; std::vector<Def> rows; const char* note; bool open; };
    const SectionDef defs[] = {
        {"sec.shape", {{pid::shape, false}, {pid::length, false}, {pid::width, false}, {pid::height, false},
                       {pid::cornerRadius, false}, {pid::splay, false}, {pid::tilt, false}, {pid::vault, false}, {pid::curvature, false}},
         "help.shape.note", true},
        {"sec.materials", {{pid::walls, false}, {pid::floorMat, false}, {pid::ceiling, false}, {pid::wallFront, true}, {pid::wallBack, true},
                           {pid::wallLeft, true}, {pid::wallRight, true}, {pid::customThickness, true}, {pid::customFlow, true},
                           {pid::customGap, true}}, "help.materials.note", true},
        {"sec.medium", {{pid::medium, false}, {pid::temperature, false}, {pid::liquid, false}, {pid::liquidDepth, false},
                        {pid::liquidTemperature, false}, {pid::salinity, false}, {pid::freeSurface, false}, {pid::admixture, true},
                        {pid::admixtureFraction, true}, {pid::humidity, true}, {pid::pressure, true}}, "help.medium.note", true},
        {"sec.positions", {{pid::srcX, false}, {pid::srcY, false}, {pid::lisX, false}, {pid::lisY, false},
                           {pid::srcZ, true}, {pid::lisZ, true}, {pid::spacing, true}}, nullptr, false},
        {"sec.creative", {{pid::crRoomScale, false}, {pid::crDecay, false}, {pid::crDensity, false}, {pid::crStretch, false},
                          {pid::crFreeze, false}, {pid::crFreezeTime, false}, {pid::crAbsorption, true}, {pid::crTilt, true},
                          {pid::crSpeed, true}, {pid::crMediumAbs, true}}, "creative.note", true},
        {"sec.mix", {{pid::dry, false}, {pid::wet, false}, {pid::quality, false}}, nullptr, true},
    };

    for (const auto& d : defs) {
        auto sec = std::make_unique<Section>();
        sec->titleKey = d.title;
        sec->open = d.open;
        const juce::String title = d.title;
        sec->kind = title == "sec.creative" ? Section::Kind::Creative : title == "sec.mix" ? Section::Kind::Other : Section::Kind::Physical;
        sec->page = title == "sec.mix" ? Page::Mix : Page::Space;
        auto* secPtr = sec.get();
        sec->header.title = tr(d.title);
        sec->header.colour = sec->kind == Section::Kind::Creative ? colours::creative.brighter(0.3f) : colours::text;
        sec->header.setTooltip(tr((title + ".tip").toRawUTF8()));
        sec->header.onClick = [this, secPtr] { secPtr->open = !secPtr->open; layoutSections(); };
        content.addAndMakeVisible(sec->header);
        if (sec->kind != Section::Kind::Other) {
            const bool cr = sec->kind == Section::Kind::Creative;
            sec->legend.setText(tr(cr ? "legend.creative" : "legend.physical"));
            sec->legend.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
            sec->legend.setColour(cr ? colours::creative : colours::physical);
            content.addChildComponent(sec->legend);
        }
        for (const auto& rd : d.rows) {
            auto* param = p.state.getParameter(rd.id);
            if (param == nullptr) continue; // a parameter removed by another module: skip, never fake it
            auto row = std::make_unique<Row>();
            row->id = rd.id;
            row->advancedOnly = rd.adv;
            row->creative = sec->kind == Section::Kind::Creative;
            row->marker.setColour(sec->kind == Section::Kind::Creative ? colours::creative
                                  : sec->kind == Section::Kind::Physical ? colours::physical.withAlpha(0.7f)
                                                                         : juce::Colours::transparentBlack);
            row->marker.setDashed(rd.adv);
            if (row->creative) row->name.setColour(juce::Label::textColourId, colours::creative.brighter(0.35f));
            content.addAndMakeVisible(row->marker);
            // Name from the translation table (short inspector name first), otherwise the parameter's own name.
            const auto shortKey = "short." + juce::String(rd.id);
            const auto shortName = tr(shortKey.toRawUTF8());
            const auto translated = tr(rd.id);
            const auto fullName = translated != juce::String(rd.id) ? translated : param->getName(80);
            row->name.setText(shortName != shortKey ? shortName : fullName, juce::dontSendNotification);
            row->name.setFont(juce::FontOptions(12.5f));
            row->name.setMinimumHorizontalScale(0.8f);
            row->name.setColour(juce::Label::textColourId, row->creative ? colours::creative.brighter(0.35f) : colours::text.darker(0.1f));
            row->name.setBorderSize({0, 0, 0, 0});
            const auto helpText = tr(("help." + juce::String(rd.id)).toRawUTF8());
            row->help.setText(helpText);
            // The help bar shows this text when the mouse is over the row.
            const auto tip = fullName + ": " + helpText;
            row->name.setTooltip(tip);
            juce::Component* control = nullptr;

            if (dynamic_cast<juce::AudioParameterBool*>(param) != nullptr) {
                row->toggle = std::make_unique<juce::ToggleButton>(tr("on"));
                row->buttonAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state, rd.id, *row->toggle);
                row->toggle->setTooltip(tip);
                content.addAndMakeVisible(*row->toggle);
                control = row->toggle.get();
            } else if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(param)) {
                row->combo = std::make_unique<juce::ComboBox>();
                for (int i = 0; i < choice->choices.size(); ++i) row->combo->addItem(i18n::trName(choice->choices[i]), i + 1);
                row->comboAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state, rd.id, *row->combo);
                // The shape decides which shape controls are shown, the liquid which MEDIUM controls apply: relayout right away.
                if (juce::String(rd.id) == pid::shape || juce::String(rd.id) == pid::liquid || juce::String(rd.id) == pid::medium)
                    row->combo->onChange = [this] { layoutSections(); };
                row->combo->setTooltip(tip);
                content.addAndMakeVisible(*row->combo);
                control = row->combo.get();
            } else {
                auto& s = *(row->slider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight));
                s.setTextBoxStyle(juce::Slider::TextBoxRight, false, juce::String(rd.id) == pid::liquidTemperature ? 124 : 86, 20);
                row->sliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state, rd.id, s);
                const juce::String id = rd.id;
                const bool isPosition = id.startsWith("source_") || id.startsWith("listener_");
                if (id == pid::liquidTemperature) {
                    // Share of the liquid's range and the resulting temperature of the selected liquid.
                    s.textFromValueFunction = [this](double v) {
                        juce::String t = localNumber(v, 1) + " %";
                        if (const auto lq = selectedLiquid(processor.state))
                            t << juce::String::fromUTF8("  ·  ") << localNumber(liquidTemperatureC(*lq, v), 1) << juce::String::fromUTF8(" °C");
                        return t;
                    };
                    s.valueFromTextFunction = [](const juce::String& t) { return parseNumber(t.upToFirstOccurrenceOf("%", false, false)); };
                } else if (isPosition) {
                    // Show the share of the room dimension and the resulting distance in metres.
                    const char* dim = id.endsWith("_x") ? pid::length : id.endsWith("_y") ? pid::width : pid::height;
                    // Compact row: the distance in metres (typing metres works too; "%" types a share).
                    s.textFromValueFunction = [this, dim](double v) {
                        return localNumber(v * processor.state.getRawParameterValue(dim)->load(), 2) + " m";
                    };
                    s.valueFromTextFunction = [this, dim](const juce::String& t) {
                        if (t.containsChar('%')) return parseNumber(t) / 100.0;
                        const double size = juce::jmax(0.01, static_cast<double>(processor.state.getRawParameterValue(dim)->load()));
                        return juce::jlimit(0.0, 1.0, parseNumber(t) / size);
                    };
                } else {
                    int decimals = 1;
                    juce::String unit;
                    if (id == pid::length || id == pid::width || id == pid::height || id == pid::spacing || id == pid::cornerRadius) { decimals = 2; unit = " m"; }
                    else if (id == pid::splay || id == pid::tilt) unit = juce::String::fromUTF8("°");
                    else if (id == pid::vault || id == pid::curvature) { decimals = 0; unit = " %"; }
                    else if (id == pid::liquidDepth) { decimals = 0; unit = " %"; }
                    else if (id == pid::customThickness || id == pid::customGap) { decimals = 0; unit = " mm"; }
                    else if (id == pid::customFlow) unit = juce::String::fromUTF8(" kPa·s/m²");
                    else if (id == pid::temperature) unit = juce::String::fromUTF8(" °C");
                    else if (id == pid::humidity) { decimals = 0; unit = " %"; }
                    else if (id == pid::admixtureFraction) unit = " %";
                    else if (id == pid::pressure) unit = " kPa";
                    else if (id == pid::salinity) unit = " PSU";
                    else if (id == pid::dry || id == pid::wet) unit = " dB";
                    else if (id == pid::crFreezeTime) { decimals = 0; unit = " ms"; }
                    else if (id == pid::crTilt) decimals = 2;
                    else if (id.startsWith("creative_")) { decimals = 2; unit = juce::String::fromUTF8(" ×"); }
                    s.textFromValueFunction = [decimals, unit](double v) { return localNumber(v, decimals) + unit; };
                    s.valueFromTextFunction = [](const juce::String& t) { return parseNumber(t); };
                }
                s.setDoubleClickReturnValue(true, param->convertFrom0to1(param->getDefaultValue()));
                s.updateText();
                content.addAndMakeVisible(s);
                control = &s;
            }
            row->control = control;
            if (row->slider) row->slider->setTooltip(tip);
            content.addAndMakeVisible(row->name);
            content.addChildComponent(row->help);
            sec->rows.push_back(std::move(row));
        }
        sec->more.onClick = [this, secPtr] { secPtr->showMore = !secPtr->showMore; layoutSections(); };
        content.addChildComponent(sec->more);
        if (d.note) {
            sec->note.setText(tr(d.note));
            sec->note.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::italic)));
            sec->note.setColour(colours::warning.withAlpha(0.8f));
            content.addChildComponent(sec->note);
        }
        sec->computed.setColour(colours::accent);
        content.addChildComponent(sec->computed);
        sections.push_back(std::move(sec));
    }

    viewport.setViewedComponent(&content, false);
    viewport.setScrollBarsShown(true, false);
    viewport.setScrollBarThickness(8);
    addAndMakeVisible(viewport);
    creativeMode = isCreativeMode(processor.state);
}

ControlPanel::~ControlPanel() = default;

void ControlPanel::setPage(Page p) {
    if (page == p) return;
    page = p;
    layoutSections();
    viewport.setViewPosition(0, 0);
}

void ControlPanel::setAdvanced(bool a) {
    advanced = a;
    layoutSections();
}

void ControlPanel::setLearnMode(bool on) {
    learn = on;
    layoutSections();
}

bool ControlPanel::rowApplies(const Row& r) const {
    return shapeUsesParameter(buildShape(processor.state).kind, r.id) && mediumUsesParameter(processor.state, r.id);
}

juce::String ControlPanel::summaryFor(const Section& s) const {
    auto value = [this](const char* id) { return processor.state.getRawParameterValue(id)->load(); };
    auto choiceText = [this](const char* id) {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*>(processor.state.getParameter(id))) return i18n::trName(c->getCurrentChoiceName());
        return juce::String();
    };
    const juce::String dot = juce::String::fromUTF8("  ·  ");
    if (s.titleKey == "sec.shape")
        return choiceText(pid::shape) + dot + localNumber(value(pid::length), 1) + juce::String::fromUTF8(" × ") + localNumber(value(pid::width), 1)
               + juce::String::fromUTF8(" × ") + localNumber(value(pid::height), 1) + " m";
    if (s.titleKey == "sec.materials") return choiceText(pid::walls);
    if (s.titleKey == "sec.medium") {
        if (selectedLiquid(processor.state)) return choiceText(pid::liquid);
        return choiceText(pid::medium) + dot + localNumber(value(pid::temperature), 1) + juce::String::fromUTF8(" °C");
    }
    if (s.titleKey == "sec.positions") {
        const double L = value(pid::length), W = value(pid::width), H = value(pid::height);
        const double dx = (value(pid::lisX) - value(pid::srcX)) * L, dy = (value(pid::lisY) - value(pid::srcY)) * W,
                     dz = (value(pid::lisZ) - value(pid::srcZ)) * H;
        return i18n::trf("sec.positions.summary", {localNumber(std::sqrt(dx * dx + dy * dy + dz * dz), 1)});
    }
    if (s.titleKey == "sec.creative") return tr("sec.creative.summary");
    if (s.titleKey == "sec.mix") return "Wet " + localNumber(value(pid::wet), 1) + " dB";
    return {};
}

void ControlPanel::refresh(const VisualSnapshotPtr& s) {
    snapshot = s;
    bool relayout = false;
    const bool creativeNow = isCreativeMode(processor.state);
    if (creativeNow != creativeMode) {
        creativeMode = creativeNow;
        relayout = true;
    }
    // Positions are shown in metres, which depends on the room size: keep the text current.
    for (auto& sec : sections) {
        for (auto& r : sec->rows)
            if (r->slider && (r->id.startsWith("source_") || r->id.startsWith("listener_") || r->id == pid::liquidTemperature))
                r->slider->updateText();
        if (!sec->open) {
            const auto sum = summaryFor(*sec);
            if (sec->header.summary != sum) { sec->header.summary = sum; sec->header.repaint(); }
        }
    }

    // Room: volume and surface area of the simulated shape (computed from its mesh).
    {
        auto& room = *sections[0];
        juce::String t;
        if (s && s->volume > 0) {
            t << i18n::trf("room.computed", {localNumber(s->volume, 1), localNumber(s->surfaceArea, 1)});
            if (s->modesApproximate) t << "\n" << tr("room.modesApprox");
        }
        const int shapeNow = static_cast<int>(buildShape(processor.state).kind);
        if (room.computed.getText() != t || shapeNow != lastShape) {
            room.computed.setText(t);
            lastShape = shapeNow;
            relayout = true;
        }
    }

    // Medium: properties the engine computed for the simulated state (one compact line; the heading in learn mode).
    auto& medium = *sections[2];
    juce::String txt;
    const juce::String dot = juce::String::fromUTF8("  ·  ");
    if (s) {
        const auto& m = s->medium;
        if (!m.propagates) {
            txt = tr("status.vacuum");
        } else if (m.liquid) {
            if (learn) txt << tr("medium.liquidComputed") << "\n";
            txt << "c = " << localNumber(m.speedOfSound.value, 1) << " m/s" << dot
                << juce::String::fromUTF8("ρ = ") << localNumber(m.density.value, 1) << juce::String::fromUTF8(" kg/m³") << dot
                << "Z = " << localNumber(m.characteristicImpedance.value / 1.0e6, 3) << juce::String::fromUTF8(" MPa·s/m") << dot
                << "T = " << localNumber(m.temperatureC, 1) << juce::String::fromUTF8(" °C") << dot
                << "p = " << localNumber(m.pressurePa / 1000.0, 1) << " kPa";
            if (advanced || sections[2]->showMore)
                txt << "\n" << tr("medium.liquidAttenuation") << " " << localNumber(m.attenuationDbPerM[4], 6) << " / "
                    << localNumber(m.attenuationDbPerM[6], 6) << " / " << localNumber(m.attenuationDbPerM[8], 5) << " dB/m";
            for (std::size_t k = 0; k < m.noteKeys.size(); ++k)
                if (m.noteKeys[k] == "liquid.pressure_raised" || m.noteKeys[k] == "liquid.temperature_clamped" ||
                    m.noteKeys[k] == "liquid.fixed_data" || m.noteKeys[k] == "liquid.helium")
                    txt << "\n" << mediumNotePl(m.noteKeys[k]);
        } else {
            if (learn) txt << tr("medium.computed") << "\n";
            txt << "c = " << localNumber(m.speedOfSound.value, 1) << " m/s" << dot
                << juce::String::fromUTF8("ρ = ") << localNumber(m.density.value, 3) << juce::String::fromUTF8(" kg/m³") << dot
                << "Z = " << localNumber(m.characteristicImpedance.value, 0) << juce::String::fromUTF8(" Pa·s/m") << dot
                << juce::String::fromUTF8("γ = ") << localNumber(m.heatCapacityRatio.value, 3);
            if (advanced || sections[2]->showMore)
                txt << "\n" << tr("medium.attenuation") << " "
                    << localNumber(m.attenuationDbPerM[4], 4) << " / " << localNumber(m.attenuationDbPerM[6], 4) << " / "
                    << localNumber(m.attenuationDbPerM[8], 3) << " dB/m";
        }
    }
    const auto noteText = tr(selectedLiquid(processor.state) ? "medium.liquidNote" : "help.medium.note");
    if (medium.computed.getText() != txt || medium.note.getText() != noteText) {
        medium.computed.setText(txt);
        medium.note.setText(noteText);
        relayout = true;
    }
    // The liquid changes which MEDIUM rows apply (also when changed by a preset or automation).
    const auto liquidKey = juce::String(processor.state.getRawParameterValue(pid::liquid)->load()) + "/"
                         + juce::String(processor.state.getRawParameterValue(pid::medium)->load());
    if (liquidKey != lastLiquidKey) { lastLiquidKey = liquidKey; relayout = true; }
    if (relayout) layoutSections();
}

void ControlPanel::paint(juce::Graphics& g) {
    g.fillAll(colours::panel);
    g.setColour(colours::outline);
    g.drawVerticalLine(0, 0.0f, static_cast<float>(getHeight()));
}

void ControlPanel::resized() {
    viewport.setBounds(getLocalBounds().reduced(8, 6).withTrimmedLeft(2));
    layoutSections();
}

void ControlPanel::layoutSections() {
    const int w = juce::jmax(100, viewport.getWidth() - 10);
    const int indent = 8, rowH = 26;
    const int nameW = juce::jlimit(96, 150, (w - indent) * 38 / 100);
    int y = 2;
    for (auto& secPtr : sections) {
        auto& sec = *secPtr;
        const bool visibleSection = sec.page == page && (sec.kind != Section::Kind::Creative || creativeMode);
        const bool open = visibleSection && sec.open;
        sec.header.setVisible(visibleSection);
        auto hideAll = [&] {
            sec.legend.setVisible(false);
            sec.more.setVisible(false);
            sec.note.setVisible(false);
            sec.computed.setVisible(false);
            for (auto& r : sec.rows)
                for (auto* c : {r->control, static_cast<juce::Component*>(&r->name), static_cast<juce::Component*>(&r->help),
                                static_cast<juce::Component*>(&r->marker)}) c->setVisible(false);
        };
        if (!visibleSection) { hideAll(); continue; }
        sec.header.open = open;
        if (!open) sec.header.summary = summaryFor(sec);
        sec.header.setBounds(0, y, w, 30);
        sec.header.repaint();
        y += 32;
        if (!open) { hideAll(); y += 2; continue; }

        const bool showLegend = learn && sec.legend.getText().isNotEmpty();
        sec.legend.setVisible(showLegend);
        if (showLegend) {
            const int h = sec.legend.heightFor(w - indent);
            sec.legend.setBounds(indent, y, w - indent, h);
            y += h + 6;
        }
        int hiddenAdvanced = 0;
        const bool expand = advanced || sec.showMore;
        for (auto& r : sec.rows) {
            const bool applies = rowApplies(*r);
            if (applies && r->advancedOnly && !expand) ++hiddenAdvanced;
            const bool show = applies && (expand || !r->advancedOnly);
            for (auto* c : {r->control, static_cast<juce::Component*>(&r->name), static_cast<juce::Component*>(&r->marker)}) c->setVisible(show);
            r->help.setVisible(show && learn);
            if (!show) continue;
            const int top = y;
            r->name.setBounds(indent, y, nameW - 6, rowH);
            r->control->setBounds(indent + nameW, y + 1, w - indent - nameW, rowH - 2);
            y += rowH + 2;
            if (learn) {
                const int h = r->help.heightFor(w - indent);
                r->help.setBounds(indent, y, w - indent, h);
                y += h + 8;
            }
            r->marker.setBounds(0, top + 3, 2, y - top - 5);
        }
        int advancedCount = 0;
        for (auto& r : sec.rows) if (r->advancedOnly && rowApplies(*r)) ++advancedCount;
        const bool showMoreLink = advancedCount > 0 && !advanced;
        sec.more.setVisible(showMoreLink);
        if (showMoreLink) {
            sec.more.setButtonText(sec.showMore ? tr("sec.less") : i18n::trf("sec.more", {juce::String(hiddenAdvanced)}));
            sec.more.setBounds(indent, y, w - indent, 20);
            y += 22;
        }
        for (auto* l : {&sec.computed, &sec.note}) {
            const bool show = l->getText().isNotEmpty() && (l == &sec.computed || learn);
            l->setVisible(show);
            if (!show) continue;
            const int h = l->heightFor(w - indent);
            l->setBounds(indent, y, w - indent, h);
            y += h + 6;
        }
        y += 8;
    }
    content.setSize(w, y + 8);
}

} // namespace spacereverb::ui
