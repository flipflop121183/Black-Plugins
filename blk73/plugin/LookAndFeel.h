#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace blk73::ui {

namespace colours {
inline const juce::Colour panel     { 0xff111214 };
inline const juce::Colour panelEdge { 0xff26282c };
inline const juce::Colour section   { 0xff17181b };
inline const juce::Colour text      { 0xffd8d6d0 };
inline const juce::Colour dimText   { 0xff8a8a88 };
inline const juce::Colour accent    { 0xffd23c2c }; // signal red
inline const juce::Colour steel     { 0xff5d6066 };
inline const juce::Colour curve     { 0xffe8a33c };
} // namespace colours

// Knob flavours, set with slider.getProperties().set("style", ...).
inline constexpr const char* kStyleRed   = "red";
inline constexpr const char* kStyleSmall = "small";

class LookAndFeel final : public juce::LookAndFeel_V4 {
public:
    LookAndFeel();

    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos,
                          float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawComboBox(juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
};

} // namespace blk73::ui
