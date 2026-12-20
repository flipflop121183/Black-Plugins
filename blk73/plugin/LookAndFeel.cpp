#include "LookAndFeel.h"

namespace blk73::ui {
using namespace juce;

LookAndFeel::LookAndFeel()
{
    setColour(ComboBox::backgroundColourId, colours::section);
    setColour(ComboBox::textColourId, colours::text);
    setColour(ComboBox::outlineColourId, colours::panelEdge);
    setColour(ComboBox::arrowColourId, colours::dimText);
    setColour(PopupMenu::backgroundColourId, colours::panel);
    setColour(PopupMenu::textColourId, colours::text);
    setColour(PopupMenu::highlightedBackgroundColourId, colours::accent);
    setColour(Slider::textBoxTextColourId, colours::text);
}

void LookAndFeel::drawRotarySlider(Graphics& g, int x, int y, int w, int h, float pos,
                                   float startAngle, float endAngle, Slider& s)
{
    const auto style = s.getProperties()["style"].toString();
    const bool red = style == kStyleRed;
    const auto area = Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(2.0f);
    const float size = jmin(area.getWidth(), area.getHeight());
    const auto c = area.getCentre();
    const float rOuter = size * 0.5f;
    const float rKnob = rOuter * 0.72f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    // Scale: one tick per step for stepped controls, 11 ticks otherwise.
    const double interval = s.getInterval();
    const double range = s.getMaximum() - s.getMinimum();
    const bool stepped = interval >= 1.0 && range / interval <= 16.0;
    const int ticks = stepped ? (int) std::lround(range / interval) + 1 : 11;
    for (int i = 0; i < ticks; ++i) {
        const float a = startAngle + (float) i / (float) (ticks - 1) * (endAngle - startAngle);
        const float r1 = rOuter * 0.82f, r2 = rOuter * (stepped ? 0.97f : 0.92f);
        const Point<float> p1 = c.getPointOnCircumference(r1, a), p2 = c.getPointOnCircumference(r2, a);
        g.setColour(colours::dimText.withAlpha(stepped ? 0.9f : 0.6f));
        g.drawLine({ p1, p2 }, stepped ? 1.6f : 1.0f);
    }

    // Value arc for bipolar controls (centre detent), making the setting readable at a glance.
    if (!stepped && s.getMinimum() < 0.0 && s.getMaximum() > 0.0) {
        const float zeroPos = (float) s.valueToProportionOfLength(0.0);
        const float a0 = startAngle + zeroPos * (endAngle - startAngle);
        Path arc;
        arc.addCentredArc(c.x, c.y, rOuter * 0.78f, rOuter * 0.78f, 0.0f, jmin(a0, angle), jmax(a0, angle), true);
        g.setColour(colours::accent.withAlpha(0.85f));
        g.strokePath(arc, PathStrokeType(2.0f));
    }

    // Knob body: skirt, cap with soft light from top-left.
    const auto body = Rectangle<float>(rKnob * 2, rKnob * 2).withCentre(c);
    g.setColour(Colours::black.withAlpha(0.55f));
    g.fillEllipse(body.translated(0, rKnob * 0.08f).expanded(1.5f));
    const Colour base = red ? colours::accent : colours::steel;
    g.setGradientFill(ColourGradient(base.brighter(0.35f), body.getX(), body.getY(),
                                     base.darker(0.7f), body.getRight(), body.getBottom(), false));
    g.fillEllipse(body);
    const auto cap = body.reduced(rKnob * 0.18f);
    g.setGradientFill(ColourGradient(base.brighter(0.15f), cap.getX(), cap.getY(),
                                     base.darker(0.35f), cap.getRight(), cap.getBottom(), false));
    g.fillEllipse(cap);
    g.setColour(Colours::black.withAlpha(0.4f));
    g.drawEllipse(body, 1.0f);

    // Pointer.
    const auto tip = c.getPointOnCircumference(rKnob * 0.92f, angle);
    const auto tail = c.getPointOnCircumference(rKnob * 0.35f, angle);
    g.setColour(red ? Colours::white : colours::text);
    g.drawLine({ tail, tip }, jmax(2.0f, rKnob * 0.09f));

    if (s.isMouseOverOrDragging()) {
        g.setColour(Colours::white.withAlpha(0.06f));
        g.fillEllipse(body);
    }
}

void LookAndFeel::drawToggleButton(Graphics& g, ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced(1.0f);
    const bool on = b.getToggleState();
    g.setColour(colours::section);
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(on ? colours::accent : colours::panelEdge.brighter(highlighted ? 0.3f : 0.0f));
    g.drawRoundedRectangle(r, 4.0f, 1.2f);

    // Lamp.
    const float d = r.getHeight() * 0.32f;
    const auto lamp = Rectangle<float>(d, d).withCentre({ r.getX() + r.getHeight() * 0.5f, r.getCentreY() });
    if (on) {
        g.setColour(colours::accent.withAlpha(0.35f));
        g.fillEllipse(lamp.expanded(d * 0.5f));
    }
    g.setColour(on ? colours::accent.brighter(0.3f) : Colour(0xff2c2d30));
    g.fillEllipse(lamp);

    g.setColour(on ? colours::text : colours::dimText);
    g.setFont(FontOptions(r.getHeight() * 0.42f, Font::bold));
    g.drawText(b.getButtonText(), r.withTrimmedLeft(r.getHeight() * 0.9f), Justification::centredLeft);
}

void LookAndFeel::drawComboBox(Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    const auto r = Rectangle<float>(0, 0, (float) w, (float) h).reduced(1.0f);
    g.setColour(colours::section);
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(colours::panelEdge);
    g.drawRoundedRectangle(r, 4.0f, 1.2f);
    Path arrow;
    const float ax = r.getRight() - r.getHeight() * 0.55f, ay = r.getCentreY();
    const float s = r.getHeight() * 0.13f;
    arrow.addTriangle(ax - s, ay - s * 0.6f, ax + s, ay - s * 0.6f, ax, ay + s * 0.8f);
    g.setColour(colours::dimText);
    g.fillPath(arrow);
}

Font LookAndFeel::getComboBoxFont(ComboBox& c)
{
    return FontOptions((float) c.getHeight() * 0.45f, Font::bold);
}

void LookAndFeel::positionComboBoxText(ComboBox& c, Label& l)
{
    l.setBounds(c.getLocalBounds().withTrimmedRight(c.getHeight()).reduced(4, 1));
    l.setFont(getComboBoxFont(c));
    l.setJustificationType(Justification::centred);
}

} // namespace blk73::ui
