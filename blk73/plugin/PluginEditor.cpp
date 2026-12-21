#include "PluginEditor.h"
#include "ui/Legends.h"

using namespace juce;
namespace ui = blk73::ui;
namespace silk = blk73::ui::silk;
namespace assets = blk73::ui::assets;

namespace {
// Base-size layout (1100 x 360), signal flow left to right.
constexpr float kRowY = 178.0f;
const Point<float> kGainC { 132.0f, kRowY }, kHighC { 400.0f, kRowY }, kMidC { 568.0f, kRowY },
    kLowC { 736.0f, kRowY }, kOutC { 1008.0f, kRowY };
constexpr float kBigKnob = 120.0f, kTrim = 64.0f;
const Rectangle<int> kMicLamp { 236, 118, 64, 52 }, kPhaseLamp { 236, 192, 64, 52 },
    kEqLamp { 840, 152, 64, 52 };
constexpr float kDividers[] = { 312.0f, 822.0f, 922.0f };

Array<float> stripAngles(const assets::Strip& s, int count)
{
    Array<float> a;
    for (int i = 0; i < count; ++i)
        a.add(assets::frameAngle(s, ui::frameForValue((float) i / (float) jmax(1, count - 1), s.frames, count)));
    return a;
}

void engravedLine(Graphics& g, Point<float> a, Point<float> b)
{
    g.setColour(Colours::black.withAlpha(0.55f));
    g.drawLine({ a, b }, 1.2f);
    g.setColour(Colours::white.withAlpha(0.07f));
    g.drawLine({ a.translated(1.0f, 1.0f), b.translated(1.0f, 1.0f) }, 1.0f);
}
} // namespace

// ── Curve ────────────────────────────────────────────────────────────────────
ui::CurveView::CurveView(Blk73Processor& p) : proc(p) {}

void ui::CurveView::setActive(bool shouldPoll)
{
    // Polls only while the drawer is open, so a closed drawer costs nothing.
    if (shouldPoll) { snapshot.clear(); startTimerHz(30); repaint(); }
    else stopTimer();
}

void ui::CurveView::timerCallback()
{
    Array<float> now;
    for (auto* prm : proc.getParameters()) now.add(prm->getValue());
    if (now != snapshot) { snapshot = now; repaint(); }
}

void ui::CurveView::paint(Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    // A small backlit display window set into the tray.
    g.setColour(Colour(0xff06080a));
    g.fillRoundedRectangle(r, 4.0f);
    const float lo = std::log(20.0f), hi = std::log(20000.0f), range = 20.0f;
    const auto xFor = [&](float hz) { return r.getX() + (std::log(hz) - lo) / (hi - lo) * r.getWidth(); };
    const auto yFor = [&](float db) { return r.getCentreY() - db / range * r.getHeight() * 0.5f; };

    const Colour phosphor(0xffffa64a);
    g.setFont(FontOptions(8.5f));
    for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f }) {
        g.setColour(phosphor.withAlpha(0.08f));
        g.drawVerticalLine((int) xFor(hz), r.getY(), r.getBottom());
        g.setColour(phosphor.withAlpha(0.35f));
        g.drawText(hz >= 1000 ? String(hz / 1000.0f, 0) + "k" : String((int) hz), (int) xFor(hz) + 2,
                   (int) r.getBottom() - 11, 30, 10, Justification::left);
    }
    g.setColour(phosphor.withAlpha(0.14f));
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
    g.setColour(phosphor.withAlpha(0.25f));
    g.strokePath(curvePath, PathStrokeType(4.0f, PathStrokeType::curved)); // glow
    g.setColour(phosphor);
    g.strokePath(curvePath, PathStrokeType(1.6f, PathStrokeType::curved));
    // Glass: a faint reflection across the top and an inner shadow.
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.06f), r.getTopLeft(), Colours::transparentWhite,
                                     r.getTopLeft().translated(0, r.getHeight() * 0.5f), false));
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(Colours::black.withAlpha(0.8f));
    g.drawRoundedRectangle(r.reduced(0.5f), 4.0f, 1.2f);
}

