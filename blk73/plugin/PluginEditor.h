#pragma once
#include "PluginProcessor.h"
#include "ui/Controls.h"
#include <array>

namespace blk73::ui {

// The EQ curve: HPF + shelves + bell, exactly as the DSP computes it.
class CurveView final : public juce::Component, private juce::Timer {
public:
    explicit CurveView(Blk73Processor& p);
    void paint(juce::Graphics&) override;
    void setActive(bool shouldPoll); // poll parameters only while the drawer is open
    bool isPolling() const { return isTimerRunning(); }

private:
    void timerCallback() override;
    Blk73Processor& proc;
    juce::Array<float> snapshot;
};

// The compressor's display: transfer curve (drag to set threshold and ratio), gain-reduction
// history, IN / GR / OUT meters and a status line. Polls the processor's meters only while
// it is on screen, and repaints only when something it shows has changed.
class CompScreen final : public juce::Component, private juce::Timer {
public:
    CompScreen(Blk73Processor&, ReadoutHooks*);
    ~CompScreen() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void visibilityChanged() override { updatePolling(); }
    void parentHierarchyChanged() override { updatePolling(); }

    // One meter refresh (the timer calls it at 30 Hz); returns true when the display changed.
    bool poll();
    bool isPolling() const { return isTimerRunning(); }
    float shownGrDb() const { return gr.level; }
    float shownInDbu() const { return in.level; }
    float outputDbu(float inDbu) const; // the transfer function as drawn

    static constexpr float kLoDbu = -40.0f, kHiDbu = 20.0f; // transfer-curve and meter span
    static constexpr int kHistory = 120;                     // 4 s at 30 Hz
    juce::Rectangle<float> graph, history, meters, readout, status;
    ParamControl thresh, ratio;

private:
    struct Meter {
        float level = -120.0f, peak = -120.0f, holdLeft = 0.0f;
        void update(float target, float floor, float dt);
    };
    void timerCallback() override { poll(); }
    void updatePolling();
    float threshDbu() const;
    float ratioValue() const;
    juce::Point<float> graphPoint(float inDbu, float outDbu) const;

    Blk73Processor& proc;
    ReadoutHooks* hooks;
    Meter in, out, gr;
    Blk73Processor::MeterReading latest { -120.0f, -120.0f, 0.0f };
    std::array<float, kHistory> grHistory {};
    int historyHead = 0;
    juce::Array<float> settings;
    bool dragging = false;
    juce::Point<float> last;
};

// Small engraved-style read-out shown next to the control under the pointer.
class Readout final : public juce::Component {
public:
    Readout();
    void showFor(juce::Component& target, const juce::RangedAudioParameter&);
    void paint(juce::Graphics&) override;
    juce::String text;
};

// Tray with the modern extras (Mix, Auto Gain, Quality, EQ curve). Closed by default.
class Drawer final : public juce::Component {
public:
    Drawer(Blk73Processor&, ReadoutHooks*);
    void setOpen(bool open, bool animate);
    bool isOpen() const { return open; }
    juce::Rectangle<int> boundsFor(bool open) const;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool hitTest(int x, int y) override;
    void mouseUp(const juce::MouseEvent&) override;

    static constexpr int handleH = 22, trayH = 150, trayW = 560;
    StripKnob mix, quality;
    LampButton autoGain;
    CurveView curve;

private:
    bool open = false;
};

} // namespace blk73::ui

class Blk73Editor final : public juce::AudioProcessorEditor {
public:
    explicit Blk73Editor(Blk73Processor&);
    ~Blk73Editor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

    static constexpr int kBaseW = 1100, kBaseH = 700;

    struct Content final : public juce::Component {
        Content();
        void paint(juce::Graphics&) override;
        juce::Image plate;
    };

    Content content;
    blk73::ui::ReadoutHooks hooks;
    blk73::ui::StripKnob gain;
    blk73::ui::LampButton mic, phase;
    blk73::ui::ConcentricKnob high, mid, low;
    blk73::ui::LampButton eqIn;
    blk73::ui::StripKnob output;
    blk73::ui::CompScreen screen;
    blk73::ui::ConcentricKnob compThresh, compRecovery; // ratio ring / threshold cap, recovery ring / makeup cap
    blk73::ui::LampButton compIn, compFast;
    blk73::ui::Drawer drawer;
    blk73::ui::Readout readout;
};
