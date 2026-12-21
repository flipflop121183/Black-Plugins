#include "Controls.h"
#include "Legends.h"

namespace blk73::ui {
using namespace juce;

int frameForValue(float normalised, int numFrames, int numSteps)
{
    const float v = jlimit(0.0f, 1.0f, normalised);
    if (numFrames <= 1) return 0;
    if (numSteps > 1) {
        const int step = roundToInt(v * (float) (numSteps - 1));
        return roundToInt((float) step * (float) (numFrames - 1) / (float) (numSteps - 1));
    }
    return roundToInt(v * (float) (numFrames - 1));
}

String formatValue(const RangedAudioParameter& p)
{
    if (auto* f = dynamic_cast<const AudioParameterFloat*>(&p)) {
        const float v = f->get();
        const bool bipolar = f->getNormalisableRange().start < 0.0f;
        String s = (bipolar && v > 0.05f ? "+" : "") + String(v, p.getLabel() == "%" ? 0 : 1);
        if (p.getLabel().isNotEmpty()) s << " " << p.getLabel();
        return s;
    }
    return p.getCurrentValueAsText();
}

// ── ParamControl ─────────────────────────────────────────────────────────────
ParamControl::ParamControl(RangedAudioParameter& p, std::function<void()> onChange)
    : param(p),
      value(p.convertFrom0to1(p.getValue())),
      attachment(p, [this, cb = std::move(onChange)](float v) { value = v; if (cb) cb(); }, nullptr)
{
    if (const int n = numSteps(); n > 1)
        pixelsForFullRange = jmax(120.0f, 34.0f * (float) (n - 1)); // a firm, deliberate detent
    // `value` already holds the current value; no initial callback, because the owner is
    // still being constructed when this runs.
}

int ParamControl::numSteps() const
{
    const int n = param.getNumSteps();
    return param.isDiscrete() && n > 1 && n <= 64 ? n : 0;
}

void ParamControl::beginDrag()
{
    dragStart = normalised();
    dragTravel = 0.0f;
    dragging = true;
    attachment.beginGesture();
}

void ParamControl::setDuringGesture(float norm)
{
    if (const int n = numSteps(); n > 1)
        norm = (float) roundToInt(norm * (float) (n - 1)) / (float) (n - 1);
    const float v = param.convertFrom0to1(norm);
    if (!approximatelyEqual(v, value)) attachment.setValueAsPartOfGesture(v);
}

void ParamControl::dragBy(float pixels, bool fine)
{
    if (!dragging) return;
    dragTravel += pixels / pixelsForFullRange * (fine && numSteps() == 0 ? 0.15f : 1.0f);
    // Travel past either end is discarded, so reversing direction responds at once.
    dragTravel = jlimit(0.0f, 1.0f, dragStart + dragTravel) - dragStart;
    setDuringGesture(dragStart + dragTravel);
}

void ParamControl::endDrag()
{
    if (!dragging) return;
    dragging = false;
    attachment.endGesture();
}

void ParamControl::setNormalised(float norm)
{
    norm = jlimit(0.0f, 1.0f, norm);
    if (const int n = numSteps(); n > 1)
        norm = (float) roundToInt(norm * (float) (n - 1)) / (float) (n - 1);
    attachment.setValueAsCompleteGesture(param.convertFrom0to1(norm));
}

void ParamControl::wheel(float delta, bool fine, bool inertial)
{
    if (inertial || approximatelyEqual(delta, 0.0f)) return;
    if (const int n = numSteps(); n > 1) {
        constexpr float notch = 0.1f;
        wheelTravel += delta;
        if (std::abs(wheelTravel) < notch) return;
        const float dir = wheelTravel > 0.0f ? 1.0f : -1.0f;
        wheelTravel = 0.0f;
        setNormalised(normalised() + dir / (float) (n - 1));
    } else {
        setNormalised(normalised() + delta * (fine ? 0.03f : 0.15f));
    }
}

void ParamControl::resetToDefault()
{
    if (dragging) setDuringGesture(param.getDefaultValue()); // mouse-down already opened the gesture
    else setNormalised(param.getDefaultValue());
}

// ── helpers ──────────────────────────────────────────────────────────────────
static void drawFrame(Graphics& g, const Image& strip, int frame, Rectangle<float> dest)
{
    if (!strip.isValid()) return;
    const int w = strip.getWidth();
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    g.drawImage(strip, roundToInt(dest.getX()), roundToInt(dest.getY()), roundToInt(dest.getWidth()),
                roundToInt(dest.getHeight()), 0, frame * w, w, w);
}

static float dragPixels(Point<float> from, Point<float> to)
{
    return (to.x - from.x) - (to.y - from.y); // right or up = clockwise
}

// ── StripKnob ────────────────────────────────────────────────────────────────
StripKnob::StripKnob(RangedAudioParameter& p, const assets::Strip& s, ReadoutHooks* h)
    : control(p, [this] {
          repaint();
          if (hooks && hooks->show && (isMouseOverOrDragging())) hooks->show(*this, control.param);
      }),
      strip(s), image(assets::load(s.resource)), hooks(h)
{
    setRepaintsOnMouseActivity(false);
}

int StripKnob::frameIndex() const
{
    return frameForValue(control.normalised(), strip.frames, control.numSteps());
}

void StripKnob::paint(Graphics& g) { drawFrame(g, image, frameIndex(), getLocalBounds().toFloat()); }

void StripKnob::mouseDown(const MouseEvent& e)
{
    last = e.position;
    control.beginDrag();
    if (hooks && hooks->show) hooks->show(*this, control.param);
}

void StripKnob::mouseDrag(const MouseEvent& e)
{
    control.dragBy(dragPixels(last, e.position), e.mods.isShiftDown());
    last = e.position;
}

void StripKnob::mouseUp(const MouseEvent& e)
{
    control.endDrag();
    if (hooks && hooks->hide && !getLocalBounds().contains(e.getPosition())) hooks->hide();
}

void StripKnob::mouseDoubleClick(const MouseEvent&) { control.resetToDefault(); }

void StripKnob::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w)
{
    control.wheel(std::abs(w.deltaY) >= std::abs(w.deltaX) ? w.deltaY : -w.deltaX, e.mods.isShiftDown(), w.isInertial);
}

