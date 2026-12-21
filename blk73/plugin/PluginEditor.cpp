#include "PluginEditor.h"
#include "ui/Legends.h"

using namespace juce;
namespace ui = blk73::ui;
namespace silk = blk73::ui::silk;
namespace assets = blk73::ui::assets;

namespace {
// Base-size layout (1100 x 700), signal flow left to right; the compressor band sits below.
constexpr float kRowY = 178.0f;
const Point<float> kGainC { 132.0f, kRowY }, kHighC { 400.0f, kRowY }, kMidC { 568.0f, kRowY },
    kLowC { 736.0f, kRowY }, kOutC { 1008.0f, kRowY };
constexpr float kBigKnob = 120.0f, kTrim = 64.0f;
const Rectangle<int> kMicLamp { 236, 118, 64, 52 }, kPhaseLamp { 236, 192, 64, 52 },
    kEqLamp { 840, 152, 64, 52 };
constexpr float kDividers[] = { 312.0f, 822.0f, 922.0f };
// Compressor band: the screen, with its controls directly underneath.
constexpr float kBandY = 318.0f, kCompRowY = 580.0f;
const Rectangle<int> kScreen { 120, 340, 860, 158 };
const Point<float> kThreshC { 420.0f, kCompRowY }, kRecC { 680.0f, kCompRowY };
const Rectangle<int> kCompInLamp { 178, 554, 64, 52 }, kFastLamp { 858, 554, 64, 52 };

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

// ── Compressor screen ────────────────────────────────────────────────────────
namespace {
const Colour kPhosphor(0xffffa64a), kGrInk(0xffff6a3c);
constexpr float kDbuOffset = 18.0f; // meters arrive in dBFS; the screen speaks dBu (-18 dBFS = 0 dBu)
constexpr float kMeterFall = 24.0f;  // dB per second
constexpr float kPeakHold = 1.5f;    // seconds

void glassWindow(Graphics& g, Rectangle<float> r)
{
    g.setColour(Colour(0xff050607));
    g.fillRoundedRectangle(r, 5.0f);
}

void glassFinish(Graphics& g, Rectangle<float> r)
{
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.07f), r.getTopLeft(), Colours::transparentWhite,
                                     r.getTopLeft().translated(0, r.getHeight() * 0.45f), false));
    g.fillRoundedRectangle(r, 5.0f);
    g.setColour(Colours::black.withAlpha(0.85f));
    g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, 1.4f);
}

void dimText(Graphics& g, const String& s, Rectangle<float> r, Justification j, float size, float alpha)
{
    g.setColour(kPhosphor.withAlpha(alpha));
    g.setFont(FontOptions(size));
    g.drawText(s, r, j, false);
}
} // namespace

void ui::CompScreen::Meter::update(float target, float floor, float dt)
{
    target = jmax(floor, target);
    level = target >= level ? target : jmax(target, level - kMeterFall * dt);
    if (target >= peak) { peak = target; holdLeft = kPeakHold; }
    else if ((holdLeft -= dt) <= 0.0f) peak = jmax(level, peak - kMeterFall * dt);
}

ui::CompScreen::CompScreen(Blk73Processor& p, ReadoutHooks* h)
    : thresh(*p.apvts.getParameter(blk73::ids::compThresh), [this] {
          repaint();
          if (dragging && hooks && hooks->show) hooks->show(*this, thresh.param);
      }),
      ratio(*p.apvts.getParameter(blk73::ids::compRatio), [this] { repaint(); }),
      proc(p), hooks(h)
{
    setMouseCursor(MouseCursor::CrosshairCursor);
    in.level = in.peak = out.level = out.peak = kLoDbu;
    gr.level = gr.peak = 0.0f;
}

ui::CompScreen::~CompScreen() { stopTimer(); }

void ui::CompScreen::updatePolling()
{
    // Only a screen someone can see costs anything.
    if (isShowing()) { if (!isTimerRunning()) startTimerHz(30); }
    else stopTimer();
}

float ui::CompScreen::threshDbu() const { return thresh.param.convertFrom0to1(thresh.normalised()); }

float ui::CompScreen::ratioValue() const
{
    return blk73::kCompRatios[jlimit(0, 4, roundToInt(ratio.normalised() * 4.0f))];
}

