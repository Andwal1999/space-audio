#include "MacroBar.h"
#include "../SceneParameters.h"
#include "Strings.h"
#include "Theme.h"
#include <cmath>

namespace spacereverb::ui {

using i18n::tr;

namespace {
constexpr double kMinSize = 2.0;   // cube root of the volume, metres (smallest room 2 x 2 x 2 m)
constexpr double kMaxSize = 36.8;  // 50 x 40 x 25 m
constexpr double kMinDistance = 0.3;

juce::RangedAudioParameter* param(SpaceReverbProcessor& p, const char* id) { return p.state.getParameter(id); }
double raw(const SpaceReverbProcessor& p, const char* id) { return p.state.getRawParameterValue(id)->load(); }

void setPlain(juce::RangedAudioParameter* prm, double v) {
    if (prm == nullptr) return;
    const auto range = prm->getNormalisableRange();
    const float norm = prm->convertTo0to1(juce::jlimit(range.start, range.end, static_cast<float>(v)));
    if (std::abs(prm->getValue() - norm) > 1e-6f) prm->setValueNotifyingHost(norm);
}
} // namespace

void MacroLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s) {
    const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h));
    const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f - 4.0f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const auto colour = s.findColour(juce::Slider::rotarySliderFillColourId);
    juce::Path track, value;
    track.addCentredArc(c.x, c.y, radius, radius, 0.0f, start, end, true);
    value.addCentredArc(c.x, c.y, radius, radius, 0.0f, start, angle, true);
    const juce::PathStrokeType stroke(4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour(colours::outline);
    g.strokePath(track, stroke);
    g.setColour(colour.withAlpha(s.isEnabled() ? 1.0f : 0.4f));
    g.strokePath(value, stroke);
    const float inner = radius * 0.62f;
    g.setColour(colours::panelRaised);
    g.fillEllipse(c.x - inner, c.y - inner, inner * 2.0f, inner * 2.0f);
    g.setColour(colours::outline.brighter(0.2f));
    g.drawEllipse(c.x - inner, c.y - inner, inner * 2.0f, inner * 2.0f, 1.0f);
    const juce::Point<float> tip(c.x + inner * 0.85f * std::sin(angle), c.y - inner * 0.85f * std::cos(angle));
    g.setColour(colours::text);
    g.drawLine(juce::Line<float>(c, tip), 2.5f);
}

