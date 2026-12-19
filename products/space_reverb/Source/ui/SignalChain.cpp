#include "SignalChain.h"
#include "../SceneParameters.h"
#include "../eq/EqParameters.h"
#include "../wave/WaveParameters.h"
#include "Strings.h"
#include "Theme.h"

namespace spacereverb::ui {

using i18n::tr;

/** One module block: optional round on/off switch (attached to a bool parameter) and its name. */
class SignalChain::BlockButton : public juce::Component, public juce::SettableTooltipClient {
public:
    BlockButton(SpaceReverbProcessor& p, const juce::String& text, const juce::String& paramId) : name(text) {
        if (paramId.isNotEmpty())
            if (auto* prm = p.state.getParameter(paramId))
                attachment = std::make_unique<juce::ParameterAttachment>(*prm, [this](float v) { on = v > 0.5f; repaint(); });
        if (attachment) attachment->sendInitialUpdate();
    }
    std::function<void()> onClick;
    bool selected = false, creative = false;

    int preferredWidth() const {
        const juce::Font f(juce::FontOptions(12.0f, juce::Font::bold));
        return juce::roundToInt(juce::GlyphArrangement::getStringWidth(f, name) * 1.12f) + (attachment ? 62 : 32) + (creative ? 16 : 0);
    }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(0.5f);
        g.setColour(selected ? colours::accent.withAlpha(0.16f) : (isMouseOver() ? colours::panelRaised.brighter(0.05f) : colours::panelRaised));
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(selected ? colours::accent : colours::outline);
        g.drawRoundedRectangle(r, 6.0f, 1.0f);
        auto area = getLocalBounds().reduced(12, 0);
        if (attachment) {
            const auto sw = switchArea().toFloat();
            g.setColour(on ? colours::physical : colours::textDim.darker(0.3f));
            g.drawEllipse(sw.reduced(1.5f), 2.0f);
            if (on) {
                g.setColour(colours::physical.withAlpha(0.35f));
                g.fillEllipse(sw.reduced(4.0f));
            }
            area.removeFromLeft(sw.getWidth() + 8);
        }
        g.setColour(selected ? colours::text : (attachment && !on ? colours::textDim : colours::text.darker(0.2f)));
        g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        g.drawText(name, area, juce::Justification::centredLeft);
        if (creative) {
            g.setColour(colours::creative);
            const float cx = static_cast<float>(getWidth() - 14), cy = static_cast<float>(getHeight()) * 0.5f;
            juce::Path d;
            d.addQuadrilateral(cx, cy - 4.5f, cx + 4.5f, cy, cx, cy + 4.5f, cx - 4.5f, cy);
            g.fillPath(d);
        }
    }
    void mouseUp(const juce::MouseEvent& e) override {
        if (!e.mouseWasClicked()) return;
        if (attachment && switchArea().expanded(4).contains(e.getPosition())) {
            attachment->setValueAsCompleteGesture(on ? 0.0f : 1.0f);
            return;
        }
        if (onClick) onClick();
    }
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }

private:
    juce::Rectangle<int> switchArea() const { return {12, getHeight() / 2 - 8, 16, 16}; }
    juce::String name;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    bool on = false;
};

SignalChain::SignalChain(SpaceReverbProcessor& p) : processor(p) {
    const struct { const char* key; juce::String param; } defs[kNumBlocks] = {
        {"chain.inputEq", eq::id(eq::Target::Input, -1, "on")},
        {"chain.space", {}},
        {"chain.waves", wpid::enabled},
        {"chain.reverbEq", eq::id(eq::Target::Reverb, -1, "on")},
        {"chain.mix", {}},
    };
    for (int i = 0; i < kNumBlocks; ++i) {
        auto& b = blocks[static_cast<std::size_t>(i)];
        b = std::make_unique<BlockButton>(p, tr(defs[i].key), defs[i].param);
        b->setTooltip(tr((juce::String(defs[i].key) + ".tip").toRawUTF8()));
        b->onClick = [this, i] { setSelected(i); if (onSelect) onSelect(i); };
        addAndMakeVisible(*b);
    }
    status.setFont(juce::FontOptions(12.0f));
    status.setJustificationType(juce::Justification::centredRight);
    status.setColour(juce::Label::textColourId, colours::textDim);
    status.setMinimumHorizontalScale(0.8f);
    addAndMakeVisible(status);
    setSelected(Space);
}

SignalChain::~SignalChain() = default;

void SignalChain::setSelected(int block) {
    selected = juce::jlimit(0, kNumBlocks - 1, block);
    for (int i = 0; i < kNumBlocks; ++i) {
        auto& b = *blocks[static_cast<std::size_t>(i)];
        b.selected = i == selected;
        b.repaint();
    }
}

void SignalChain::refresh() {
    const bool creative = isCreativeMode(processor.state);
    auto& space = *blocks[Space];
    if (space.creative != creative) {
        space.creative = creative;
        resized();
        space.repaint();
    }
}

void SignalChain::paint(juce::Graphics& g) {
    g.fillAll(colours::background.brighter(0.02f));
    g.setColour(colours::outline);
    g.drawHorizontalLine(getHeight() - 1, 0.0f, static_cast<float>(getWidth()));
    // Arrows between the blocks: the direction the sound goes.
    g.setColour(colours::textDim.darker(0.4f));
    for (int i = 0; i + 1 < kNumBlocks; ++i) {
        const auto a = blocks[static_cast<std::size_t>(i)]->getBounds(), b = blocks[static_cast<std::size_t>(i + 1)]->getBounds();
        const float y = static_cast<float>(a.getCentreY()), x0 = static_cast<float>(a.getRight() + 5), x1 = static_cast<float>(b.getX() - 5);
        g.drawArrow({x0, y, x1, y}, 1.2f, 6.0f, 6.0f);
    }
}

void SignalChain::resized() {
    auto r = getLocalBounds().reduced(12, 6);
    for (auto& b : blocks) {
        b->setBounds(r.removeFromLeft(b->preferredWidth()));
        r.removeFromLeft(24);
    }
    status.setBounds(r.withTrimmedLeft(8));
}

} // namespace spacereverb::ui