float ui::CompScreen::outputDbu(float inDbu) const
{
    // What the compressor outputs at a steady level: reduction plus makeup when engaged; when
    // out it is bit-transparent, makeup included.
    const auto& prm = proc.apvts;
    if (prm.getRawParameterValue(blk73::ids::compIn)->load() < 0.5f) return inDbu;
    return inDbu - (float) blk73::Compressor::staticGrDb(inDbu, threshDbu(), ratioValue())
           + prm.getRawParameterValue(blk73::ids::compMakeup)->load();
}

bool ui::CompScreen::poll()
{
    constexpr float dt = 1.0f / 30.0f;
    const auto snapshot = [this] {
        return std::array<float, 7> { in.level, in.peak, out.level, out.peak, gr.level, gr.peak, 0.0f };
    };
    const auto before = snapshot();
    // Peaks of every block since the last poll; with no new block (very large host buffers) the
    // last reading stands, so the meters do not dip between blocks.
    if (const auto m = proc.takeMeters()) latest = *m;
    in.update(latest.inDb + kDbuOffset, kLoDbu, dt);
    out.update(latest.outDb + kDbuOffset, kLoDbu, dt);
    gr.update(latest.grDb, 0.0f, dt);

    // The history scrolls only while there is something in it.
    float histMax = 0.0f;
    for (float v : grHistory) histMax = jmax(histMax, v);
    const bool scrolling = histMax > 0.05f || gr.level > 0.05f;
    if (scrolling) {
        grHistory[(size_t) historyHead] = gr.level;
        historyHead = (historyHead + 1) % kHistory;
    }

    Array<float> now;
    for (auto* id : { blk73::ids::compIn, blk73::ids::compFast, blk73::ids::compRec, blk73::ids::compMakeup })
        now.add(proc.apvts.getRawParameterValue(id)->load());
    const bool settingsChanged = now != settings;
    settings = now;

    const auto after = snapshot();
    bool changed = scrolling || settingsChanged;
    for (size_t i = 0; i < before.size(); ++i) changed = changed || std::abs(after[i] - before[i]) > 0.05f;
    if (changed) repaint();
    return changed;
}

void ui::CompScreen::resized()
{
    auto r = getLocalBounds().toFloat().reduced(12.0f, 10.0f);
    status = r.removeFromBottom(14.0f);
    r.removeFromBottom(4.0f);
    graph = r.removeFromLeft(r.getHeight() * 1.1f);
    r.removeFromLeft(16.0f);
    readout = r.removeFromRight(104.0f);
    r.removeFromRight(10.0f);
    meters = r.removeFromRight(112.0f);
    r.removeFromRight(14.0f);
    history = r;
    // Horizontal drag moves the threshold along the graph's own dBu axis.
    thresh.pixelsForFullRange = graph.getWidth() * (thresh.param.getNormalisableRange().getRange().getLength() / (kHiDbu - kLoDbu));
}

Point<float> ui::CompScreen::graphPoint(float inDbu, float outDbu) const
{
    const auto nx = (inDbu - kLoDbu) / (kHiDbu - kLoDbu), ny = (outDbu - kLoDbu) / (kHiDbu - kLoDbu);
    return { graph.getX() + nx * graph.getWidth(), graph.getBottom() - ny * graph.getHeight() };
}

