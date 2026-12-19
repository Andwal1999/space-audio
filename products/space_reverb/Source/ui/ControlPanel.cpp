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
    const juce::Font& getFont() const { return font; }
    void setColour(juce::Colour c) { colour = c; }
    int heightFor(int width) const { return text.isEmpty() ? 0 : layout(width).getHeight() > 0 ? static_cast<int>(std::ceil(layout(width).getHeight())) + 2 : 0; }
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
} // namespace

/** Coloured bar left of a control: PHYSICAL or CREATIVE parameter. */
class KindMarker : public juce::Component {
public:
    void setColour(juce::Colour c) { colour = c; repaint(); }
    void paint(juce::Graphics& g) override {
        if (colour.isTransparent()) return;
        g.setColour(colour);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 1.5f);
    }
private:
    juce::Colour colour = juce::Colours::transparentBlack;
};

struct ControlPanel::Row {
    juce::String id;
    bool advancedOnly = false;
    bool creative = false;
    KindMarker marker;
    juce::Label name;
    WrappedText help;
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
    WrappedText legend;     // PHYSICAL / CREATIVE label at the top
    WrappedText inactive;   // creative section in PHYSICAL mode: "these controls do nothing now"
    std::vector<std::unique_ptr<Row>> rows;
    WrappedText note;       // fixed remark under the section (may be empty)
    WrappedText computed;   // read-outs computed by the engine (may be empty)
};

