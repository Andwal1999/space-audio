#include "EqView.h"
#include "Strings.h"
#include "Theme.h"
#include <cmath>

namespace spacereverb::ui {

using i18n::tr;
using i18n::trf;
using space::render::EqFilterType;

namespace {
constexpr double kMinF = 20.0, kMaxF = 20000.0;
constexpr double kRangeDb = 24.0;         // EQ curve: +-24 dB
constexpr double kSpecTop = 0.0, kSpecBottom = -96.0;  // analyser: 0 .. -96 dBFS
constexpr float kFallDbPerFrame = 1.2f;   // analyser release, ~36 dB/s at 30 frames/s
constexpr double kTiltDbPerOct = 3.0;     // analyser tilt (pink noise looks flat)

juce::String hzText(double f) {
    return f >= 1000.0 ? i18n::number(f / 1000.0, f >= 10000.0 ? 1 : 2) + " kHz" : i18n::number(f, f < 100.0 ? 1 : 0) + " Hz";
}
juce::String dbText(double db) { return (db > 0.04 ? "+" : "") + i18n::number(db, 1) + " dB"; }

/** Short shape names for the narrow band strips. */
juce::StringArray shortTypeNames() {
    return {tr("eq.typeShort.bell"), tr("eq.typeShort.lowShelf"), tr("eq.typeShort.highShelf"),
            tr("eq.typeShort.highPass"), tr("eq.typeShort.lowPass"), tr("eq.typeShort.notch")};
}
} // namespace

// ---------------------------------------------------------------- analyser

SpectrumAnalyser::SpectrumAnalyser()
    : history(kSize, 0.0f), window(kSize), work(2 * kSize, 0.0f), display(kSize / 2 + 1, -200.0f), scratch(4096) {
    for (int i = 0; i < kSize; ++i)
        window[static_cast<std::size_t>(i)] = 0.5f - 0.5f * std::cos(juce::MathConstants<float>::twoPi * static_cast<float>(i) / kSize);
}

void SpectrumAnalyser::clear() {
    std::fill(history.begin(), history.end(), 0.0f);
    std::fill(display.begin(), display.end(), -200.0f);
}

void SpectrumAnalyser::update(eq::SpectrumTap& tap) {
    for (;;) {
        const int n = tap.pull(scratch.data(), static_cast<int>(scratch.size()));
        if (n <= 0) break;
        for (int i = 0; i < n; ++i) {
            history[static_cast<std::size_t>(writePos)] = scratch[static_cast<std::size_t>(i)];
            writePos = (writePos + 1) & (kSize - 1);
        }
        fresh += n;
    }
    if (fresh == 0) {
        for (auto& d : display) d = juce::jmax(-200.0f, d - kFallDbPerFrame);
        return;
    }
    fresh = 0;
    for (int i = 0; i < kSize; ++i)
        work[static_cast<std::size_t>(i)] = window[static_cast<std::size_t>(i)] * history[static_cast<std::size_t>((writePos + i) & (kSize - 1))];
    std::fill(work.begin() + kSize, work.end(), 0.0f);
    fft.performFrequencyOnlyForwardTransform(work.data(), true);
    const float norm = 4.0f / static_cast<float>(kSize);  // Hann: a full-scale sine reads 0 dB
    for (std::size_t k = 0; k < display.size(); ++k) {
        const float db = 20.0f * std::log10(work[k] * norm + 1e-10f);
        display[k] = juce::jmax(db, display[k] - kFallDbPerFrame);
    }
}

float SpectrumAnalyser::levelDb(double f0, double f1, double sampleRate) const {
    const double binHz = sampleRate / kSize;
    const double k0 = f0 / binHz, k1 = f1 / binHz;
    const int last = static_cast<int>(display.size()) - 1;
    float level;
    if (k1 - k0 < 1.0) {
        const double k = 0.5 * (k0 + k1);
        const int i = juce::jlimit(0, last - 1, static_cast<int>(k));
        const float t = static_cast<float>(juce::jlimit(0.0, 1.0, k - i));
        level = display[static_cast<std::size_t>(i)] * (1.0f - t) + display[static_cast<std::size_t>(i + 1)] * t;
    } else {
        level = -200.0f;
        for (int i = juce::jlimit(0, last, static_cast<int>(std::ceil(k0))); i <= juce::jlimit(0, last, static_cast<int>(k1)); ++i)
            level = juce::jmax(level, display[static_cast<std::size_t>(i)]);
    }
    const double f = std::sqrt(f0 * f1);
    return level + static_cast<float>(kTiltDbPerOct * std::log2(f / 1000.0));
}

// ---------------------------------------------------------------- curve

juce::Colour EqCurve::bandColour(int band) {
    static const juce::Colour c[] = {juce::Colour(0xff6fb7ff), juce::Colour(0xff5cc8a8), juce::Colour(0xffffd166),
                                     juce::Colour(0xffffa94d), juce::Colour(0xffe86ad2), juce::Colour(0xffb48cff)};
    return c[static_cast<std::size_t>(band) % (sizeof(c) / sizeof(c[0]))];
}

EqCurve::EqCurve(SpaceReverbProcessor& p, eq::Target t) : processor(p), target(t) {
    refs.bind(p.state, t);
    setRepaintsOnMouseActivity(false);
}

double EqCurve::sampleRate() const {
    const double fs = processor.getCurrentSampleRate();
    return fs > 0 ? fs : 48000.0;
}

void EqCurve::refresh(bool analyse) {
    if (analyse) {
        auto& taps = processor.getSpectrumTaps();
        const bool input = target == eq::Target::Input;
        before.update(taps.taps[input ? eq::SpectrumTaps::InputBefore : eq::SpectrumTaps::ReverbBefore]);
        after.update(taps.taps[input ? eq::SpectrumTaps::InputAfter : eq::SpectrumTaps::ReverbAfter]);
    } else if (analyserOn) {
        before.clear();
        after.clear();
    }
    analyserOn = analyse;
    repaint();
}

juce::Rectangle<float> EqCurve::plotArea() const {
    return getLocalBounds().toFloat().withTrimmedLeft(40.0f).withTrimmedRight(10.0f).withTrimmedTop(10.0f).withTrimmedBottom(22.0f);
}

float EqCurve::freqToX(double f) const {
    const auto a = plotArea();
    return a.getX() + a.getWidth() * static_cast<float>(std::log(f / kMinF) / std::log(kMaxF / kMinF));
}
double EqCurve::xToFreq(float x) const {
    const auto a = plotArea();
    return kMinF * std::pow(kMaxF / kMinF, juce::jlimit(0.0, 1.0, static_cast<double>((x - a.getX()) / a.getWidth())));
}
float EqCurve::dbToY(double db) const {
    const auto a = plotArea();
    return a.getCentreY() - static_cast<float>(db / kRangeDb) * a.getHeight() * 0.5f;
}
double EqCurve::yToDb(float y) const {
    const auto a = plotArea();
    return (a.getCentreY() - y) / (a.getHeight() * 0.5f) * kRangeDb;
}

juce::Point<float> EqCurve::nodePosition(int band) const {
    const auto s = refs.band(band);
    return {freqToX(s.frequencyHz), dbToY(space::render::eqTypeUsesGain(s.type) ? s.gainDb : 0.0)};
}

int EqCurve::hitNode(juce::Point<float> p) const {
    int best = -1;
    float bestD = 12.0f;
    for (int b = 0; b < eq::kBands; ++b) {
        const float d = nodePosition(b).getDistanceFrom(p);
        if (d < bestD) { bestD = d; best = b; }
    }
    return best;
}

void EqCurve::select(int band) {
    if (selected == band) return;
    selected = band;
    if (onSelect) onSelect(band);
    repaint();
}

void EqCurve::setParam(int band, const char* field, float plain) {
    if (auto* prm = processor.state.getParameter(eq::id(target, band, field)))
        prm->setValueNotifyingHost(prm->convertTo0to1(plain));
}

void EqCurve::paint(juce::Graphics& g) {
    const auto area = plotArea();
    g.setColour(colours::panel);
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.0f);
    g.setColour(colours::background.withAlpha(0.6f));
    g.fillRect(area);

