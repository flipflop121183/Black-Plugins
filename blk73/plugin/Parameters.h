#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace blk73::ids {
inline constexpr const char* gain     = "gain";
inline constexpr const char* input    = "input";     // Line / Mic
inline constexpr const char* hpf      = "hpf";
inline constexpr const char* lowFreq  = "lowFreq";
inline constexpr const char* lowGain  = "lowGain";
inline constexpr const char* midFreq  = "midFreq";
inline constexpr const char* midGain  = "midGain";
inline constexpr const char* highGain = "highGain";
inline constexpr const char* eqIn     = "eqIn";
inline constexpr const char* phase    = "phase";
inline constexpr const char* output   = "output";
inline constexpr const char* mix      = "mix";
inline constexpr const char* autoGain = "autoGain";
inline constexpr const char* quality  = "quality";
inline constexpr const char* compIn     = "compIn";
inline constexpr const char* compThresh = "compThresh";
inline constexpr const char* compRatio  = "compRatio";
inline constexpr const char* compFast   = "compFast";
inline constexpr const char* compRec    = "compRec";
inline constexpr const char* compMakeup = "compMakeup";
} // namespace blk73::ids

namespace blk73 {

inline constexpr float kGainMinDb = -20.0f, kGainStepDb = 5.0f;
inline constexpr int kGainSteps = 11; // −20 .. +30

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    const auto pid = [](const char* id) { return ParameterID { id, 1 }; };
    const auto db = AudioParameterFloatAttributes().withLabel("dB");

    StringArray gains;
    for (int i = 0; i < kGainSteps; ++i) {
        const int v = (int) (kGainMinDb + kGainStepDb * (float) i);
        gains.add((v > 0 ? "+" : "") + String(v) + " dB");
    }
    l.add(std::make_unique<AudioParameterChoice>(pid(ids::gain), "Gain", gains, 4));
    l.add(std::make_unique<AudioParameterChoice>(pid(ids::input), "Input", StringArray { "Line", "Mic" }, 0));
    l.add(std::make_unique<AudioParameterChoice>(pid(ids::hpf), "High Pass",
        StringArray { "Off", "50 Hz", "80 Hz", "160 Hz", "300 Hz" }, 0));
    l.add(std::make_unique<AudioParameterChoice>(pid(ids::lowFreq), "Low Freq",
        StringArray { "Off", "35 Hz", "60 Hz", "110 Hz", "220 Hz" }, 0));
    l.add(std::make_unique<AudioParameterFloat>(pid(ids::lowGain), "Low Gain",
        NormalisableRange<float>(-16.0f, 16.0f, 0.1f), 0.0f, db));
    l.add(std::make_unique<AudioParameterChoice>(pid(ids::midFreq), "Mid Freq",
        StringArray { "Off", "360 Hz", "700 Hz", "1.6 kHz", "3.2 kHz", "4.8 kHz", "7.2 kHz" }, 0));
    l.add(std::make_unique<AudioParameterFloat>(pid(ids::midGain), "Mid Gain",
        NormalisableRange<float>(-18.0f, 18.0f, 0.1f), 0.0f, db));
    l.add(std::make_unique<AudioParameterFloat>(pid(ids::highGain), "High Gain (12 kHz)",
        NormalisableRange<float>(-16.0f, 16.0f, 0.1f), 0.0f, db));
    l.add(std::make_unique<AudioParameterBool>(pid(ids::eqIn), "EQ In", true));
    l.add(std::make_unique<AudioParameterBool>(pid(ids::phase), "Phase Invert", false));
    l.add(std::make_unique<AudioParameterFloat>(pid(ids::output), "Output",
        NormalisableRange<float>(-24.0f, 12.0f, 0.1f), 0.0f, db));
    l.add(std::make_unique<AudioParameterFloat>(pid(ids::mix), "Mix",
        NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f, AudioParameterFloatAttributes().withLabel("%")));
    l.add(std::make_unique<AudioParameterBool>(pid(ids::autoGain), "Auto Gain", false));
    l.add(std::make_unique<AudioParameterChoice>(pid(ids::quality), "Quality",
        StringArray { "2x", "4x", "8x" }, 1));

    // Compressor (after the channel). Off by default, so older sessions sound unchanged.
    l.add(std::make_unique<AudioParameterBool>(pid(ids::compIn), "Comp In", false));
    l.add(std::make_unique<AudioParameterFloat>(pid(ids::compThresh), "Comp Threshold",
        NormalisableRange<float>(-30.0f, 10.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withLabel("dBu")));
    l.add(std::make_unique<AudioParameterChoice>(pid(ids::compRatio), "Comp Ratio",
        StringArray { "1.5:1", "2:1", "3:1", "4:1", "6:1" }, 1));
    l.add(std::make_unique<AudioParameterBool>(pid(ids::compFast), "Comp Fast Attack", false));
    l.add(std::make_unique<AudioParameterChoice>(pid(ids::compRec), "Comp Recovery",
        StringArray { "100 ms", "400 ms", "800 ms", "1.5 s", "Auto" }, 1));
    l.add(std::make_unique<AudioParameterFloat>(pid(ids::compMakeup), "Comp Makeup",
        NormalisableRange<float>(0.0f, 20.0f, 0.1f), 0.0f, db));
    return l;
}

} // namespace blk73