ControlPanel::ControlPanel(SpaceReverbProcessor& p) : processor(p) {
    struct Def { const char* id; bool adv; };
    struct SectionDef { const char* title; std::vector<Def> rows; const char* note; };
    const SectionDef defs[] = {
        {"tab.room", {{pid::shape, false}, {pid::length, false}, {pid::width, false}, {pid::height, false},
                      {pid::cornerRadius, false}, {pid::splay, false}, {pid::tilt, false}, {pid::vault, false}, {pid::curvature, false}},
         "help.shape.note"},
        {"tab.materials", {{pid::walls, false}, {pid::wallFront, true}, {pid::wallBack, true}, {pid::wallLeft, true},
                           {pid::wallRight, true}, {pid::floorMat, false}, {pid::ceiling, false},
                           {pid::customThickness, true}, {pid::customFlow, true}, {pid::customGap, true}}, "help.materials.note"},
        {"tab.medium", {{pid::medium, false}, {pid::admixture, true}, {pid::admixtureFraction, true}, {pid::temperature, false},
                        {pid::humidity, true}, {pid::liquid, false}, {pid::liquidDepth, false}, {pid::liquidTemperature, false}, {pid::salinity, false},
                        {pid::freeSurface, false}, {pid::pressure, true}}, "help.medium.note"},
        {"tab.source", {{pid::srcX, false}, {pid::srcY, false}, {pid::srcZ, true}}, nullptr},
        {"tab.listener", {{pid::lisX, false}, {pid::lisY, false}, {pid::lisZ, true}, {pid::spacing, true}}, nullptr},
        {"tab.mix", {{pid::wet, false}, {pid::dry, false}, {pid::quality, true}}, nullptr},
        {"tab.creative", {{pid::crRoomScale, false}, {pid::crDecay, false}, {pid::crDensity, false}, {pid::crStretch, false},
                          {pid::crFreeze, false}, {pid::crFreezeTime, false}, {pid::crAbsorption, true}, {pid::crTilt, true},
                          {pid::crSpeed, true}, {pid::crMediumAbs, true}}, "creative.note"},
    };

    for (const auto& d : defs) {
        auto sec = std::make_unique<Section>();
        sec->titleKey = d.title;
        const juce::String title = d.title;
        sec->kind = title == "tab.creative" ? Section::Kind::Creative : title == "tab.mix" ? Section::Kind::Other : Section::Kind::Physical;
        if (sec->kind != Section::Kind::Other) {
            const bool cr = sec->kind == Section::Kind::Creative;
            sec->legend.setText(tr(cr ? "legend.creative" : "legend.physical"));
            sec->legend.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
            sec->legend.setColour(cr ? colours::creative : colours::physical);
            content.addAndMakeVisible(sec->legend);
        }
        if (sec->kind == Section::Kind::Creative) {
            sec->inactive.setText(tr("creative.inactive"));
            sec->inactive.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
            sec->inactive.setColour(colours::warning);
            content.addChildComponent(sec->inactive);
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
            if (row->creative) row->name.setColour(juce::Label::textColourId, colours::creative.brighter(0.35f));
            content.addAndMakeVisible(row->marker);
            // Name from the translation table, otherwise the parameter's own (already Polish) name.
            const auto translated = tr(rd.id);
            row->name.setText(translated != juce::String(rd.id) ? translated : param->getName(80), juce::dontSendNotification);
            row->name.setFont(juce::FontOptions(13.0f, juce::Font::bold));
            row->help.setText(tr(("help." + juce::String(rd.id)).toRawUTF8()));
            row->name.setBorderSize({0, 0, 0, 0});

            if (dynamic_cast<juce::AudioParameterBool*>(param) != nullptr) {
                row->toggle = std::make_unique<juce::ToggleButton>(tr("on"));
                row->buttonAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state, rd.id, *row->toggle);
                content.addAndMakeVisible(*row->toggle);
            } else if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(param)) {
                row->combo = std::make_unique<juce::ComboBox>();
                for (int i = 0; i < choice->choices.size(); ++i) row->combo->addItem(i18n::trName(choice->choices[i]), i + 1);
                row->comboAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state, rd.id, *row->combo);
                // The shape decides which shape controls are shown: relayout right away.
                if (juce::String(rd.id) == pid::shape) row->combo->onChange = [this] { layoutSection(); };
                // The liquid decides which MEDIUM controls apply (gas or liquid ones).
                if (juce::String(rd.id) == pid::liquid) row->combo->onChange = [this] { layoutSection(); };
                content.addAndMakeVisible(*row->combo);
            } else {
                auto& s = *(row->slider = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight));
                s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 110, 20);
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
                    s.textFromValueFunction = [this, dim](double v) {
                        const double metres = v * processor.state.getRawParameterValue(dim)->load();
                        return juce::String(juce::roundToInt(v * 100.0)) + " %  ·  " + localNumber(metres, 2) + " m";
                    };
                    s.valueFromTextFunction = [](const juce::String& t) { return parseNumber(t) / 100.0; };
                } else {
                    int decimals = 1;
                    juce::String unit;
                    if (id == pid::length || id == pid::width || id == pid::height || id == pid::spacing || id == pid::cornerRadius) { decimals = 2; unit = " m"; }
                    else if (id == pid::splay || id == pid::tilt) unit = juce::String::fromUTF8("°");
                    else if (id == pid::vault || id == pid::curvature) { decimals = 0; unit = " %"; }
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
            }
            content.addAndMakeVisible(row->name);
            content.addAndMakeVisible(row->help);
            sec->rows.push_back(std::move(row));
        }
        if (d.note) {
            sec->note.setText(tr(d.note));
            sec->note.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::italic)));
            sec->note.setColour(colours::warning.withAlpha(0.8f));
            content.addAndMakeVisible(sec->note);
        }
        sec->computed.setColour(colours::accent);
        content.addAndMakeVisible(sec->computed);
        sections.push_back(std::move(sec));

        auto tab = std::make_unique<juce::TextButton>(tr(d.title));
        if (title == "tab.creative") {
            tab->setColour(juce::TextButton::textColourOffId, colours::creative.brighter(0.3f));
            tab->setColour(juce::TextButton::buttonOnColourId, colours::creative.withAlpha(0.45f));
        }
        const int index = static_cast<int>(tabs.size());
        tab->onClick = [this, index] { showSection(index); };
        addAndMakeVisible(*tab);
        tabs.push_back(std::move(tab));
    }

    viewport.setViewedComponent(&content, false);
    viewport.setScrollBarsShown(true, false);
    viewport.setScrollBarThickness(8);
    addAndMakeVisible(viewport);
    showSection(0);
}