    // Grid: decades and their 2x / 5x, every 6 dB.
    g.setFont(juce::FontOptions(10.5f));
    for (double f : {20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0}) {
        const float x = freqToX(f);
        g.setColour(colours::outline.withAlpha(0.8f));
        g.drawVerticalLine(juce::roundToInt(x), area.getY(), area.getBottom());
        g.setColour(colours::textDim);
        const auto label = f >= 1000.0 ? juce::String(juce::roundToInt(f / 1000.0)) + "k" : juce::String(juce::roundToInt(f));
        g.drawText(label, juce::Rectangle<float>(x - 20.0f, area.getBottom() + 3.0f, 40.0f, 14.0f), juce::Justification::centred);
    }
    for (int db = -24; db <= 24; db += 6) {
        const float y = dbToY(db);
        g.setColour(db == 0 ? colours::textDim.withAlpha(0.5f) : colours::outline.withAlpha(0.6f));
        g.drawHorizontalLine(juce::roundToInt(y), area.getX(), area.getRight());
        g.setColour(colours::textDim);
        g.drawText((db > 0 ? "+" : "") + juce::String(db), juce::Rectangle<float>(2.0f, y - 7.0f, 34.0f, 14.0f), juce::Justification::centredRight);
    }

    const double fs = sampleRate();
    const float step = 2.0f;
    // Analyser behind the curves: before the EQ filled and dim, after the EQ as a line.
    if (analyserOn) {
        auto specY = [&](float db) {
            return area.getY() + area.getHeight() * static_cast<float>((kSpecTop - juce::jlimit(kSpecBottom, kSpecTop, static_cast<double>(db))) / (kSpecTop - kSpecBottom));
        };
        auto spectrumPath = [&](const SpectrumAnalyser& a, bool closed) {
            juce::Path path;
            bool startedPath = false;
            for (float x = area.getX(); x <= area.getRight(); x += step) {
                const float y = specY(a.levelDb(xToFreq(x), xToFreq(x + step), fs));
                if (!startedPath) { path.startNewSubPath(x, closed ? area.getBottom() : y); startedPath = true; }
                path.lineTo(x, y);
            }
            if (closed) { path.lineTo(area.getRight(), area.getBottom()); path.closeSubPath(); }
            return path;
        };
        g.setColour(colours::textDim.withAlpha(0.16f));
        g.fillPath(spectrumPath(before, true));
        g.setColour(colours::accent.withAlpha(0.55f));
        g.strokePath(spectrumPath(after, false), juce::PathStrokeType(1.2f));
    }

