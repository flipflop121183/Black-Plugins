#pragma once
#include "PluginProcessor.h"
#include "ui/Controls.h"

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

    static constexpr int kBaseW = 1100, kBaseH = 360;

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
    blk73::ui::Drawer drawer;
    blk73::ui::Readout readout;

private:
    Blk73Processor& proc;
};