ControlPanel::~ControlPanel() = default;

void ControlPanel::setAdvanced(bool a) {
    advanced = a;
    layoutSection();
}

void ControlPanel::showSection(int index) {
    current = juce::jlimit(0, static_cast<int>(sections.size()) - 1, index);
    for (int i = 0; i < static_cast<int>(tabs.size()); ++i) tabs[static_cast<std::size_t>(i)]->setToggleState(i == current, juce::dontSendNotification);
    layoutSection();
    viewport.setViewPosition(0, 0);
}

void ControlPanel::refresh(const VisualSnapshotPtr& s) {
    snapshot = s;
    const bool creativeNow = isCreativeMode(processor.state);
    if (creativeNow != creativeMode) {
        creativeMode = creativeNow;
        layoutSection();
    }
    // Positions are shown in metres too, which depends on the room size: keep the text current.
    for (auto& sec : sections)
        for (auto& r : sec->rows)
            if (r->slider && (r->id.startsWith("source_") || r->id.startsWith("listener_") || r->id == pid::liquidTemperature))
                r->slider->updateText();

    // Room: volume and surface area of the simulated shape (computed from its mesh).
    {
        auto& room = *sections[0];
        juce::String t;
        if (s && s->volume > 0) {
            t << i18n::trf("room.computed", {localNumber(s->volume, 1), localNumber(s->surfaceArea, 1)});
            if (s->modesApproximate) t << "\n" << tr("room.modesApprox");
        }
        const bool shapeChanged = lastShape != static_cast<int>(buildShape(processor.state).kind);
        if (room.computed.getText() != t || shapeChanged) {
            room.computed.setText(t);
            lastShape = static_cast<int>(buildShape(processor.state).kind);
            if (current == 0) layoutSection();
        }
    }

    // Medium: properties the engine computed for the simulated state.
    auto& medium = *sections[2];
    juce::String txt;
    if (s) {
        const auto& m = s->medium;
        if (!m.propagates) {
            txt = tr("status.vacuum");
        } else if (m.liquid) {
            txt << tr("medium.liquidComputed") << "\n" << "c = " << localNumber(m.speedOfSound.value, 1) << " m/s\n"
                << juce::String::fromUTF8("ρ = ") << localNumber(m.density.value, 1) << juce::String::fromUTF8(" kg/m³\n")
                << "Z = " << localNumber(m.characteristicImpedance.value / 1.0e6, 3) << juce::String::fromUTF8(" MPa·s/m\n")
                << "T = " << localNumber(m.temperatureC, 1) << juce::String::fromUTF8(" °C,  p = ")
                << localNumber(m.pressurePa / 1000.0, 1) << " kPa";
            if (advanced)
                txt << "\n" << tr("medium.liquidAttenuation") << " " << localNumber(m.attenuationDbPerM[4], 6) << " / "
                    << localNumber(m.attenuationDbPerM[6], 6) << " / " << localNumber(m.attenuationDbPerM[8], 5) << " dB/m";
            for (std::size_t k = 0; k < m.noteKeys.size(); ++k)
                if (m.noteKeys[k] == "liquid.pressure_raised" || m.noteKeys[k] == "liquid.temperature_clamped" ||
                    m.noteKeys[k] == "liquid.fixed_data" || m.noteKeys[k] == "liquid.helium")
                    txt << "\n" << mediumNotePl(m.noteKeys[k]);
        } else {
            txt << tr("medium.computed") << "\n" << "c = " << localNumber(m.speedOfSound.value, 1) << " m/s\n"
                << juce::String::fromUTF8("ρ = ") << localNumber(m.density.value, 3) << juce::String::fromUTF8(" kg/m³\n")
                << "Z = " << localNumber(m.characteristicImpedance.value, 0) << juce::String::fromUTF8(" Pa·s/m\n")
                << juce::String::fromUTF8("γ = ") << localNumber(m.heatCapacityRatio.value, 3);
            if (advanced) {
                txt << "\n" << tr("medium.attenuation") << " "
                    << localNumber(m.attenuationDbPerM[4], 4) << " / " << localNumber(m.attenuationDbPerM[6], 4) << " / "
                    << localNumber(m.attenuationDbPerM[8], 3) << " dB/m";
            }
        }
    }
    const auto noteText = tr(selectedLiquid(processor.state) ? "medium.liquidNote" : "help.medium.note");
    if (medium.computed.getText() != txt || medium.note.getText() != noteText) {
        medium.computed.setText(txt);
        medium.note.setText(noteText);
        if (current == 2) layoutSection();
    }
}