void StripKnob::mouseEnter(const MouseEvent&)
{
    if (hooks && hooks->show) hooks->show(*this, control.param);
}

void StripKnob::mouseExit(const MouseEvent& e)
{
    if (!e.mods.isAnyMouseButtonDown() && hooks && hooks->hide) hooks->hide();
}

// ── ConcentricKnob ───────────────────────────────────────────────────────────
ConcentricKnob::ConcentricKnob(RangedAudioParameter& o, const assets::Strip& ring,
                               RangedAudioParameter& i, const assets::Strip& c, ReadoutHooks* h)
    // The read-out follows the part being dragged, or, with no drag (mouse wheel), the hovered part.
    : outer(o, [this] { repaint(); if (hooks && hooks->show && showsReadoutFor(Part::outer)) hooks->show(*this, outer.param); }),
      inner(i, [this] { repaint(); if (hooks && hooks->show && showsReadoutFor(Part::inner)) hooks->show(*this, inner.param); }),
      ringStrip(ring), capStrip(c),
      ringImage(assets::load(ring.resource)), capImage(assets::load(c.resource)), hooks(h)
{
}

ConcentricKnob::Part ConcentricKnob::partAt(Point<float> p) const
{
    const float w = (float) getWidth();
    const float d = p.getDistanceFrom(getLocalBounds().toFloat().getCentre());
    if (d < capRadiusFraction * w) return Part::inner;
    if (d < 0.5f * w) return Part::outer;
    return Part::none;
}

int ConcentricKnob::outerFrame() const { return frameForValue(outer.normalised(), ringStrip.frames, outer.numSteps()); }
int ConcentricKnob::innerFrame() const { return frameForValue(inner.normalised(), capStrip.frames, inner.numSteps()); }

ParamControl* ConcentricKnob::controlFor(Part p)
{
    return p == Part::inner ? &inner : p == Part::outer ? &outer : nullptr;
}

void ConcentricKnob::paint(Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    drawFrame(g, ringImage, outerFrame(), r);
    // The cap strip is rendered at the same scale as the ring (cap px / ring px of the frame).
    const float capSize = r.getWidth() * (capImage.isValid() && ringImage.isValid()
                                              ? (float) capImage.getWidth() / (float) ringImage.getWidth()
                                              : 0.58f);
    drawFrame(g, capImage, innerFrame(), Rectangle<float>(capSize, capSize).withCentre(r.getCentre()));

    if (hover != Part::none) { // a soft sheen on the part the pointer would move
        const auto c = r.getCentre();
        g.setColour(Colours::white.withAlpha(0.05f));
        if (hover == Part::inner) {
            g.fillEllipse(Rectangle<float>(0, 0, capRadiusFraction * 2.0f * r.getWidth() * 0.92f,
                                           capRadiusFraction * 2.0f * r.getWidth() * 0.92f).withCentre(c));
        } else {
            Path ring;
            const float ro = r.getWidth() * 0.39f, ri = r.getWidth() * 0.235f;
            ring.addEllipse(Rectangle<float>(ro * 2, ro * 2).withCentre(c));
            ring.addEllipse(Rectangle<float>(ri * 2, ri * 2).withCentre(c));
            ring.setUsingNonZeroWinding(false);
            g.fillPath(ring);
        }
    }
}