// ── Readout ──────────────────────────────────────────────────────────────────
ui::Readout::Readout()
{
    setInterceptsMouseClicks(false, false);
    setVisible(false);
}

void ui::Readout::showFor(Component& target, const RangedAudioParameter& p)
{
    auto* parent = getParentComponent();
    if (parent == nullptr) return;
    text = p.getName(40) + "  " + ui::formatValue(p);
    const int w = GlyphArrangement::getStringWidthInt(silk::font(11.0f), text) + 18;
    const auto area = parent->getLocalArea(&target, target.getLocalBounds());
    auto b = Rectangle<int>(w, 20).withCentre({ area.getCentreX(), area.getY() - 4 });
    b = b.constrainedWithin(parent->getLocalBounds().reduced(4));
    setBounds(b);
    toFront(false);
    setVisible(true);
    repaint();
}

void ui::Readout::paint(Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(Colour(0xe0101113));
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(Colours::white.withAlpha(0.12f));
    g.drawRoundedRectangle(r, 4.0f, 1.0f);
    g.setColour(silk::ink);
    g.setFont(silk::font(11.0f));
    g.drawText(text, getLocalBounds(), Justification::centred, false);
}

// ── Drawer ───────────────────────────────────────────────────────────────────
ui::Drawer::Drawer(Blk73Processor& p, ReadoutHooks* hooks)
    : mix(*p.apvts.getParameter(blk73::ids::mix), assets::trim, hooks),
      quality(*p.apvts.getParameter(blk73::ids::quality), assets::trim, hooks),
      autoGain(*p.apvts.getParameter(blk73::ids::autoGain), "AUTO GAIN"),
      curve(p)
{
    for (auto* c : std::initializer_list<Component*> { &mix, &quality, &autoGain, &curve }) addAndMakeVisible(c);
}

Rectangle<int> ui::Drawer::boundsFor(bool isOpen) const
{
    const int x = (Blk73Editor::kBaseW - trayW) / 2;
    const int y = isOpen ? Blk73Editor::kBaseH - handleH - trayH : Blk73Editor::kBaseH - handleH;
    return { x, y, trayW, handleH + trayH };
}

void ui::Drawer::setOpen(bool o, bool animate)
{
    open = o;
    auto& anim = Desktop::getInstance().getAnimator();
    if (animate) anim.animateComponent(this, boundsFor(open), 1.0f, 160, false, 1.0, 0.4);
    else { anim.cancelAnimation(this, false); setBounds(boundsFor(open)); }
    curve.setActive(open);
    if (open) toFront(false);
    repaint();
}

void ui::Drawer::resized()
{
    const int top = handleH;
    curve.setBounds(18, top + 18, 300, trayH - 36);
    mix.setBounds(340, top + 26, 64, 64);
    quality.setBounds(426, top + 26, 64, 64);
    autoGain.setBounds(492, top + 40, 64, 52);
}