void ui::CompScreen::paint(Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    glassWindow(g, r);
    const bool engaged = proc.apvts.getRawParameterValue(blk73::ids::compIn)->load() > 0.5f;
    const float ink = engaged ? 1.0f : 0.45f;
    const float thr = threshDbu();

    // ── Transfer curve ──
    g.saveState();
    g.reduceClipRegion(graph.toNearestInt());
    for (int db = (int) kLoDbu; db <= (int) kHiDbu; db += 10) {
        const auto p = graphPoint((float) db, (float) db);
        g.setColour(kPhosphor.withAlpha(db == 0 ? 0.16f : 0.07f));
        g.drawVerticalLine(roundToInt(p.x), graph.getY(), graph.getBottom());
        g.drawHorizontalLine(roundToInt(p.y), graph.getX(), graph.getRight());
    }
    g.setColour(kPhosphor.withAlpha(0.18f)); // unity line
    g.drawLine({ graphPoint(kLoDbu, kLoDbu), graphPoint(kHiDbu, kHiDbu) }, 1.0f);
    Path curve;
    const int n = jmax(2, roundToInt(graph.getWidth()));
    for (int i = 0; i < n; ++i) {
        const float x = kLoDbu + (kHiDbu - kLoDbu) * (float) i / (float) (n - 1);
        const auto pt = graphPoint(x, outputDbu(x));
        if (i == 0) curve.startNewSubPath(pt); else curve.lineTo(pt);
    }
    g.setColour(kPhosphor.withAlpha(0.22f * ink));
    g.strokePath(curve, PathStrokeType(4.5f, PathStrokeType::curved));
    g.setColour(kPhosphor.withAlpha(ink));
    g.strokePath(curve, PathStrokeType(1.6f, PathStrokeType::curved));
    // Threshold marker and the live input level riding the curve.
    const auto tp = graphPoint(thr, outputDbu(thr));
    g.setColour(kPhosphor.withAlpha(0.35f * ink));
    g.drawVerticalLine(roundToInt(tp.x), tp.y, graph.getBottom());
    if (in.level > kLoDbu + 0.5f) {
        const float x = jmin(in.level, kHiDbu);
        const auto dot = graphPoint(x, outputDbu(x));
        g.setColour(kGrInk.withAlpha(0.3f * ink));
        g.fillEllipse(Rectangle<float>(11.0f, 11.0f).withCentre(dot));
        g.setColour(kGrInk.withAlpha(ink));
        g.fillEllipse(Rectangle<float>(5.0f, 5.0f).withCentre(dot));
    }
    g.restoreState();
    dimText(g, "IN dBu", graph.withTrimmedTop(graph.getHeight() - 11.0f).withTrimmedRight(2.0f), Justification::right, 8.5f, 0.45f);
    dimText(g, "OUT", graph.withHeight(11.0f).translated(3.0f, 1.0f), Justification::left, 8.5f, 0.45f);
    g.setColour(kPhosphor.withAlpha(0.25f));
    g.drawRect(graph, 1.0f);

    // ── Gain-reduction history: newest on the right, reduction hangs down from the top ──
    const float grSpan = 20.0f;
    for (int db : { 0, 5, 10, 15, 20 }) {
        const float y = history.getY() + (float) db / grSpan * history.getHeight();
        g.setColour(kPhosphor.withAlpha(db == 0 ? 0.2f : 0.07f));
        g.drawHorizontalLine(roundToInt(y), history.getX(), history.getRight());
        dimText(g, db == 0 ? "0" : "-" + String(db), { history.getX() + 2.0f, y - (db == 0 ? 0.0f : 10.0f), 24.0f, 10.0f },
                Justification::left, 8.0f, 0.35f);
    }
    Path area;
    const float step = history.getWidth() / (float) (kHistory - 1);
    area.startNewSubPath(history.getTopLeft());
    for (int i = 0; i < kHistory; ++i) {
        const float v = grHistory[(size_t) ((historyHead + i) % kHistory)];
        area.lineTo(history.getX() + step * (float) i, history.getY() + jmin(v, grSpan) / grSpan * history.getHeight());
    }
    area.lineTo(history.getTopRight());
    area.closeSubPath();
    g.setColour(kGrInk.withAlpha(0.22f * ink));
    g.fillPath(area);
    g.setColour(kGrInk.withAlpha(ink));
    g.strokePath(area, PathStrokeType(1.3f));
    dimText(g, "GAIN REDUCTION  4 s", history.withHeight(11.0f).withTrimmedRight(3.0f).translated(0.0f, history.getHeight() - 12.0f),
            Justification::right, 8.5f, 0.45f);
    g.setColour(kPhosphor.withAlpha(0.25f));
    g.drawRect(history, 1.0f);

    // ── IN / GR / OUT bars ──
    const float barW = 22.0f, gap = (meters.getWidth() - 3.0f * barW) / 2.0f;
    const auto bar = [&](int i, const Meter& m, bool reduction, const char* label) {
        auto col = Rectangle<float>(meters.getX() + (float) i * (barW + gap), meters.getY(), barW, meters.getHeight() - 12.0f);
        dimText(g, label, { col.getX() - 6.0f, col.getBottom() + 1.0f, barW + 12.0f, 11.0f }, Justification::centred, 8.5f, 0.6f);
        g.setColour(Colour(0xff0d0f11));
        g.fillRect(col);
        const auto frac = [&](float v) {
            return reduction ? jlimit(0.0f, 1.0f, v / 20.0f) : jlimit(0.0f, 1.0f, (v - kLoDbu) / (kHiDbu - kLoDbu));
        };
        // Segmented, like an LED ladder.
        const int segs = 24;
        const float segH = col.getHeight() / (float) segs;
        const float lit = frac(m.level) * (float) segs;
        for (int s = 0; s < segs; ++s) {
            const float y = reduction ? col.getY() + (float) s * segH : col.getBottom() - (float) (s + 1) * segH;
            const bool hot = !reduction && kLoDbu + (kHiDbu - kLoDbu) * (float) (s + 1) / (float) segs > 14.0f;
            const auto c = reduction ? kGrInk : (hot ? Colour(0xffff4030) : kPhosphor);
            g.setColour(c.withAlpha((float) s < lit ? ink : 0.07f));
            g.fillRect(col.getX() + 2.0f, y + 1.0f, barW - 4.0f, segH - 2.0f);
        }
        const float pf = frac(m.peak);
        if (pf > 0.0f) {
            const float y = reduction ? col.getY() + pf * col.getHeight() : col.getBottom() - pf * col.getHeight();
            g.setColour((reduction ? kGrInk : kPhosphor).withAlpha(ink));
            g.fillRect(col.getX() + 1.0f, y - 1.0f, barW - 2.0f, 2.0f);
        }
    };
    bar(0, in, false, "IN");
    bar(1, gr, true, "GR");
    bar(2, out, false, "OUT");

    // ── Big GR number ──
    g.setColour(kGrInk.withAlpha(ink));
    g.setFont(FontOptions(40.0f, Font::bold));
    const auto big = readout.withTrimmedBottom(32.0f);
    g.drawText(gr.level < 0.05f ? "0.0" : "-" + String(gr.level, 1), big, Justification::centredRight, false);
    dimText(g, "dB GR", readout.withTop(big.getBottom()).withHeight(14.0f), Justification::right, 10.0f, 0.7f);
    dimText(g, "PEAK -" + String(gr.peak, 1), readout.withTop(big.getBottom() + 14.0f).withHeight(14.0f), Justification::right,
            9.0f, 0.45f);

    // ── Status line ──
    const auto rec = (int) proc.apvts.getRawParameterValue(blk73::ids::compRec)->load();
    const bool fast = proc.apvts.getRawParameterValue(blk73::ids::compFast)->load() > 0.5f;
    const float makeup = proc.apvts.getRawParameterValue(blk73::ids::compMakeup)->load();
    String st;
    st << (engaged ? "COMP IN" : "COMP OUT") << "   THR " << (thr > 0.05f ? "+" : "") << String(thr, 1) << " dBu"
       << "   RATIO " << ratio.param.getCurrentValueAsText() << "   ATTACK " << (fast ? "2 ms" : "20 ms")
       << "   RECOVERY " << (rec == blk73::kCompRecoveryAuto ? String("AUTO") : String(blk73::kCompRecoverySec[jlimit(0, 3, rec)], 1) + " s")
       << "   MAKEUP +" << String(makeup, 1) << " dB";
    dimText(g, st, status, Justification::left, 9.5f, engaged ? 0.85f : 0.5f);
    dimText(g, "DRAG THE CURVE:  SIDEWAYS = THRESHOLD   UP / DOWN = RATIO", status, Justification::right, 8.5f, 0.35f);

    glassFinish(g, r);
}