    // Band curves and the total response.
    const bool sectionOn = refs.sectionOn();
    std::vector<float> total;
    std::vector<float> xs;
    for (float x = area.getX(); x <= area.getRight() + 0.5f; x += step) xs.push_back(x);
    total.assign(xs.size(), static_cast<float>(refs.outputGainDb()));
    g.saveState();
    g.reduceClipRegion(area.toNearestInt());
    for (int b = 0; b < eq::kBands; ++b) {
        const auto s = refs.band(b);
        if (!s.enabled) continue;
        juce::Path fill;
        fill.startNewSubPath(xs.front(), dbToY(0));
        for (std::size_t i = 0; i < xs.size(); ++i) {
            const double db = space::render::eqBandMagnitudeDb(s, xToFreq(xs[i]), fs);
            total[i] += static_cast<float>(db);
            fill.lineTo(xs[i], dbToY(juce::jlimit(-kRangeDb * 1.5, kRangeDb * 1.5, db)));
        }
        fill.lineTo(xs.back(), dbToY(0));
        fill.closeSubPath();
        const auto c = bandColour(b);
        g.setColour(c.withAlpha(sectionOn ? (b == selected ? 0.22f : 0.12f) : 0.05f));
        g.fillPath(fill);
    }
    juce::Path curve;
    for (std::size_t i = 0; i < xs.size(); ++i) {
        const float y = dbToY(juce::jlimit(-kRangeDb * 1.5, kRangeDb * 1.5, static_cast<double>(total[i])));
        if (i == 0) curve.startNewSubPath(xs[i], y); else curve.lineTo(xs[i], y);
    }
    g.setColour(sectionOn ? colours::text : colours::textDim.withAlpha(0.6f));
    if (sectionOn) g.strokePath(curve, juce::PathStrokeType(2.0f));
    else {
        juce::Path dashed;
        const float dashes[] = {5.0f, 4.0f};
        juce::PathStrokeType(1.4f).createDashedStroke(dashed, curve, dashes, 2);
        g.fillPath(dashed);
    }
    g.restoreState();