void ui::Drawer::paint(Graphics& g)
{
    const auto handle = Rectangle<float>(140.0f, (float) handleH).withCentre({ (float) getWidth() * 0.5f, (float) handleH * 0.5f + 1.0f });
    // Handle: a machined pull tab.
    Path tab;
    tab.addRoundedRectangle(handle.getX(), handle.getY(), handle.getWidth(), handle.getHeight() + 6.0f, 6.0f, 6.0f,
                            true, true, false, false);
    g.setGradientFill(ColourGradient(Colour(0xff2a2c30), handle.getTopLeft(), Colour(0xff141518), handle.getBottomLeft(), false));
    g.fillPath(tab);
    g.setColour(Colours::white.withAlpha(0.10f));
    g.strokePath(tab, PathStrokeType(1.0f));
    Path chevron;
    const auto c = handle.getCentre().translated(-34.0f, 0.0f);
    const float d = open ? 3.0f : -3.0f;
    chevron.startNewSubPath(c.x - 5.0f, c.y - d);
    chevron.lineTo(c.x, c.y + d);
    chevron.lineTo(c.x + 5.0f, c.y - d);
    g.setColour(silk::ink);
    g.strokePath(chevron, PathStrokeType(1.5f));
    g.setFont(silk::font(10.0f));
    g.drawText("EXTRAS", handle.translated(10.0f, 0.0f), Justification::centred, false);

    // Tray: a recessed pocket with an inner shadow.
    const auto tray = Rectangle<float>(0.0f, (float) handleH, (float) getWidth(), (float) trayH + 8.0f);
    g.setGradientFill(ColourGradient(Colour(0xff0d0e10), tray.getTopLeft(), Colour(0xff17181b), tray.getBottomLeft(), false));
    g.fillRoundedRectangle(tray, 8.0f);
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.6f), tray.getTopLeft(), Colours::transparentBlack,
                                     tray.getTopLeft().translated(0, 14.0f), false));
    g.fillRoundedRectangle(tray, 8.0f);
    g.setColour(Colours::white.withAlpha(0.08f));
    g.drawRoundedRectangle(tray.reduced(0.5f), 8.0f, 1.0f);

    // Legends for the tray knobs.
    const auto knobScale = [&](StripKnob& k, const StringArray& labels, const char* title) {
        const auto kc = k.getBounds().toFloat().getCentre();
        silk::scale(g, kc, 25.0f, 28.0f, 36.0f, stripAngles(k.strip, labels.size()), labels, 8.0f, silk::dimInk);
        silk::text(g, title, { kc.x, kc.y + 44.0f }, 9.5f);
    };
    knobScale(mix, { "0", "", "50", "", "100" }, "MIX %");
    knobScale(quality, { "2x", "4x", "8x" }, "QUALITY");
}

bool ui::Drawer::hitTest(int x, int y)
{
    // Only the pull tab and the tray itself are solid: the strips either side of the tab
    // let clicks through to the knobs underneath.
    if (y >= handleH) return true;
    return std::abs(x - getWidth() / 2) < 70;
}

void ui::Drawer::mouseUp(const MouseEvent& e)
{
    if (e.y < handleH && std::abs(e.x - getWidth() / 2) < 70) setOpen(!open, true);
}

// ── Editor ───────────────────────────────────────────────────────────────────
Blk73Editor::Content::Content() : plate(assets::load(assets::plate)) {}

Blk73Editor::Blk73Editor(Blk73Processor& p)
    : AudioProcessorEditor(p),
      gain(*p.apvts.getParameter(blk73::ids::gain), assets::gainRed, &hooks),
      mic(*p.apvts.getParameter(blk73::ids::input), "MIC"),
      phase(*p.apvts.getParameter(blk73::ids::phase), "PHASE"),
      high(*p.apvts.getParameter(blk73::ids::hpf), assets::ring5, *p.apvts.getParameter(blk73::ids::highGain), assets::cap, &hooks),
      mid(*p.apvts.getParameter(blk73::ids::midFreq), assets::ring7, *p.apvts.getParameter(blk73::ids::midGain), assets::cap, &hooks),
      low(*p.apvts.getParameter(blk73::ids::lowFreq), assets::ring5, *p.apvts.getParameter(blk73::ids::lowGain), assets::cap, &hooks),
      eqIn(*p.apvts.getParameter(blk73::ids::eqIn), "EQ IN"),
      output(*p.apvts.getParameter(blk73::ids::output), assets::trim, &hooks),
      drawer(p, &hooks)
{
    hooks.show = [this](Component& c, const RangedAudioParameter& prm) { readout.showFor(c, prm); };
    hooks.hide = [this] { readout.setVisible(false); };

    addAndMakeVisible(content);
    for (auto* c : std::initializer_list<Component*> { &gain, &mic, &phase, &high, &mid, &low, &eqIn, &output, &drawer })
        content.addAndMakeVisible(c);
    content.addChildComponent(readout);

    const auto place = [](Component& c, Point<float> centre, float size) {
        c.setBounds(Rectangle<float>(size, size).withCentre(centre).toNearestInt());
    };
    place(gain, kGainC, kBigKnob);
    place(high, kHighC, kBigKnob);
    place(mid, kMidC, kBigKnob);
    place(low, kLowC, kBigKnob);
    place(output, kOutC, kTrim);
    mic.setBounds(kMicLamp);
    phase.setBounds(kPhaseLamp);
    eqIn.setBounds(kEqLamp);
    drawer.setOpen(false, false);

    setResizable(true, true);
    setResizeLimits(kBaseW * 3 / 4, kBaseH * 3 / 4, kBaseW * 2, kBaseH * 2);
    getConstrainer()->setFixedAspectRatio((double) kBaseW / kBaseH);
    setSize(kBaseW, kBaseH);
}

