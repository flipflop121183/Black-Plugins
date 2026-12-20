#include "PluginEditor.h"

using namespace juce;
namespace col = blk73::ui::colours;

// ── Knob ─────────────────────────────────────────────────────────────────────
blk73::ui::Knob::Knob(AudioProcessorValueTreeState& state, const char* paramId, String t, const char* style)
    : title(std::move(t)), param(state.getParameter(paramId))
{
    slider.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters(MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity(220);
    slider.getProperties().set("style", style);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible(slider);
    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(state, paramId, slider);
    slider.setDoubleClickReturnValue(true, state.getParameter(paramId)->convertFrom0to1(
                                               state.getParameter(paramId)->getDefaultValue()));
}

void blk73::ui::Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop(16);
    r.removeFromBottom(16);
    slider.setBounds(r);
}

void blk73::ui::Knob::paint(Graphics& g)
{
    g.setColour(col::dimText);
    g.setFont(FontOptions(11.0f, Font::bold));
    g.drawText(title.toUpperCase(), getLocalBounds().removeFromTop(16), Justification::centred);
    // Value with units; bipolar dB controls show their sign.
    String v = slider.getTextFromValue(slider.getValue());
    if (auto* prm = dynamic_cast<AudioParameterFloat*>(param)) {
        const float val = prm->get();
        v = (prm->getNormalisableRange().start < 0.0f && val > 0.05f ? "+" : "") + String(val, 1);
        if (prm->getLabel().isNotEmpty()) v << " " << prm->getLabel();
    }
    g.setColour(col::text);
    g.setFont(FontOptions(12.0f));
    g.drawText(v, getLocalBounds().removeFromBottom(16), Justification::centred);
}

// ── Curve ────────────────────────────────────────────────────────────────────
blk73::ui::CurveView::CurveView(Blk73Processor& p) : proc(p) { startTimerHz(30); }

void blk73::ui::CurveView::timerCallback()
{
    Array<float> now;
    for (auto* prm : proc.getParameters()) now.add(prm->getValue());
    if (now != snapshot) { snapshot = now; repaint(); }
}

void blk73::ui::CurveView::paint(Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour(Colour(0xff0b0b0d));
    g.fillRoundedRectangle(r, 6.0f);

    const float lo = std::log(20.0f), hi = std::log(20000.0f), range = 20.0f;
    const auto xFor = [&](float hz) { return r.getX() + (std::log(hz) - lo) / (hi - lo) * r.getWidth(); };
    const auto yFor = [&](float db) { return r.getCentreY() - db / range * r.getHeight() * 0.5f; };

    g.setFont(FontOptions(9.5f));
    for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f }) {
        g.setColour(Colours::white.withAlpha(0.06f));
        g.drawVerticalLine((int) xFor(hz), r.getY(), r.getBottom());
        g.setColour(col::dimText.withAlpha(0.6f));
        g.drawText(hz >= 1000 ? String(hz / 1000.0f, 0) + "k" : String((int) hz), (int) xFor(hz) + 3,
                   (int) r.getBottom() - 13, 30, 12, Justification::left);
    }
    for (float db : { -12.0f, 12.0f }) {
        g.setColour(Colours::white.withAlpha(0.05f));
        g.drawHorizontalLine((int) yFor(db), r.getX(), r.getRight());
    }
    g.setColour(Colours::white.withAlpha(0.12f));
    g.drawHorizontalLine((int) yFor(0), r.getX(), r.getRight());

    Path curvePath;
    const auto eq = proc.currentEq(192000.0); // one EQ per repaint, not one per pixel
    const int n = jmax(2, (int) r.getWidth());
    for (int i = 0; i < n; ++i) {
        const float hz = std::exp(lo + (hi - lo) * (float) i / (float) (n - 1));
        const float db = jlimit(-range, range, (float) eq.magnitudeDb(hz));
        const Point<float> pt { r.getX() + (float) i, yFor(db) };
        if (i == 0) curvePath.startNewSubPath(pt); else curvePath.lineTo(pt);
    }
    Path fill(curvePath);
    fill.lineTo(r.getRight(), yFor(0));
    fill.lineTo(r.getX(), yFor(0));
    fill.closeSubPath();
    g.setColour(col::curve.withAlpha(0.10f));
    g.fillPath(fill);
    g.setColour(col::curve);
    g.strokePath(curvePath, PathStrokeType(2.0f, PathStrokeType::curved));
}