    // Nodes: filled = band on, ring = band off (drag it to switch it on).
    for (int b = 0; b < eq::kBands; ++b) {
        const auto s = refs.band(b);
        const auto p = nodePosition(b);
        const auto c = bandColour(b);
        const float r = (b == hovered || b == selected) ? 8.0f : 6.5f;
        if (s.enabled) {
            g.setColour(c.withAlpha(sectionOn ? 1.0f : 0.45f));
            g.fillEllipse(p.x - r, p.y - r, 2 * r, 2 * r);
            g.setColour(colours::background);
            g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
            g.drawText(juce::String(b + 1), juce::Rectangle<float>(p.x - r, p.y - r, 2 * r, 2 * r), juce::Justification::centred);
        } else {
            g.setColour(c.withAlpha(0.55f));
            g.drawEllipse(p.x - r + 1, p.y - r + 1, 2 * r - 2, 2 * r - 2, 1.4f);
        }
        if (b == selected) {
            g.setColour(c);
            g.drawEllipse(p.x - r - 3, p.y - r - 3, 2 * r + 6, 2 * r + 6, 1.0f);
        }
    }

    // Read-out of the hovered or selected band, or a hint.
    const int show = hovered >= 0 ? hovered : selected;
    juce::String text;
    if (show >= 0) {
        const auto s = refs.band(show);
        text = trf("eq.readout", {juce::String(show + 1), eq::typeNames()[static_cast<int>(s.type)], hzText(s.frequencyHz)});
        if (space::render::eqTypeUsesGain(s.type)) text << "   " << dbText(s.gainDb);
        text << "   Q " << i18n::number(s.q, 2);
        if (space::render::eqTypeUsesSlope(s.type)) text << "   " << s.slopeDbPerOct << " dB/okt";
        if (!s.enabled) text << "   (" << tr("eq.bandOff") << ")";
    } else {
        text = tr("eq.hint");
    }
    if (!sectionOn) text = tr("eq.sectionOff") + "   " + text;
    g.setFont(juce::FontOptions(12.0f));
    g.setColour(show >= 0 ? bandColour(show).brighter(0.3f) : colours::textDim);
    g.drawText(text, area.reduced(8.0f, 4.0f).removeFromTop(16.0f), juce::Justification::topLeft);
    if (analyserOn) {
        g.setColour(colours::textDim);
        g.setFont(juce::FontOptions(10.5f));
        g.drawText(tr("eq.analyserLegend"), area.reduced(8.0f, 4.0f).removeFromBottom(16.0f), juce::Justification::bottomRight);
    }
}

