#pragma once
// Hardware-style controls drawn from rendered film-strips.
#include "Assets.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace blk73::ui {

// Frame of a film-strip to show for a normalised value. Stepped parameters
// (numSteps > 1) always land exactly on a step's frame; numSteps 0 = continuous.
int frameForValue(float normalised, int numFrames, int numSteps);

// Text the value read-out shows for a parameter ("+4.5 dB", "1.6 kHz", "Mic").
juce::String formatValue(const juce::RangedAudioParameter&);

// One parameter as the hardware would move it: drags in pixels, stepped
// parameters snap to their detents, wheel notches, double-click to default.
class ParamControl {
public:
    ParamControl(juce::RangedAudioParameter&, std::function<void()> onChange);
    float normalised() const { return param.convertTo0to1(value); }
    int numSteps() const; // >1 for discrete parameters, else 0

    void beginDrag();
    void dragBy(float pixels, bool fine); // positive = clockwise
    void endDrag();
    // delta in wheel units (a mouse-wheel notch is about 0.14). Stepped parameters move one
    // detent per notch's worth of travel; momentum (inertial) events are ignored.
    void wheel(float delta, bool fine, bool inertial);
    void resetToDefault(); // inside an open drag gesture when there is one (double-click)
    void setNormalised(float); // complete gesture

    juce::RangedAudioParameter& param;
    float pixelsForFullRange = 250.0f;

private:
    void setDuringGesture(float norm);
    float value = 0.0f;      // denormalised, as the attachment reports it
    float dragStart = 0.0f;  // normalised at mouse-down
    float dragTravel = 0.0f; // normalised travel since mouse-down
    bool dragging = false;
    float wheelTravel = 0.0f;
    juce::ParameterAttachment attachment;
};

// Shared callbacks so the editor can show a value read-out next to a control.
struct ReadoutHooks {
    std::function<void(juce::Component&, const juce::RangedAudioParameter&)> show;
    std::function<void()> hide;
};

class StripKnob final : public juce::Component {
public:
    StripKnob(juce::RangedAudioParameter&, const assets::Strip&, ReadoutHooks* = nullptr);
    int frameIndex() const;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;

    ParamControl control;
    const assets::Strip& strip;

private:
    juce::Image image;
    ReadoutHooks* hooks;
    juce::Point<float> last;
};

// Outer selector ring (frequency) around an inner boost/cut cap.
class ConcentricKnob final : public juce::Component {
public:
    enum class Part { none, inner, outer };
    // Between the cap edge (0.80/1.10 of its 140/240-scaled frame = 0.212 w) and the ring's
    // bore (0.50/1.10 x 0.5 = 0.227 w), from the render geometry in render_assets.py.
    static constexpr float capRadiusFraction = 0.22f; // of the component width

    ConcentricKnob(juce::RangedAudioParameter& outer, const assets::Strip& ring,
                   juce::RangedAudioParameter& inner, const assets::Strip& cap, ReadoutHooks* = nullptr);
    Part partAt(juce::Point<float>) const;
    int outerFrame() const;
    int innerFrame() const;
    Part hovered() const { return hover; }

    void paint(juce::Graphics&) override;
    bool hitTest(int x, int y) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    ParamControl outer, inner;
    const assets::Strip& ringStrip;
    const assets::Strip& capStrip;

private:
    ParamControl* controlFor(Part);
    void setHover(Part);
    bool showsReadoutFor(Part p) const { return active != Part::none ? active == p : hover == p; }
    juce::Image ringImage, capImage;
    ReadoutHooks* hooks;
    Part hover = Part::none, active = Part::none;
    juce::Point<float> last;
};

// Illuminated push-button for a two-state parameter (bool, or a two-entry choice).
class LampButton final : public juce::Component {
public:
    LampButton(juce::RangedAudioParameter&, juce::String legend);
    bool isOn() const { return control.normalised() > 0.5f; }
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

    ParamControl control;
    const juce::String legend;
    static constexpr int lampW = 48, lampH = 32; // base size of the lens

private:
    juce::Image image;
    bool pressed = false;
};

} // namespace blk73::ui
