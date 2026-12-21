#pragma once
// Silk-screen printing: flat ink on the faceplate, the way real panels are lettered.
#include <juce_gui_basics/juce_gui_basics.h>

namespace blk73::ui::silk {

inline const juce::Colour ink { 0xffdcd6c8 };   // off-white panel ink
inline const juce::Colour dimInk { 0xff9a958a };
inline const juce::Colour red { 0xffc8372a };

inline juce::Font font(float size, bool bold = true)
{
    return juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain))
        .withHorizontalScale(0.94f)
        .withExtraKerningFactor(0.06f);
}

inline void text(juce::Graphics& g, const juce::String& s, juce::Point<float> centre, float size,
                 juce::Colour c = ink, bool bold = true)
{
    g.setColour(c);
    g.setFont(font(size, bold));
    const float w = 200.0f;
    g.drawText(s, juce::Rectangle<float>(centre.x - w * 0.5f, centre.y - size, w, size * 2.0f),
               juce::Justification::centred, false);
}

// A scale around a knob: one tick and legend per position, at the strip's angles
// (radians clockwise from 12 o'clock).
inline void scale(juce::Graphics& g, juce::Point<float> c, float tickR0, float tickR1, float labelR,
                  const juce::Array<float>& angles, const juce::StringArray& labels, float size,
                  juce::Colour col = ink)
{
    for (int i = 0; i < angles.size(); ++i) {
        const float a = angles[i];
        g.setColour(col);
        g.drawLine({ c.getPointOnCircumference(tickR0, a), c.getPointOnCircumference(tickR1, a) }, 1.4f);
        if (i < labels.size() && labels[i].isNotEmpty())
            text(g, labels[i], c.getPointOnCircumference(labelR, a), size, col);
    }
}

} // namespace blk73::ui::silk