Blk73Editor::~Blk73Editor() { Desktop::getInstance().getAnimator().cancelAnimation(&drawer, false); }

void Blk73Editor::paint(Graphics& g) { g.fillAll(Colour(0xff0e0f11)); }

void Blk73Editor::resized()
{
    // Laid out once at the base size and scaled; assets are rendered at 2x so they stay sharp.
    content.setBounds(0, 0, kBaseW, kBaseH);
    content.setTransform(AffineTransform::scale((float) getWidth() / (float) kBaseW));
}

void Blk73Editor::Content::paint(Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    if (plate.isValid()) {
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(plate, r);
    } else {
        g.fillAll(Colour(0xff1a1b1e));
    }

    // Branding strip.
    g.setColour(silk::red);
    g.fillRect(40.0f, 26.0f, 4.0f, 22.0f);
    g.setColour(silk::ink);
    g.setFont(silk::font(24.0f));
    g.drawText("BLK-73", 52, 22, 120, 30, Justification::centredLeft, false);
    g.setFont(silk::font(9.5f));
    g.setColour(silk::dimInk);
    g.drawText("CLASS A MICROPHONE PREAMPLIFIER  &  INDUCTOR EQUALISER", 160, 22, 420, 30, Justification::centredLeft, false);
    g.drawText("BLACK PLUGINS", (int) r.getWidth() - 240, 22, 196, 30, Justification::centredRight, false);
    engravedLine(g, { 36.0f, 62.0f }, { r.getWidth() - 36.0f, 62.0f });
    for (float x : kDividers) engravedLine(g, { x, 76.0f }, { x, 300.0f });

    // Gain switch: line and mic positions share one scale, like the hardware.
    silk::scale(g, kGainC, 51.0f, 56.0f, 68.0f, stripAngles(assets::gainRed, 11),
                { "-20", "-15", "-10", "-5", "0", "+5", "+10", "+15", "+20", "+25", "+30" }, 9.0f);
    silk::text(g, "GAIN dB", { kGainC.x, kGainC.y + 86.0f }, 11.0f);

    const auto selector = [&](Point<float> c, const assets::Strip& s, const StringArray& labels, const char* t1,
                              const char* t2) {
        silk::scale(g, c, 57.0f, 62.0f, 73.0f, stripAngles(s, labels.size()), labels, 9.0f);
        // Boost / cut marks for the inner cap at its end stops.
        silk::text(g, "-", c.getPointOnCircumference(66.0f, degreesToRadians(-150.0f)), 13.0f, silk::dimInk);
        silk::text(g, "+", c.getPointOnCircumference(66.0f, degreesToRadians(150.0f)), 11.0f, silk::dimInk);
        silk::text(g, t1, { c.x, c.y + 80.0f }, 11.0f);
        silk::text(g, t2, { c.x, c.y + 95.0f }, 8.5f, silk::dimInk);
    };
    selector(kHighC, assets::ring5, { "OFF", "50", "80", "160", "300" }, "HIGH PASS Hz", "INNER: 12 kHz SHELF");
    selector(kMidC, assets::ring7, { "OFF", ".36", ".7", "1.6", "3.2", "4.8", "7.2" }, "MID kHz", "INNER: BOOST / CUT");
    selector(kLowC, assets::ring5, { "OFF", "35", "60", "110", "220" }, "LOW Hz", "INNER: SHELF BOOST / CUT");

    silk::scale(g, kOutC, 34.0f, 38.0f, 48.0f, stripAngles(assets::trim, 7),
                { "-24", "-18", "-12", "-6", "0", "+6", "+12" }, 8.0f);
    silk::text(g, "OUTPUT dB", { kOutC.x, kOutC.y + 86.0f }, 11.0f);
}
