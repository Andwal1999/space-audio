#include "WaveView.h"
#include "Strings.h"
#include "Theme.h"
#include "../wave/WaveParameters.h"
#include <cmath>

namespace spacereverb::ui {

using namespace space::modulation;
using i18n::tr;

juce::Colour waveSourceColour(int index) {
    switch (index) {
        case 0: return juce::Colour(0xffffa94d);
        case 1: return juce::Colour(0xff5cc8a8);
        case 2: return juce::Colour(0xffe86ad2);
        default: return juce::Colour(0xffb48cff);
    }
}

WaveView::WaveView() { setRepaintsOnMouseActivity(false); }

void WaveView::setState(const WaveState& s, bool generatorOn, const std::array<bool, 4>& srcOn) {
    state = s;
    on = generatorOn;
    sourceOn = srcOn;
    renderSurface();
    repaint();
}

juce::Rectangle<float> WaveView::basinArea() const {
    auto r = getLocalBounds().toFloat().reduced(14.0f);
    r.removeFromTop(22.0f);
    const float side = juce::jmin(r.getWidth(), r.getHeight());
    return r.withSizeKeepingCentre(side, side);
}

juce::Point<float> WaveView::toScreen(float x, float y) const {
    const auto a = basinArea();
    return {a.getX() + (x + 1.0f) * 0.5f * a.getWidth(), a.getY() + (1.0f - (y + 1.0f) * 0.5f) * a.getHeight()};
}

juce::Point<float> WaveView::toBasin(juce::Point<float> p) const {
    const auto a = basinArea();
    return {juce::jlimit(-1.0f, 1.0f, (p.x - a.getX()) / a.getWidth() * 2.0f - 1.0f),
            juce::jlimit(-1.0f, 1.0f, 1.0f - (p.y - a.getY()) / a.getHeight() * 2.0f)};
}

void WaveView::resized() { renderSurface(); }

void WaveView::renderSurface() {
    const auto a = basinArea();
    const int n = juce::jlimit(48, 180, static_cast<int>(a.getWidth() / 3.0f));
    if (!surface.isValid() || surface.getWidth() != n) surface = juce::Image(juce::Image::RGB, n, n, false);
    heights.resize(static_cast<std::size_t>(n * n));
    for (int j = 0; j < n; ++j) {
        const float y = 1.0f - 2.0f * (static_cast<float>(j) + 0.5f) / static_cast<float>(n);
        for (int i = 0; i < n; ++i) {
            const float x = 2.0f * (static_cast<float>(i) + 0.5f) / static_cast<float>(n) - 1.0f;
            heights[static_cast<std::size_t>(j * n + i)] = evaluateField(state, x, y);
        }
    }
    // Shaded water: colour by height, light from the upper left, specular glints on the slopes.
    const float lx = -0.45f, ly = -0.55f, lz = 0.70f;
    const float hx0 = lx, hy0 = ly, hz0 = lz + 1.0f;
    const float hn = std::sqrt(hx0 * hx0 + hy0 * hy0 + hz0 * hz0);
    const float hx = hx0 / hn, hy = hy0 / hn, hz = hz0 / hn;
    const float slope = 0.35f * static_cast<float>(n);
    const float dim = on ? 1.0f : 0.55f;
    juce::Image::BitmapData bd(surface, juce::Image::BitmapData::writeOnly);
    auto h = [&](int i, int j) { return heights[static_cast<std::size_t>(juce::jlimit(0, n - 1, j) * n + juce::jlimit(0, n - 1, i))]; };
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i) {
            const float v = h(i, j);
            const float gx = (h(i + 1, j) - h(i - 1, j)) * 0.5f * slope / static_cast<float>(n) * 6.0f;
            const float gy = (h(i, j + 1) - h(i, j - 1)) * 0.5f * slope / static_cast<float>(n) * 6.0f;
            const float inv = 1.0f / std::sqrt(gx * gx + gy * gy + 1.0f);
            const float nx = -gx * inv, ny = -gy * inv, nz = inv;
            const float diffuse = juce::jmax(0.0f, nx * lx + ny * ly + nz * lz);
            const float spec = std::pow(juce::jmax(0.0f, nx * hx + ny * hy + nz * hz), 40.0f);
            const float t = juce::jlimit(0.0f, 1.0f, 0.5f + 0.5f * v);
            // deep blue -> sea -> bright crest
            float r, g, b;
            if (t < 0.5f) {
                const float u = t * 2.0f;
                r = 6.0f + u * (18.0f - 6.0f); g = 18.0f + u * (78.0f - 18.0f); b = 36.0f + u * (132.0f - 36.0f);
            } else {
                const float u = (t - 0.5f) * 2.0f;
                r = 18.0f + u * (111.0f - 18.0f); g = 78.0f + u * (210.0f - 78.0f); b = 132.0f + u * (255.0f - 132.0f);
            }
            const float shade = (0.55f + 0.6f * diffuse) * dim;
            const float glint = spec * 170.0f * dim;
            auto c8 = [](float x) { return static_cast<juce::uint8>(juce::jlimit(0.0f, 255.0f, x)); };
            bd.setPixelColour(i, j, juce::Colour(c8(r * shade + glint), c8(g * shade + glint), c8(b * shade + glint)));
        }
}

