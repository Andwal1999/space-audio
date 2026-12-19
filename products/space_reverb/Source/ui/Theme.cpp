#include "Theme.h"

namespace spacereverb::ui {

SpaceLookAndFeel::SpaceLookAndFeel() {
    using namespace colours;
    setColourScheme({background, panel, panelRaised, outline, text, accent, juce::Colours::black, panelRaised, text});
    setColour(juce::Slider::trackColourId, accent);
    setColour(juce::Slider::backgroundColourId, outline);
    setColour(juce::Slider::thumbColourId, text);
    setColour(juce::Slider::textBoxTextColourId, text);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::ComboBox::backgroundColourId, panelRaised);
    setColour(juce::ComboBox::outlineColourId, outline);
    setColour(juce::ComboBox::textColourId, text);
    setColour(juce::ComboBox::arrowColourId, textDim);
    setColour(juce::PopupMenu::backgroundColourId, panelRaised);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha(0.3f));
    setColour(juce::TextButton::buttonColourId, panelRaised);
    setColour(juce::TextButton::buttonOnColourId, accent.withAlpha(0.25f));
    setColour(juce::TextButton::textColourOffId, textDim);
    setColour(juce::TextButton::textColourOnId, text);
    setColour(juce::Label::textColourId, text);
    setColour(juce::TooltipWindow::backgroundColourId, panelRaised);
    setColour(juce::TooltipWindow::textColourId, text);
    setColour(juce::TooltipWindow::outlineColourId, outline);
    setColour(juce::ScrollBar::thumbColourId, outline);
}

void SpaceLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                        juce::Slider::SliderStyle style, juce::Slider& s) {
    if (style != juce::Slider::LinearHorizontal) {
        LookAndFeel_V4::drawLinearSlider(g, x, y, w, h, pos, 0, 0, style, s);
        return;
    }
    const float cy = static_cast<float>(y) + static_cast<float>(h) * 0.5f;
    const auto track = juce::Rectangle<float>(static_cast<float>(x), cy - 1.5f, static_cast<float>(w), 3.0f);
    g.setColour(s.findColour(juce::Slider::backgroundColourId));
    g.fillRoundedRectangle(track, 1.5f);
    g.setColour(s.findColour(juce::Slider::trackColourId).withAlpha(s.isEnabled() ? 1.0f : 0.4f));
    g.fillRoundedRectangle(track.withRight(pos), 1.5f);
    g.setColour(s.findColour(juce::Slider::thumbColourId));
    g.fillEllipse(pos - 6.0f, cy - 6.0f, 12.0f, 12.0f);
}

void SpaceLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& bg, bool over, bool down) {
    auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    auto c = b.getToggleState() ? findColour(juce::TextButton::buttonOnColourId) : bg;
    if (over || down) c = c.brighter(0.08f);
    g.setColour(c);
    g.fillRoundedRectangle(r, 4.0f);
    if (b.getToggleState()) {
        g.setColour(colours::accent);
        g.drawRoundedRectangle(r, 4.0f, 1.0f);
    }
}

juce::Font SpaceLookAndFeel::getTextButtonFont(juce::TextButton&, int h) {
    return juce::Font(juce::FontOptions(juce::jmin(13.0f, static_cast<float>(h) * 0.55f), juce::Font::bold));
}

juce::Font SpaceLookAndFeel::getComboBoxFont(juce::ComboBox& box) {
    return juce::Font(juce::FontOptions(juce::jmin(13.5f, static_cast<float>(box.getHeight()) * 0.6f)));
}

juce::Font SpaceLookAndFeel::getPopupMenuFont() { return juce::Font(juce::FontOptions(14.0f)); }

juce::Label* SpaceLookAndFeel::createSliderTextBox(juce::Slider& s) {
    auto* l = LookAndFeel_V4::createSliderTextBox(s);
    if (s.isBar()) {  // value written on the bar itself (equalizer bands): no box around it
        l->setJustificationType(juce::Justification::centred);
        l->setFont(juce::FontOptions(12.0f));
        l->setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
        l->setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        return l;
    }
    l->setJustificationType(juce::Justification::centredRight);
    l->setFont(juce::FontOptions(13.0f));
    l->setColour(juce::Label::outlineColourId, colours::outline);
    l->setColour(juce::Label::backgroundColourId, colours::background);
    return l;
}

} // namespace spacereverb::ui