void EqCurve::mouseMove(const juce::MouseEvent& e) {
    const int h = hitNode(e.position);
    if (h != hovered) { hovered = h; repaint(); }
    setMouseCursor(h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void EqCurve::mouseExit(const juce::MouseEvent&) {
    if (hovered >= 0) { hovered = -1; repaint(); }
}

void EqCurve::mouseDown(const juce::MouseEvent& e) {
    const int h = hitNode(e.position);
    if (h < 0) { select(-1); return; }
    select(h);
    if (e.mods.isPopupMenu()) { showBandMenu(h); return; }
    dragging = h;
    for (const char* f : {"freq", "gain", "on"})
        if (auto* prm = processor.state.getParameter(eq::id(target, h, f))) prm->beginChangeGesture();
    if (!refs.band(h).enabled) setParam(h, "on", 1.0f);  // dragging a ring switches the band on
}

void EqCurve::mouseDrag(const juce::MouseEvent& e) {
    if (dragging < 0) return;
    const auto s = refs.band(dragging);
    setParam(dragging, "freq", static_cast<float>(juce::jlimit(kMinF, kMaxF, xToFreq(e.position.x))));
    if (space::render::eqTypeUsesGain(s.type))
        setParam(dragging, "gain", static_cast<float>(juce::jlimit(-kRangeDb, kRangeDb, yToDb(e.position.y))));
    repaint();
}

void EqCurve::mouseUp(const juce::MouseEvent&) {
    if (dragging < 0) return;
    for (const char* f : {"freq", "gain", "on"})
        if (auto* prm = processor.state.getParameter(eq::id(target, dragging, f))) prm->endChangeGesture();
    dragging = -1;
}

void EqCurve::mouseDoubleClick(const juce::MouseEvent& e) {
    const int h = hitNode(e.position);
    if (h >= 0) {  // double click on a node: band on / off
        setParam(h, "on", refs.band(h).enabled ? 0.0f : 1.0f);
        return;
    }
    // Double click on an empty spot: the first free band becomes a bell right there.
    for (int b = 0; b < eq::kBands; ++b) {
        if (refs.band(b).enabled) continue;
        setParam(b, "type", static_cast<float>(EqFilterType::Bell));
        setParam(b, "freq", static_cast<float>(xToFreq(e.position.x)));
        setParam(b, "gain", static_cast<float>(juce::jlimit(-kRangeDb, kRangeDb, yToDb(e.position.y))));
        setParam(b, "on", 1.0f);
        select(b);
        return;
    }
}

void EqCurve::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    int b = hitNode(e.position);
    if (b < 0) b = selected;
    if (b < 0) { Component::mouseWheelMove(e, w); return; }
    const double q = refs.band(b).q * std::pow(1.25, (w.isReversed ? -w.deltaY : w.deltaY) * 4.0);
    if (auto* prm = processor.state.getParameter(eq::id(target, b, "q"))) {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost(prm->convertTo0to1(static_cast<float>(q)));
        prm->endChangeGesture();
    }
}

void EqCurve::showBandMenu(int band) {
    const auto s = refs.band(band);
    juce::PopupMenu m;
    m.addSectionHeader(trf("eq.bandN", {juce::String(band + 1)}));
    m.addItem(1, s.enabled ? tr("eq.menu.off") : tr("eq.menu.on"));
    m.addSeparator();
    for (int t = 0; t < space::render::kNumEqFilterTypes; ++t) m.addItem(10 + t, eq::typeNames()[t], true, static_cast<int>(s.type) == t);
    if (space::render::eqTypeUsesSlope(s.type)) {
        m.addSeparator();
        for (int i = 0; i < 4; ++i) m.addItem(20 + i, juce::String(eq::kSlopes[i]) + " dB/okt", true, s.slopeDbPerOct == eq::kSlopes[i]);
    }
    juce::Component::SafePointer<EqCurve> safe(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition(), [safe, band](int r) {
        if (safe == nullptr || r == 0) return;
        auto set = [&](const char* f, float v) {
            if (auto* prm = safe->processor.state.getParameter(eq::id(safe->target, band, f))) {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost(prm->convertTo0to1(v));
                prm->endChangeGesture();
            }
        };
        if (r == 1) set("on", safe->refs.band(band).enabled ? 0.0f : 1.0f);
        else if (r >= 10 && r < 20) set("type", static_cast<float>(r - 10));
        else if (r >= 20) set("slope", static_cast<float>(r - 20));
    });
}

// ---------------------------------------------------------------- band strip

EqBandStrip::EqBandStrip(SpaceReverbProcessor& p, eq::Target t, int b) : processor(p), target(t), band(b) {
    auto& st = p.state;
    on.setButtonText(juce::String(b + 1));
    on.setColour(juce::ToggleButton::tickColourId, EqCurve::bandColour(b));
    on.setColour(juce::ToggleButton::textColourId, EqCurve::bandColour(b));
    on.setTooltip(tr("eq.tip.on"));
    addAndMakeVisible(on);
    type.addItemList(shortTypeNames(), 1);  // full names in the menu of the curve and in the DAW
    type.setTooltip(tr("eq.tip.type"));
    addAndMakeVisible(type);
    slope.addItemList(juce::StringArray{"12 dB/okt", "24 dB/okt", "36 dB/okt", "48 dB/okt"}, 1);
    slope.setTooltip(tr("eq.tip.slope"));
    addAndMakeVisible(slope);
    for (auto* s : {&freq, &gain, &q}) {
        s->setSliderStyle(juce::Slider::LinearBar);
        s->setTextBoxStyle(juce::Slider::TextBoxLeft, false, 80, 20);
        s->setColour(juce::Slider::trackColourId, EqCurve::bandColour(b).withAlpha(0.35f));
        addAndMakeVisible(*s);
    }
    freq.setTooltip(tr("eq.tip.freq"));
    gain.setTooltip(tr("eq.tip.gain"));
    q.setTooltip(tr("eq.tip.q"));
    const std::pair<juce::Label*, const char*> labels[] = {{&freqLabel, "eq.short.freq"}, {&gainLabel, "eq.short.gain"}, {&qLabel, "eq.short.q"}, {&slopeLabel, "eq.short.slope"}};
    for (auto [l, key] : labels) {
        l->setText(tr(key), juce::dontSendNotification);
        l->setFont(juce::FontOptions(11.0f));
        l->setColour(juce::Label::textColourId, colours::textDim);
        l->setBorderSize({0, 0, 0, 0});
        l->setInterceptsMouseClicks(false, false);
        addAndMakeVisible(*l);
    }
    onA = std::make_unique<ButtonAttachment>(st, eq::id(t, b, "on"), on);
    typeA = std::make_unique<ComboAttachment>(st, eq::id(t, b, "type"), type);
    slopeA = std::make_unique<ComboAttachment>(st, eq::id(t, b, "slope"), slope);
    freqA = std::make_unique<SliderAttachment>(st, eq::id(t, b, "freq"), freq);
    gainA = std::make_unique<SliderAttachment>(st, eq::id(t, b, "gain"), gain);
    qA = std::make_unique<SliderAttachment>(st, eq::id(t, b, "q"), q);
    for (auto* s : {&freq, &gain, &q}) s->onDragStart = [this] { if (onSelect) onSelect(band); };
}

void EqBandStrip::refresh(bool selected) {
    const auto kind = static_cast<EqFilterType>(type.getSelectedItemIndex());
    const bool usesGain = space::render::eqTypeUsesGain(kind), usesSlope = space::render::eqTypeUsesSlope(kind);
    if (gain.isEnabled() != usesGain) { gain.setEnabled(usesGain); gainLabel.setAlpha(usesGain ? 1.0f : 0.4f); }
    if (slope.isEnabled() != usesSlope) { slope.setEnabled(usesSlope); slopeLabel.setAlpha(usesSlope ? 1.0f : 0.4f); }
    const float alpha = on.getToggleState() ? 1.0f : 0.55f;
    for (juce::Component* c : {static_cast<juce::Component*>(&type), static_cast<juce::Component*>(&freq), static_cast<juce::Component*>(&gain),
                               static_cast<juce::Component*>(&q), static_cast<juce::Component*>(&slope)})
        c->setAlpha(alpha * (c->isEnabled() ? 1.0f : 0.5f));
    if (selected != isSelected) { isSelected = selected; repaint(); }
}

void EqBandStrip::paint(juce::Graphics& g) {
    const auto r = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(isSelected ? colours::panelRaised : colours::panel);
    g.fillRoundedRectangle(r, 5.0f);
    g.setColour(isSelected ? EqCurve::bandColour(band) : colours::outline);
    g.drawRoundedRectangle(r, 5.0f, 1.0f);
}

void EqBandStrip::resized() {
    auto r = getLocalBounds().reduced(6, 5);
    auto top = r.removeFromTop(24);
    on.setBounds(top.removeFromLeft(36));
    type.setBounds(top);
    r.removeFromTop(5);
    const int rowH = juce::jmax(20, (r.getHeight() - 9) / 4);
    auto row = [&](juce::Label& l, juce::Component& c) {
        auto x = r.removeFromTop(rowH);
        r.removeFromTop(3);
        l.setBounds(x.removeFromLeft(42));
        c.setBounds(x.reduced(0, 1));
    };
    row(freqLabel, freq);
    row(gainLabel, gain);
    row(qLabel, q);
    row(slopeLabel, slope);
}

// ---------------------------------------------------------------- page

EqPage::EqPage(SpaceReverbProcessor& p, eq::Target t) : target(t), curve(p, t) {
    on.setButtonText(tr(t == eq::Target::Input ? "eq.on.input" : "eq.on.reverb"));
    on.setTooltip(tr("eq.tip.sectionOn"));
    addAndMakeVisible(on);
    outputLabel.setText(tr("eq.output"), juce::dontSendNotification);
    outputLabel.setFont(juce::FontOptions(12.0f));
    outputLabel.setColour(juce::Label::textColourId, colours::textDim);
    outputLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(outputLabel);
    output.setSliderStyle(juce::Slider::LinearHorizontal);
    output.setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 20);
    output.setTooltip(tr("eq.tip.output"));
    addAndMakeVisible(output);
    help.setText(tr(t == eq::Target::Input ? "eq.help.input" : "eq.help.reverb"), juce::dontSendNotification);
    help.setFont(juce::FontOptions(11.5f));
    help.setColour(juce::Label::textColourId, colours::textDim);
    help.setMinimumHorizontalScale(1.0f);
    addAndMakeVisible(help);
    onA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state, eq::id(t, -1, "on"), on);
    outputA = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state, eq::id(t, -1, "gain"), output);
    addAndMakeVisible(curve);
    // Selecting a band in the curve highlights its strip, and the other way round.
    curve.onSelect = [this](int band) { selectedBand = band; };
    for (int b = 0; b < eq::kBands; ++b) {
        auto s = std::make_unique<EqBandStrip>(p, t, b);
        s->onSelect = [this](int band) { selectedBand = band; curve.setSelectedBand(band); };
        addAndMakeVisible(*s);
        strips.push_back(std::move(s));
    }
}