struct MacroBar::Knob {
    juce::Slider slider{juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox};
    juce::Label title, value;
    bool creative = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

MacroBar::Knob& MacroBar::add(const juce::String& titleKey, const juce::String& helpKey, bool creative) {
    static MacroLookAndFeel lnf;
    auto k = std::make_unique<Knob>();
    k->creative = creative;
    k->slider.setLookAndFeel(&lnf);
    k->slider.setColour(juce::Slider::rotarySliderFillColourId, creative ? colours::creative : colours::accent);
    k->slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    k->slider.setPopupDisplayEnabled(false, false, nullptr);
    const auto help = tr(titleKey.toRawUTF8()) + ": " + tr(helpKey.toRawUTF8());
    k->slider.setTooltip(help);
    k->title.setText(tr(titleKey.toRawUTF8()), juce::dontSendNotification);
    k->title.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    k->title.setColour(juce::Label::textColourId, creative ? colours::creative.brighter(0.35f) : colours::text.darker(0.15f));
    k->title.setJustificationType(juce::Justification::centred);
    k->title.setTooltip(help);
    k->value.setFont(juce::FontOptions(11.5f));
    k->value.setColour(juce::Label::textColourId, colours::textDim);
    k->value.setJustificationType(juce::Justification::centred);
    k->value.setTooltip(help);
    addAndMakeVisible(k->slider);
    addAndMakeVisible(k->title);
    addAndMakeVisible(k->value);
    knobs.push_back(std::move(k));
    return *knobs.back();
}

MacroBar::MacroBar(SpaceReverbProcessor& p) : processor(p) {
    // SIZE: cube root of the volume; turning scales the three dimensions together (proportions kept
    // until a dimension reaches its limit).
    size = &add("macro.size", "macro.size.help", false);
    size->slider.setRange(kMinSize, kMaxSize, 0.001);
    size->slider.setSkewFactorFromMidPoint(8.0);
    size->slider.setDoubleClickReturnValue(true, std::cbrt(8.0 * 6.0 * 3.5));
    size->slider.onDragStart = [this] { for (auto* id : {pid::length, pid::width, pid::height}) param(processor, id)->beginChangeGesture(); };
    size->slider.onDragEnd = [this] { for (auto* id : {pid::length, pid::width, pid::height}) param(processor, id)->endChangeGesture(); };
    size->slider.onValueChange = [this] { applySize(size->slider.getValue()); };

    // DISTANCE: share of the longest possible source-listener distance along the current direction.
    distance = &add("macro.distance", "macro.distance.help", false);
    distance->slider.setRange(0.0, 1.0, 0.0001);
    distance->slider.onDragStart = [this] { for (auto* id : {pid::lisX, pid::lisY, pid::lisZ}) param(processor, id)->beginChangeGesture(); };
    distance->slider.onDragEnd = [this] { for (auto* id : {pid::lisX, pid::lisY, pid::lisZ}) param(processor, id)->endChangeGesture(); };
    distance->slider.onValueChange = [this] { applyDistance(distance->slider.getValue()); };

    struct Direct { const char* title; const char* help; const char* id; bool creative; int decimals; const char* unit; };
    const Direct direct[] = {
        {"macro.stereo", "macro.stereo.help", pid::spacing, false, 2, " m"},
        {"macro.decay", "macro.decay.help", pid::crDecay, true, 2, " \xc3\x97"},
        {"macro.density", "macro.density.help", pid::crDensity, true, 2, " \xc3\x97"},
        {"macro.dry", "macro.dry.help", pid::dry, false, 1, " dB"},
        {"macro.wet", "macro.wet.help", pid::wet, false, 1, " dB"},
    };
    for (const auto& d : direct) {
        auto* prm = param(processor, d.id);
        if (prm == nullptr) continue; // never show a knob for a parameter that does not exist
        auto& k = add(d.title, d.help, d.creative);
        const int decimals = d.decimals;
        const auto unit = juce::String::fromUTF8(d.unit);
        k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state, d.id, k.slider);
        k.slider.textFromValueFunction = [decimals, unit](double v) { return i18n::number(v, decimals) + unit; };
        k.slider.setDoubleClickReturnValue(true, prm->convertFrom0to1(prm->getDefaultValue()));
    }
    creativeMode = isCreativeMode(processor.state);
    refresh();
}

MacroBar::~MacroBar() {
    for (auto& k : knobs) k->slider.setLookAndFeel(nullptr);
}

double MacroBar::currentSize() const {
    return std::cbrt(raw(processor, pid::length) * raw(processor, pid::width) * raw(processor, pid::height));
}

void MacroBar::applySize(double target) {
    const double now = currentSize();
    if (now <= 0.0 || std::abs(target - now) < 1e-4) return;
    const double k = target / now;
    for (auto* id : {pid::length, pid::width, pid::height}) setPlain(param(processor, id), raw(processor, id) * k);
}

/** Longest distance (metres) from the source along the direction to the listener; `now` = current distance. */
double MacroBar::distanceRange(double& now) const {
    const double dim[3] = {raw(processor, pid::length), raw(processor, pid::width), raw(processor, pid::height)};
    const double src[3] = {raw(processor, pid::srcX), raw(processor, pid::srcY), raw(processor, pid::srcZ)};
    const double lis[3] = {raw(processor, pid::lisX), raw(processor, pid::lisY), raw(processor, pid::lisZ)};
    double d[3], len = 0.0;
    for (int i = 0; i < 3; ++i) { d[i] = (lis[i] - src[i]) * dim[i]; len += d[i] * d[i]; }
    now = std::sqrt(len);
    if (now < 1e-6) { d[0] = 1.0; d[1] = d[2] = 0.0; now = 0.0; len = 1.0; }
    len = std::sqrt(len);
    double tMax = 1e9;
    for (int i = 0; i < 3; ++i) {
        const double u = d[i] / len; // metres of this axis per metre of distance
        if (std::abs(u) < 1e-9) continue;
        const double limit = (u > 0 ? 0.95 - src[i] : src[i] - 0.05) * dim[i];
        tMax = juce::jmin(tMax, limit / std::abs(u));
    }
    return juce::jmax(kMinDistance + 0.01, tMax);
}

