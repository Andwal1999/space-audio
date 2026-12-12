#include "ResponseView.h"
#include "Strings.h"
#include "Theme.h"
#include <cmath>

namespace spacereverb::ui {

using i18n::tr;
using i18n::trf;

namespace {
constexpr float kFloorDb = -80.0f;

juce::String num(double v, int decimals) { return v > 0.0 ? i18n::number(v, decimals) : juce::String::fromUTF8("–"); }
} // namespace

void ResponseView::setSnapshot(const VisualSnapshotPtr& s) {
    if (s == snapshot) return;
    snapshot = s;
    repaint();
}

void ResponseView::paint(juce::Graphics& g) {
    g.fillAll(colours::panel);
    g.setColour(colours::outline);
    g.drawHorizontalLine(0, 0.0f, static_cast<float>(getWidth()));

    auto r = getLocalBounds().reduced(12, 8);
    auto head = r.removeFromTop(20);
    g.setColour(colours::text);
    g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    g.drawText(tr("resp.title"), head, juce::Justification::centredLeft);

    if (snapshot == nullptr || (!snapshot->silent && snapshot->envelopeDb.empty())) {
        g.setColour(colours::textDim);
        g.drawText(tr("resp.empty"), r, juce::Justification::centred);
        return;
    }
    if (snapshot->silent) {
        g.setColour(colours::warning);
        g.setFont(juce::FontOptions(14.0f));
        g.drawText(tr("resp.vacuum"), r, juce::Justification::centred);
        return;
    }

    // Legend in the header.
    g.setFont(juce::FontOptions(12.0f));
    auto legendItem = [&](juce::Rectangle<int> cell, juce::Colour c, int thickness, const juce::String& text) {
        g.setColour(c);
        g.fillRect(cell.removeFromLeft(16).withSizeKeepingCentre(16, thickness));
        g.setColour(colours::textDim);
        g.drawText(text, cell.withTrimmedLeft(6), juce::Justification::centredLeft);
    };
    auto lg = head.removeFromRight(520);
    legendItem(lg.removeFromRight(260), colours::edc, 3, tr("resp.edc"));
    legendItem(lg, colours::ir.withAlpha(0.6f), 8, tr("resp.ir"));

    if (advanced) {
        drawBands(g, r.removeFromRight(300));
        r.removeFromRight(12);
    }
    if (advanced && !snapshot->modes.empty()) {
        auto line = r.removeFromBottom(18);
        juce::String m = tr(snapshot->modesApproximate ? "resp.modes.approx" : "resp.modes").replace("%1", num(snapshot->crossoverHz, 0)) + " ";
        const int n = juce::jmin(6, static_cast<int>(snapshot->modes.size()));
        for (int i = 0; i < n; ++i) {
            const auto& md = snapshot->modes[static_cast<std::size_t>(i)];
            m << num(md.frequencyHz, 1) << " Hz";
            if (!snapshot->modesApproximate) m << " (" << md.nx << "," << md.ny << "," << md.nz << ")";
            m << (i + 1 < n ? ", " : "");
        }
        if (static_cast<int>(snapshot->modes.size()) > n) m << " …";
        g.setColour(colours::textDim);
        g.setFont(juce::FontOptions(11.5f));
        g.drawFittedText(m, line, juce::Justification::centredLeft, 1);
    }
    drawPlot(g, r);
}

void ResponseView::drawPlot(juce::Graphics& g, juce::Rectangle<int> area) const {
    const auto& env = snapshot->envelopeDb;
    const auto& edc = snapshot->edcDb;
    const double binS = snapshot->binS;

    // Time axis: until the decay curve falls below the plot floor (plus 10 %), at least 0.2 s.
    std::size_t last = edc.size();
    for (std::size_t i = 0; i < edc.size(); ++i)
        if (edc[i] < kFloorDb) { last = i; break; }
    const double tMax = juce::jmax(0.2, 1.1 * static_cast<double>(last) * binS);

    auto axisY = area.removeFromBottom(16);
    auto axisX = area.removeFromLeft(34);
    const auto plot = area.toFloat();
    auto xOf = [&](double t) { return plot.getX() + static_cast<float>(t / tMax) * plot.getWidth(); };
    auto yOf = [&](float db) { return plot.getY() + juce::jlimit(0.0f, 1.0f, db / kFloorDb) * plot.getHeight(); };

    g.setColour(colours::background);
    g.fillRect(plot);
    g.setFont(juce::FontOptions(10.5f));
    for (int db = 0; db >= static_cast<int>(kFloorDb); db -= 20) {
        const float y = yOf(static_cast<float>(db));
        g.setColour(colours::outline);
        g.drawHorizontalLine(juce::roundToInt(y), plot.getX(), plot.getRight());
        g.setColour(colours::textDim);
        g.drawText(juce::String(db) + " dB", axisX.withY(juce::roundToInt(y) - 7).withHeight(14), juce::Justification::centredRight);
    }
    const double step = tMax > 4 ? 1.0 : tMax > 2 ? 0.5 : tMax > 0.8 ? 0.2 : 0.1;
    for (double t = 0; t <= tMax + 1e-9; t += step) {
        const float x = xOf(t);
        g.setColour(colours::outline);
        g.drawVerticalLine(juce::roundToInt(x), plot.getY(), plot.getBottom());
        g.setColour(colours::textDim);
        if (x < plot.getRight() - 80.0f) // keep room for the axis title
            g.drawText(i18n::number(t, step < 0.5 ? 1 : 1), juce::Rectangle<int>(40, 14).withCentre({juce::roundToInt(x), axisY.getCentreY()}),
                       juce::Justification::centred);
    }
    g.drawText(tr("resp.time"), axisY.removeFromRight(60), juce::Justification::centredRight);

    // -60 dB reference (the definition of the reverberation time).
    g.setColour(colours::textDim.withAlpha(0.6f));
    const float y60 = yOf(-60.0f);
    g.drawDashedLine({plot.getX(), y60, plot.getRight(), y60}, std::array<float, 2>{4.0f, 4.0f}.data(), 2, 1.0f);

    // Envelope as a filled area, one column per pixel (max of the bins it covers).
    juce::Path envPath;
    envPath.startNewSubPath(plot.getX(), plot.getBottom());
    const int w = juce::roundToInt(plot.getWidth());
    for (int px = 0; px < w; ++px) {
        const double t0 = tMax * px / w, t1 = tMax * (px + 1) / w;
        auto b0 = static_cast<std::size_t>(t0 / binS), b1 = static_cast<std::size_t>(t1 / binS) + 1;
        float m = -200.0f;
        for (std::size_t b = b0; b < juce::jmin(b1, env.size()); ++b) m = juce::jmax(m, env[b]);
        envPath.lineTo(plot.getX() + static_cast<float>(px), yOf(m));
    }
    envPath.lineTo(plot.getRight(), plot.getBottom());
    envPath.closeSubPath();
    g.setColour(colours::ir.withAlpha(0.35f));
    g.fillPath(envPath);

    juce::Path edcPath;
    bool started = false;
    for (std::size_t b = 0; b < edc.size(); ++b) {
        const double t = static_cast<double>(b) * binS;
        if (t > tMax) break;
        const juce::Point<float> p{xOf(t), yOf(edc[b])};
        if (!started) { edcPath.startNewSubPath(p); started = true; } else edcPath.lineTo(p);
        if (edc[b] < kFloorDb) break;
    }
    g.setColour(colours::edc);
    g.strokePath(edcPath, juce::PathStrokeType(2.0f));

    // Key numbers, computed from the simulated IR.
    const auto& d1k = snapshot->decay[4];
    g.setColour(colours::text);
    g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
    g.drawText("T30 (1 kHz) = " + num(d1k.t30S, 2) + " s    EDT (1 kHz) = " + num(d1k.edtS, 2) + " s",
               plot.toNearestInt().reduced(8, 6).removeFromTop(16), juce::Justification::centredRight);
}

void ResponseView::drawBands(juce::Graphics& g, juce::Rectangle<int> r) const {
    g.setColour(colours::background);
    g.fillRoundedRectangle(r.toFloat(), 4.0f);
    r.reduce(8, 4);
    g.setColour(colours::textDim);
    g.setFont(juce::FontOptions(11.0f));
    g.drawFittedText(tr("resp.bands"), r.removeFromTop(16), juce::Justification::centredLeft, 1);
    const int cols[] = {90, 60, 60, 60};
    auto row = [&](juce::Rectangle<int> line, const juce::String (&cells)[4], juce::Colour c) {
        g.setColour(c);
        for (int i = 0; i < 4; ++i)
            g.drawText(cells[i], line.removeFromLeft(cols[i]), i == 0 ? juce::Justification::centredLeft : juce::Justification::centredRight);
    };
    const int rowH = juce::jmax(11, (r.getHeight() - 14) / static_cast<int>(space::kNumBands + 1));
    row(r.removeFromTop(rowH), {tr("resp.band"), "EDT [s]", "T20 [s]", "T30 [s]"}, colours::textDim);
    g.setFont(juce::FontOptions(juce::jmin(12.0f, static_cast<float>(rowH) - 1.0f)));
    for (std::size_t b = 0; b < space::kNumBands; ++b) {
        const auto& d = snapshot->decay[b];
        row(r.removeFromTop(rowH), {juce::String(space::kBandNames[b]), num(d.edtS, 2), num(d.t20S, 2), num(d.t30S, 2)}, colours::text);
    }
    if (snapshot->schroederHz > 0) {
        g.setColour(colours::textDim);
        g.setFont(juce::FontOptions(11.0f));
        g.drawText(trf("resp.schroeder", {num(snapshot->schroederHz, 0)}), r, juce::Justification::centredLeft);
    }
}

} // namespace spacereverb::ui