// ── Editor ───────────────────────────────────────────────────────────────────
Blk73Editor::Blk73Editor(Blk73Processor& p)
    : AudioProcessorEditor(p), proc(p),
      gain(p.apvts, blk73::ids::gain, "Gain", blk73::ui::kStyleRed),
      hpf(p.apvts, blk73::ids::hpf, "High Pass"),
      lowFreq(p.apvts, blk73::ids::lowFreq, "Low Freq"),
      lowGain(p.apvts, blk73::ids::lowGain, "Low"),
      midFreq(p.apvts, blk73::ids::midFreq, "Mid Freq"),
      midGain(p.apvts, blk73::ids::midGain, "Mid"),
      highGain(p.apvts, blk73::ids::highGain, "High 12k"),
      output(p.apvts, blk73::ids::output, "Output"),
      mix(p.apvts, blk73::ids::mix, "Mix"),
      curve(p)
{
    setLookAndFeel(&lnf);
    addAndMakeVisible(content);
    for (auto* k : { &gain, &hpf, &lowFreq, &lowGain, &midFreq, &midGain, &highGain, &output, &mix })
        content.addAndMakeVisible(*k);
    content.addAndMakeVisible(curve);

    addToggle(micBtn, blk73::ids::input, "MIC");
    addToggle(autoBtn, blk73::ids::autoGain, "AUTO GAIN");
    addToggle(eqInBtn, blk73::ids::eqIn, "EQ IN");
    addToggle(phaseBtn, blk73::ids::phase, "PHASE");

    quality.addItemList(dynamic_cast<AudioParameterChoice*>(p.apvts.getParameter(blk73::ids::quality))->choices, 1);
    content.addAndMakeVisible(quality);
    qualityAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(p.apvts, blk73::ids::quality, quality);

    setResizable(true, true);
    setResizeLimits(kBaseW * 3 / 4, kBaseH * 3 / 4, kBaseW * 2, kBaseH * 2);
    getConstrainer()->setFixedAspectRatio((double) kBaseW / kBaseH);
    setSize(kBaseW, kBaseH);
}

Blk73Editor::~Blk73Editor() { setLookAndFeel(nullptr); }

ToggleButton& Blk73Editor::addToggle(ToggleButton& b, const char* id, const char* text)
{
    b.setButtonText(text);
    content.addAndMakeVisible(b);
    buttonAtts.push_back(std::make_unique<ButtonAtt>(proc.apvts, id, b));
    return b;
}

void Blk73Editor::paint(Graphics& g) { g.fillAll(col::panel); }

void Blk73Editor::resized()
{
    // Everything is laid out once at the base size and scaled: vector drawing stays crisp.
    content.setBounds(0, 0, kBaseW, kBaseH);
    content.setTransform(AffineTransform::scale((float) getWidth() / (float) kBaseW));

    gain.setBounds(40, 92, 130, 170);
    micBtn.setBounds(36, 282, 138, 30);
    autoBtn.setBounds(36, 322, 138, 30);

    curve.setBounds(224, 84, 502, 112);
    // One row, signal-flow order: HPF, low shelf, mid bell, high shelf.
    int kx = 220;
    for (auto* k : { &hpf, &lowFreq, &lowGain, &midFreq, &midGain, &highGain }) {
        k->setBounds(kx, 212, 74, 116);
        kx += 80;
    }
    eqInBtn.setBounds(226, 340, 96, 30);

    output.setBounds(770, 80, 150, 160);
    mix.setBounds(760, 252, 80, 100);
    phaseBtn.setBounds(850, 270, 84, 30);
    quality.setBounds(850, 316, 84, 28);
}

void Blk73Editor::Content::paint(Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setGradientFill(ColourGradient(col::panel.brighter(0.06f), 0, 0, col::panel.darker(0.3f), 0, r.getHeight(), false));
    g.fillAll();

    // Header.
    g.setColour(Colours::black.withAlpha(0.35f));
    g.fillRect(r.withHeight(48.0f));
    g.setColour(col::accent);
    g.fillRect(24.0f, 16.0f, 4.0f, 18.0f);
    g.setColour(col::text);
    g.setFont(FontOptions(24.0f, Font::bold));
    g.drawText("BLK-73", 36, 10, 140, 30, Justification::centredLeft);
    g.setColour(col::dimText);
    g.setFont(FontOptions(11.0f, Font::bold));
    g.drawText("CLASS-A PREAMP  /  INDUCTOR EQ", 150, 10, 300, 30, Justification::centredLeft);
    g.drawText("BLACK PLUGINS", (int) r.getWidth() - 220, 10, 196, 30, Justification::centredRight);

    // Sections.
    const auto section = [&](Rectangle<float> s, const char* name) {
        g.setColour(col::section);
        g.fillRoundedRectangle(s, 8.0f);
        g.setColour(col::panelEdge);
        g.drawRoundedRectangle(s, 8.0f, 1.0f);
        g.setColour(col::dimText.withAlpha(0.8f));
        g.setFont(FontOptions(10.0f, Font::bold));
        g.drawText(name, s.withHeight(18.0f).translated(12.0f, 2.0f), Justification::centredLeft);
    };
    section({ 16, 58, 178, 326 }, "PRE");
    section({ 208, 58, 534, 326 }, "EQUALISER");
    g.setColour(col::dimText.withAlpha(0.5f));
    g.setFont(FontOptions(9.5f, Font::bold));
    g.drawText("SHELF", 300, 198, 154, 12, Justification::centred);
    g.drawText("BELL", 460, 198, 154, 12, Justification::centred);
    section({ 756, 58, 188, 326 }, "OUTPUT");
}