void WaveView::paint(juce::Graphics& g) {
    g.fillAll(colours::background);
    auto head = getLocalBounds().reduced(14, 8).removeFromTop(20);
    g.setColour(colours::text);
    g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    g.drawText(tr("wave.view.title"), head, juce::Justification::centredLeft);
    g.setColour(colours::textDim);
    g.setFont(juce::FontOptions(11.5f));
    g.drawText(tr("wave.view.hint"), head, juce::Justification::centredRight);

    const auto a = basinArea();
    {
        juce::Graphics::ScopedSaveState save(g);
        juce::Path clip;
        clip.addRoundedRectangle(a, 8.0f);
        g.reduceClipRegion(clip);
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        if (surface.isValid()) g.drawImage(surface, a, juce::RectanglePlacement::stretchToFit);
    }
    g.setColour(colours::outline.brighter(0.2f));
    g.drawRoundedRectangle(a, 8.0f, 1.5f);

    // Sources.
    for (int i = 0; i < kMaxWaveSources; ++i) {
        const auto& s = state.sources[static_cast<std::size_t>(i)];
        const auto p = toScreen(s.x, s.y);
        const auto c = waveSourceColour(i);
        const bool enabled = sourceOn[static_cast<std::size_t>(i)];
        const float rad = i == selected ? 11.0f : 9.0f;
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillEllipse(p.x - rad - 2.0f, p.y - rad - 2.0f, 2.0f * rad + 4.0f, 2.0f * rad + 4.0f);
        if (enabled) {
            g.setColour(c);
            g.fillEllipse(p.x - rad, p.y - rad, 2.0f * rad, 2.0f * rad);
        } else {
            g.setColour(c.withAlpha(0.6f));
            g.drawEllipse(p.x - rad, p.y - rad, 2.0f * rad, 2.0f * rad, 1.5f);
        }
        if (i == selected || i == hover) {
            g.setColour(juce::Colours::white.withAlpha(0.85f));
            g.drawEllipse(p.x - rad - 3.0f, p.y - rad - 3.0f, 2.0f * rad + 6.0f, 2.0f * rad + 6.0f, 1.2f);
        }
        g.setColour(enabled ? juce::Colours::black : c);
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        g.drawText(juce::String(i + 1), juce::Rectangle<float>(p.x - rad, p.y - rad, 2.0f * rad, 2.0f * rad), juce::Justification::centred);
        if (i == selected || i == hover) {
            g.setColour(juce::Colours::white.withAlpha(0.9f));
            g.setFont(juce::FontOptions(11.0f));
            g.drawText(waveTypeNames()[s.type], juce::Rectangle<float>(p.x - 70.0f, p.y + rad + 3.0f, 140.0f, 14.0f), juce::Justification::centred);
        }
    }

    // Probe: where the reverb reads the surface.
    {
        const auto p = toScreen(state.probeX, state.probeY);
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.drawEllipse(p.x - 12.0f, p.y - 12.0f, 24.0f, 24.0f, 4.0f);
        g.setColour(dragging == 4 || hover == 4 ? colours::accent : juce::Colours::white);
        g.drawEllipse(p.x - 12.0f, p.y - 12.0f, 24.0f, 24.0f, 2.0f);
        g.drawLine(p.x - 18.0f, p.y, p.x - 6.0f, p.y, 1.5f);
        g.drawLine(p.x + 6.0f, p.y, p.x + 18.0f, p.y, 1.5f);
        g.drawLine(p.x, p.y - 18.0f, p.x, p.y - 6.0f, 1.5f);
        g.drawLine(p.x, p.y + 6.0f, p.x, p.y + 18.0f, 1.5f);
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        const auto label = tr("wave.probe") + "  " + i18n::number(state.output, 2);
        g.drawText(label, juce::Rectangle<float>(p.x + 16.0f, p.y - 24.0f, 150.0f, 14.0f), juce::Justification::centredLeft);
    }

    if (!on) {
        g.setColour(colours::background.withAlpha(0.75f));
        const auto box = juce::Rectangle<float>(juce::jmin(a.getWidth() - 20.0f, 420.0f), 50.0f).withCentre({a.getCentreX(), a.getBottom() - 40.0f});
        g.fillRoundedRectangle(box, 6.0f);
        g.setColour(colours::warning);
        g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
        g.drawFittedText(tr("wave.view.off"), box.reduced(10.0f).toNearestInt(), juce::Justification::centred, 2);
    }
}