void ControlPanel::paint(juce::Graphics& g) {
    g.fillAll(colours::panel);
    g.setColour(colours::outline);
    g.drawVerticalLine(0, 0.0f, static_cast<float>(getHeight()));
}

void ControlPanel::resized() {
    auto r = getLocalBounds().reduced(10, 10);
    // Tabs: the physical sections in two rows of three, the CREATIVE tab across a third row.
    const int tabH = 26;
    std::size_t idx = 0;
    for (const int perRow : {3, 3, 1}) {
        auto line = r.removeFromTop(tabH);
        const int w = line.getWidth() / perRow;
        for (int i = 0; i < perRow && idx < tabs.size(); ++i, ++idx) tabs[idx]->setBounds(line.removeFromLeft(w).reduced(2, 2));
    }
    r.removeFromTop(8);
    viewport.setBounds(r);
    layoutSection();
}

void ControlPanel::layoutSection() {
    const int w = juce::jmax(100, viewport.getWidth() - 12);
    int y = 4;
    for (int si = 0; si < static_cast<int>(sections.size()); ++si) {
        auto& sec = *sections[static_cast<std::size_t>(si)];
        const bool visibleSection = si == current;
        for (auto* l : {&sec.legend, &sec.inactive}) {
            const bool show = visibleSection && l->getText().isNotEmpty() && (l != &sec.inactive || !creativeMode);
            l->setVisible(show);
            if (!show) continue;
            const int h = l->heightFor(w);
            l->setBounds(0, y, w, h);
            y += h + 10;
        }
        const int indent = 9;
        for (auto& r : sec.rows) {
            const bool show = visibleSection && (advanced || !r->advancedOnly) && shapeUsesParameter(buildShape(processor.state).kind, r->id) &&
                              mediumUsesParameter(processor.state, r->id);
            juce::Component* ctl = r->slider ? static_cast<juce::Component*>(r->slider.get())
                                 : r->combo ? static_cast<juce::Component*>(r->combo.get()) : r->toggle.get();
            for (auto* c : {ctl, static_cast<juce::Component*>(&r->name), static_cast<juce::Component*>(&r->help),
                            static_cast<juce::Component*>(&r->marker)}) c->setVisible(show);
            if (!show) continue;
            // In PHYSICAL mode the creative controls stay visible but dimmed: never disabled silently,
            // the section says why they do nothing now.
            const bool enabled = !r->creative || creativeMode;
            for (auto* c : {ctl, static_cast<juce::Component*>(&r->name), static_cast<juce::Component*>(&r->help)}) {
                c->setEnabled(enabled);
                c->setAlpha(enabled ? 1.0f : 0.45f);
            }
            const int top = y;
            r->name.setBounds(indent, y, w - indent, 18);
            y += 20;
            ctl->setBounds(indent, y, w - indent, 24);
            y += 28;
            const int h = r->help.heightFor(w - indent);
            r->help.setBounds(indent, y, w - indent, h);
            r->marker.setBounds(0, top + 2, 3, y + h - top - 2);
            y += h + 16;
        }
        for (auto* l : {&sec.note, &sec.computed}) {
            const bool show = visibleSection && l->getText().isNotEmpty();
            l->setVisible(show);
            if (!show) continue;
            const int h = l->heightFor(w);
            l->setBounds(0, y, w, h);
            y += h + 12;
        }
    }
    content.setSize(w, y + 8);
}

} // namespace spacereverb::ui