void MacroBar::applyDistance(double share) {
    double now = 0.0;
    const double maxD = distanceRange(now);
    const double target = kMinDistance + (maxD - kMinDistance) * juce::jlimit(0.0, 1.0, share);
    const double dim[3] = {raw(processor, pid::length), raw(processor, pid::width), raw(processor, pid::height)};
    const double src[3] = {raw(processor, pid::srcX), raw(processor, pid::srcY), raw(processor, pid::srcZ)};
    const double lis[3] = {raw(processor, pid::lisX), raw(processor, pid::lisY), raw(processor, pid::lisZ)};
    double d[3] = {(lis[0] - src[0]) * dim[0], (lis[1] - src[1]) * dim[1], (lis[2] - src[2]) * dim[2]};
    if (now < 1e-6) { d[0] = 1.0; d[1] = d[2] = 0.0; now = 1.0; }
    const char* ids[3] = {pid::lisX, pid::lisY, pid::lisZ};
    for (int i = 0; i < 3; ++i) setPlain(param(processor, ids[i]), src[i] + d[i] / now * target / dim[i]);
}

void MacroBar::refresh() {
    const bool creativeNow = isCreativeMode(processor.state);
    if (creativeNow != creativeMode) {
        creativeMode = creativeNow;
        resized();
    }
    if (!size->slider.isMouseButtonDown()) size->slider.setValue(juce::jlimit(kMinSize, kMaxSize, currentSize()), juce::dontSendNotification);
    double now = 0.0;
    const double maxD = distanceRange(now);
    if (!distance->slider.isMouseButtonDown())
        distance->slider.setValue(juce::jlimit(0.0, 1.0, (now - kMinDistance) / (maxD - kMinDistance)), juce::dontSendNotification);

    const double volume = raw(processor, pid::length) * raw(processor, pid::width) * raw(processor, pid::height);
    for (auto& k : knobs) {
        juce::String text;
        if (k.get() == size) text = juce::String::fromUTF8("V ") + i18n::number(volume, 0) + juce::String::fromUTF8(" m³");
        else if (k.get() == distance) text = i18n::number(now, 2) + " m";
        else text = k->slider.getTextFromValue(k->slider.getValue());
        if (k->value.getText() != text) k->value.setText(text, juce::dontSendNotification);
    }
}

void MacroBar::paint(juce::Graphics& g) {
    g.fillAll(colours::panel.darker(0.15f));
    g.setColour(colours::outline);
    g.drawHorizontalLine(0, 0.0f, static_cast<float>(getWidth()));
}

void MacroBar::resized() {
    auto r = getLocalBounds().reduced(14, 6);
    const int w = 104;
    for (auto& k : knobs) {
        const bool show = !k->creative || creativeMode;
        for (juce::Component* c : {static_cast<juce::Component*>(&k->slider), static_cast<juce::Component*>(&k->title),
                                   static_cast<juce::Component*>(&k->value)}) c->setVisible(show);
        if (!show) continue;
        auto col = r.removeFromLeft(w);
        k->value.setBounds(col.removeFromBottom(15));
        k->title.setBounds(col.removeFromBottom(15));
        k->slider.setBounds(col.withSizeKeepingCentre(juce::jmin(col.getWidth(), col.getHeight()), col.getHeight()));
        r.removeFromLeft(6);
    }
}

} // namespace spacereverb::ui
