#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace spacereverb::ui {

/** Dark, low-contrast palette: the room and the data are the brightest things on screen. */
namespace colours {
inline const juce::Colour background{0xff0e1014};
inline const juce::Colour panel{0xff161920};
inline const juce::Colour panelRaised{0xff1d212a};
inline const juce::Colour outline{0xff2a2f3a};
inline const juce::Colour text{0xffe6e8ec};
inline const juce::Colour textDim{0xff8a909c};
inline const juce::Colour accent{0xff6fb7ff};     // listener, selection
inline const juce::Colour source{0xffffa94d};     // sound source
inline const juce::Colour warning{0xffffb347};
inline const juce::Colour edc{0xffb48cff};
inline const juce::Colour ir{0xff6fb7ff};
/** Marks PHYSICAL parameters (follow from physics) and CREATIVE ones (deliberately break it). */
inline const juce::Colour physical{0xff5cc8a8};
inline const juce::Colour creative{0xffe86ad2};
/** Reflection paths coloured by order 1..3+. */
inline juce::Colour order(int n) {
    switch (n) {
        case 0: return juce::Colour(0xffffffff);
        case 1: return juce::Colour(0xffffd166);
        case 2: return juce::Colour(0xff06d6a0);
        default: return juce::Colour(0xff4ea8de);
    }
}
} // namespace colours

class SpaceLookAndFeel : public juce::LookAndFeel_V4 {
public:
    SpaceLookAndFeel();
    void drawLinearSlider(juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                          juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Font getTextButtonFont(juce::TextButton&, int h) override;
    juce::Label* createSliderTextBox(juce::Slider&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
};

} // namespace spacereverb::ui