void ui::CompScreen::mouseDown(const MouseEvent& e)
{
    if (graph.contains(e.position)) {
        dragging = true;
        last = e.position;
        thresh.beginDrag();
        ratio.beginDrag();
        if (hooks && hooks->show) hooks->show(*this, thresh.param);
    } else if (meters.contains(e.position) || readout.contains(e.position)) {
        in.peak = in.level; out.peak = out.level; gr.peak = gr.level; // click the meters to clear the holds
        repaint();
    }
}

void ui::CompScreen::mouseDrag(const MouseEvent& e)
{
    if (!dragging) return;
    const auto d = e.position - last;
    last = e.position;
    const bool fine = e.mods.isShiftDown() || e.mods.isCommandDown();
    thresh.dragBy(d.x, fine); // right raises the threshold
    ratio.dragBy(d.y, false); // down presses the curve flatter: a higher ratio
}

void ui::CompScreen::mouseUp(const MouseEvent&)
{
    if (!dragging) return;
    dragging = false;
    thresh.endDrag();
    ratio.endDrag();
    if (hooks && hooks->hide) hooks->hide();
}

void ui::CompScreen::mouseDoubleClick(const MouseEvent& e)
{
    if (!graph.contains(e.position)) return;
    thresh.resetToDefault();
    ratio.resetToDefault();
}

