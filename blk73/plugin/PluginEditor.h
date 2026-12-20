#pragma once
#include "LookAndFeel.h"
#include "PluginProcessor.h"

namespace blk73::ui {

// A rotary control with its title above and live value text below.
class Knob final : public juce::Component {
public:
    Knob(juce::AudioProcessorValueTreeState& state, const char* paramId, juce::String title, const char* style = "");
    void resized() override;
    void paint(juce::Graphics&) override;
    juce::Slider slider;

private:
    juce::String title;
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// The EQ curve: HPF + shelves + bell, exactly as the DSP computes it.
class CurveView final : public juce::Component, private juce::Timer {
public:
    explicit CurveView(Blk73Processor& p);
    void paint(juce::Graphics&) override;

private:
    void timerCallback() override;
    Blk73Processor& proc;
    juce::Array<float> snapshot;
};

} // namespace blk73::ui

class Blk73Editor final : public juce::AudioProcessorEditor {
public:
    explicit Blk73Editor(Blk73Processor&);
    ~Blk73Editor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

    static constexpr int kBaseW = 960, kBaseH = 400;

private:
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    struct Content final : public juce::Component {
        void paint(juce::Graphics&) override;
    };

    juce::ToggleButton& addToggle(juce::ToggleButton& b, const char* id, const char* text);

    Blk73Processor& proc;
    blk73::ui::LookAndFeel lnf;
    Content content;
    blk73::ui::Knob gain, hpf, lowFreq, lowGain, midFreq, midGain, highGain, output, mix;
    blk73::ui::CurveView curve;
    juce::ToggleButton micBtn, autoBtn, eqInBtn, phaseBtn;
    juce::ComboBox quality;
    std::vector<std::unique_ptr<ButtonAtt>> buttonAtts;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> qualityAtt;
};