void EqPage::refresh(bool analyse) {
    curve.refresh(analyse);
    for (int b = 0; b < eq::kBands; ++b) strips[static_cast<std::size_t>(b)]->refresh(b == selectedBand);
}

void EqPage::resized() {
    auto r = getLocalBounds();
    auto top = r.removeFromTop(28);
    on.setBounds(top.removeFromLeft(190));
    top.removeFromLeft(8);
    auto out = top.removeFromLeft(280);
    outputLabel.setBounds(out.removeFromLeft(70));
    output.setBounds(out.withTrimmedLeft(6));
    top.removeFromLeft(12);
    help.setBounds(top);
    r.removeFromTop(6);
    auto stripArea = r.removeFromBottom(juce::jlimit(150, 176, r.getHeight() / 3));
    r.removeFromBottom(8);
    curve.setBounds(r);
    const int gap = 6;
    const int w = (stripArea.getWidth() - gap * (eq::kBands - 1)) / eq::kBands;
    for (auto& s : strips) {
        s->setBounds(stripArea.removeFromLeft(w));
        stripArea.removeFromLeft(gap);
    }
}

// ---------------------------------------------------------------- view

EqView::EqView(SpaceReverbProcessor& p) : processor(p), inputPage(p, eq::Target::Input), reverbPage(p, eq::Target::Reverb) {
    inputTab.setButtonText(tr("eq.tab.input"));
    reverbTab.setButtonText(tr("eq.tab.reverb"));
    inputTab.setTooltip(tr("eq.help.input"));
    reverbTab.setTooltip(tr("eq.help.reverb"));
    inputTab.onClick = [this] { show(0); };
    reverbTab.onClick = [this] { show(1); };
    addAndMakeVisible(inputTab);
    addAndMakeVisible(reverbTab);
    analyser.setButtonText(tr("eq.analyser"));
    analyser.setTooltip(tr("eq.tip.analyser"));
    analyser.setToggleState(true, juce::dontSendNotification);
    addAndMakeVisible(analyser);
    addChildComponent(inputPage);
    addChildComponent(reverbPage);
    show(0);
}