int WaveView::hitTest(juce::Point<float> p) const {
    const auto probe = toScreen(state.probeX, state.probeY);
    if (p.getDistanceFrom(probe) < 16.0f) return 4;
    int best = -1;
    float bestD = 16.0f;
    for (int i = 0; i < kMaxWaveSources; ++i) {
        const auto& s = state.sources[static_cast<std::size_t>(i)];
        const float d = p.getDistanceFrom(toScreen(s.x, s.y));
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

void WaveView::mouseDown(const juce::MouseEvent& e) {
    dragging = hitTest(e.position);
    if (dragging < 0) return;
    if (dragging < 4 && onSelect) onSelect(dragging);
    if (onDragStart) onDragStart(dragging);
}

void WaveView::mouseDrag(const juce::MouseEvent& e) {
    if (dragging < 0 || !onMove) return;
    const auto b = toBasin(e.position);
    onMove(dragging, b.x, b.y);
}

void WaveView::mouseUp(const juce::MouseEvent&) {
    if (dragging >= 0 && onDragEnd) onDragEnd(dragging);
    dragging = -1;
}

void WaveView::mouseMove(const juce::MouseEvent& e) {
    const int h = hitTest(e.position);
    if (h != hover) {
        hover = h;
        setMouseCursor(h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

// ---------------------------------------------------------------- scope

void WaveScope::push(const std::vector<float>& values, double stepRate) {
    if (stepRate <= 0.0) return;
    const double perPoint = stepRate / 150.0;   // 150 display points per second
    for (float v : values) {
        decimMin = juce::jmin(decimMin, v);
        decimMax = juce::jmax(decimMax, v);
        decimAcc += 1.0;
        if (decimAcc >= perPoint) {
            decimAcc -= perPoint;
            ranges.emplace_back(decimMin, decimMax);
            decimMin = 1e9f;
            decimMax = -1e9f;
        }
    }
    const std::size_t keep = 150 * 4;   // 4 s
    if (ranges.size() > keep) ranges.erase(ranges.begin(), ranges.begin() + static_cast<std::ptrdiff_t>(ranges.size() - keep));
    repaint();
}

void WaveScope::setReadout(const ModulationReadout& r, const ModulationDepths& d, bool isOn) {
    readout = r;
    depths = d;
    on = isOn;
    repaint();
}

void WaveScope::paint(juce::Graphics& g) {
    g.fillAll(colours::panel);
    g.setColour(colours::outline);
    g.drawHorizontalLine(0, 0.0f, static_cast<float>(getWidth()));
    auto r = getLocalBounds().reduced(14, 8);
    g.setColour(colours::text);
    g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
    g.drawText(tr("wave.scope.title"), r.removeFromTop(18), juce::Justification::centredLeft);

    auto meters = r.removeFromRight(juce::jmin(360, r.getWidth() / 2));
    r.removeFromRight(12);
    // Signal over the last 4 s (right edge = now).
    const auto plot = r.toFloat();
    g.setColour(colours::background);
    g.fillRoundedRectangle(plot, 4.0f);
    g.setColour(colours::outline);
    g.drawHorizontalLine(static_cast<int>(plot.getCentreY()), plot.getX(), plot.getRight());
    g.setColour(colours::textDim);
    g.setFont(juce::FontOptions(10.5f));
    g.drawText("+1", plot.withHeight(12.0f).translated(3.0f, 1.0f), juce::Justification::topLeft);
    g.drawText(juce::String::fromUTF8("−1"), plot.withTop(plot.getBottom() - 13.0f).translated(3.0f, 0.0f), juce::Justification::bottomLeft);
    g.drawText("4 s", plot.withHeight(12.0f).translated(-3.0f, 1.0f), juce::Justification::topRight);
    if (!ranges.empty()) {
        const float w = plot.getWidth(), step = w / 600.0f;
        const float x0 = plot.getRight() - static_cast<float>(ranges.size()) * step;
        auto yOf = [&](float v) { return plot.getCentreY() - juce::jlimit(-1.0f, 1.0f, v) * (plot.getHeight() * 0.5f - 3.0f); };
        g.setColour(colours::accent.withAlpha(on ? 0.9f : 0.35f));
        for (std::size_t i = 0; i < ranges.size(); ++i) {
            const float x = x0 + static_cast<float>(i) * step;
            const float y1 = yOf(ranges[i].second), y2 = yOf(ranges[i].first);
            g.fillRect(x, y1, juce::jmax(1.0f, step), juce::jmax(1.2f, y2 - y1));
        }
    }

    // Present value of each modulated parameter.
    struct M { const char* key; float value, depth, lo, hi; juce::String text; };
    const M rows[] = {
        {"wave.meter.wet", readout.wetDb, depths.wetDb, -24.0f, 24.0f, i18n::number(readout.wetDb, 1) + " dB"},
        {"wave.meter.brightness", readout.brightnessDb, depths.brightnessDb, -12.0f, 12.0f, i18n::number(readout.brightnessDb, 1) + " dB"},
        {"wave.meter.width", (readout.width - 1.0f) * 100.0f, depths.width, -100.0f, 100.0f, juce::String(juce::roundToInt(readout.width * 100.0f)) + " %"},
        {"wave.meter.pan", readout.pan * 100.0f, depths.pan, -100.0f, 100.0f, juce::String(juce::roundToInt(readout.pan * 100.0f)) + " %"},
        {"wave.meter.delay", readout.delayMs, depths.delayMs, 0.0f, 50.0f, i18n::number(readout.delayMs, 1) + " ms"},
    };
    const int rowH = juce::jmax(14, meters.getHeight() / 5);
    for (const auto& m : rows) {
        auto line = meters.removeFromTop(rowH);
        const bool used = std::fabs(m.depth) > 1e-4f;
        g.setColour(used ? colours::text : colours::textDim.withAlpha(0.6f));
        g.setFont(juce::FontOptions(11.5f));
        g.drawText(tr(m.key), line.removeFromLeft(120), juce::Justification::centredLeft);
        g.drawText(m.text, line.removeFromRight(64), juce::Justification::centredRight);
        const auto bar = line.reduced(6, juce::jmax(2, (rowH - 6) / 2)).toFloat();
        g.setColour(colours::outline);
        g.fillRoundedRectangle(bar, 2.0f);
        const float zero = m.lo < 0.0f ? bar.getCentreX() : bar.getX();
        const float pos = bar.getX() + (juce::jlimit(m.lo, m.hi, m.value) - m.lo) / (m.hi - m.lo) * bar.getWidth();
        g.setColour(used ? colours::accent : colours::textDim.withAlpha(0.4f));
        g.fillRect(juce::Rectangle<float>(juce::jmin(zero, pos), bar.getY(), std::fabs(pos - zero) + 1.0f, bar.getHeight()));
    }
}

} // namespace spacereverb::ui