void ui::CompScreen::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w)
{
    if (graph.contains(e.position)) thresh.wheel(w.deltaY, e.mods.isShiftDown(), w.isInertial);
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
      screen(p, &hooks),
      compThresh(*p.apvts.getParameter(blk73::ids::compRatio), assets::ring5, *p.apvts.getParameter(blk73::ids::compThresh),
                 assets::cap, &hooks),
      compRecovery(*p.apvts.getParameter(blk73::ids::compRec), assets::ring5, *p.apvts.getParameter(blk73::ids::compMakeup),
                   assets::cap, &hooks),
      compIn(*p.apvts.getParameter(blk73::ids::compIn), "COMP IN"),
      compFast(*p.apvts.getParameter(blk73::ids::compFast), "FAST"),
      drawer(p, &hooks)
{
    hooks.show = [this](Component& c, const RangedAudioParameter& prm) { readout.showFor(c, prm); };
    hooks.hide = [this] { readout.setVisible(false); };

    addAndMakeVisible(content);
    for (auto* c : std::initializer_list<Component*> { &gain, &mic, &phase, &high, &mid, &low, &eqIn, &output, &screen,
                                                      &compThresh, &compRecovery, &compIn, &compFast, &drawer })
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
    screen.setBounds(kScreen);
    place(compThresh, kThreshC, kBigKnob);
    place(compRecovery, kRecC, kBigKnob);
    compIn.setBounds(kCompInLamp);
    compFast.setBounds(kFastLamp);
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

    // ── Compressor band ──
    const float titleW = 220.0f, bandMid = r.getWidth() * 0.5f;
    engravedLine(g, { 36.0f, kBandY }, { bandMid - titleW * 0.5f, kBandY });
    engravedLine(g, { bandMid + titleW * 0.5f, kBandY }, { r.getWidth() - 36.0f, kBandY });
    silk::text(g, "STEREO BUS COMPRESSOR", { bandMid, kBandY + 1.0f }, 11.0f);
    // A machined bezel around the display window.
    const auto bezel = kScreen.toFloat().expanded(7.0f);
    g.setGradientFill(ColourGradient(Colour(0xff2b2d31), bezel.getTopLeft(), Colour(0xff0c0d0f), bezel.getBottomLeft(), false));
    g.fillRoundedRectangle(bezel, 9.0f);
    g.setColour(Colours::white.withAlpha(0.10f));
    g.drawRoundedRectangle(bezel.reduced(0.5f), 9.0f, 1.0f);
    g.setColour(Colours::black.withAlpha(0.7f));
    g.drawRoundedRectangle(bezel.expanded(1.0f), 10.0f, 1.2f);

    const auto compSelector = [&](Point<float> c, const StringArray& ring, const char* lo, const char* hi, const char* t1,
                                  const char* t2) {
        silk::scale(g, c, 57.0f, 62.0f, 73.0f, stripAngles(assets::ring5, ring.size()), ring, 9.0f);
        silk::text(g, lo, c.getPointOnCircumference(70.0f, degreesToRadians(-150.0f)), 9.0f, silk::dimInk);
        silk::text(g, hi, c.getPointOnCircumference(70.0f, degreesToRadians(150.0f)), 9.0f, silk::dimInk);
        silk::text(g, t1, { c.x, c.y + 80.0f }, 11.0f);
        silk::text(g, t2, { c.x, c.y + 94.0f }, 8.5f, silk::dimInk);
    };
    compSelector(kThreshC, { "1.5", "2", "3", "4", "6" }, "-30", "+10", "RATIO : 1", "INNER: THRESHOLD dBu");
    compSelector(kRecC, { ".1", ".4", ".8", "1.5", "AUTO" }, "0", "+20", "RECOVERY s", "INNER: MAKEUP dB");
}