bool ConcentricKnob::hitTest(int x, int y) { return partAt({ (float) x, (float) y }) != Part::none; }

void ConcentricKnob::setHover(Part p)
{
    if (p == hover) return;
    hover = p;
    repaint();
    if (auto* c = controlFor(p); c && hooks && hooks->show) hooks->show(*this, c->param);
    else if (p == Part::none && hooks && hooks->hide) hooks->hide();
}

void ConcentricKnob::mouseMove(const MouseEvent& e) { setHover(partAt(e.position)); }

void ConcentricKnob::mouseExit(const MouseEvent& e)
{
    if (!e.mods.isAnyMouseButtonDown()) setHover(Part::none);
}

void ConcentricKnob::mouseDown(const MouseEvent& e)
{
    active = partAt(e.position);
    last = e.position;
    if (auto* c = controlFor(active)) {
        c->beginDrag();
        if (hooks && hooks->show) hooks->show(*this, c->param);
    }
}

void ConcentricKnob::mouseDrag(const MouseEvent& e)
{
    // The part grabbed at mouse-down keeps the drag, wherever the pointer wanders.
    if (auto* c = controlFor(active)) c->dragBy(dragPixels(last, e.position), e.mods.isShiftDown());
    last = e.position;
}

void ConcentricKnob::mouseUp(const MouseEvent& e)
{
    if (auto* c = controlFor(active)) c->endDrag();
    active = Part::none;
    hover = Part::none;
    setHover(getLocalBounds().contains(e.getPosition()) ? partAt(e.position) : Part::none);
    if (hover == Part::none && hooks && hooks->hide) hooks->hide();
}

void ConcentricKnob::mouseDoubleClick(const MouseEvent& e)
{
    // The part grabbed by the mouse-down that preceded this double-click, whose gesture is open.
    if (auto* c = controlFor(active != Part::none ? active : partAt(e.position))) c->resetToDefault();
}

void ConcentricKnob::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w)
{
    if (auto* c = controlFor(partAt(e.position))) c->wheel(std::abs(w.deltaY) >= std::abs(w.deltaX) ? w.deltaY : -w.deltaX, e.mods.isShiftDown(), w.isInertial);
}

// ── LampButton ───────────────────────────────────────────────────────────────
LampButton::LampButton(RangedAudioParameter& p, String l)
    : control(p, [this] { repaint(); }), legend(std::move(l)), image(assets::load(assets::lamp))
{
}

void LampButton::paint(Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    auto lens = Rectangle<float>((float) lampW, (float) lampH).withCentre({ b.getCentreX(), (float) lampH * 0.5f + 4.0f });
    if (isOn()) { // light spill on the panel around the lens
        ColourGradient glow(Colour(0x55ff5a1e), lens.getCentre(), Colour(0x00ff5a1e),
                            lens.getCentre().translated(lens.getWidth() * 0.85f, 0), true);
        g.setGradientFill(glow);
        g.fillEllipse(lens.expanded(lens.getWidth() * 0.35f, lens.getHeight() * 0.5f));
    }
    if (pressed) lens = lens.translated(0.0f, 1.0f).reduced(0.5f);
    if (image.isValid()) {
        const int fw = image.getWidth(), fh = image.getHeight() / 2;
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(image, roundToInt(lens.getX()), roundToInt(lens.getY()), roundToInt(lens.getWidth()),
                    roundToInt(lens.getHeight()), 0, isOn() ? fh : 0, fw, fh);
    }
    silk::text(g, legend, { b.getCentreX(), b.getBottom() - 7.0f }, 10.5f);
}

void LampButton::mouseDown(const MouseEvent&)
{
    pressed = true;
    repaint();
}

void LampButton::mouseUp(const MouseEvent& e)
{
    pressed = false;
    if (getLocalBounds().contains(e.getPosition())) control.setNormalised(isOn() ? 0.0f : 1.0f);
    repaint();
}

} // namespace blk73::ui