EqView::~EqView() { processor.getSpectrumTaps().active = false; }

void EqView::show(int page) {
    current = page;
    inputTab.setToggleState(page == 0, juce::dontSendNotification);
    reverbTab.setToggleState(page == 1, juce::dontSendNotification);
    inputPage.setVisible(page == 0);
    reverbPage.setVisible(page == 1);
}

void EqView::visibilityChanged() {
    if (!isVisible()) processor.getSpectrumTaps().active = false;
}

void EqView::refresh() {
    // isVisible (not isShowing): the editor hides this view when the 3D view is chosen, and the
    // editor itself only exists while it is open.
    const bool analyse = isVisible() && analyser.getToggleState();
    processor.getSpectrumTaps().active = analyse;
    (current == 0 ? inputPage : reverbPage).refresh(analyse);
}

void EqView::paint(juce::Graphics& g) { g.fillAll(colours::background); }

void EqView::resized() {
    auto r = getLocalBounds().reduced(12, 8);
    if (!inputTab.isVisible()) {
        // Page chosen by the signal chain: the analyser switch sits on the page's first row, at the right.
        analyser.setBounds(r.getRight() - 190, r.getY(), 190, 30);
        inputPage.setBounds(r);
        reverbPage.setBounds(r);
        return;
    }
    auto top = r.removeFromTop(30);
    inputTab.setBounds(top.removeFromLeft(190));
    top.removeFromLeft(6);
    reverbTab.setBounds(top.removeFromLeft(190));
    analyser.setBounds(top.removeFromRight(190));
    r.removeFromTop(8);
    inputPage.setBounds(r);
    reverbPage.setBounds(r);
}

} // namespace spacereverb::ui
