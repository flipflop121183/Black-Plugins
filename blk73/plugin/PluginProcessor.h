#pragma once
#include "Parameters.h"
#include <Channel.h>
#include <array>
#include <juce_dsp/juce_dsp.h>

class Blk73Processor final : public juce::AudioProcessor {
public:
    Blk73Processor();
    ~Blk73Processor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "BLK-73"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    // The 35 Hz resonant shelf, transformer flux integrators and DC blockers ring after the input
    // stops; 0.5 s keeps everything past the tail more than 60 dB down (tail_length_covers_ringing).
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // EQ of the current settings, for the editor's curve (message thread). Build once per paint.
    blk73::Eq currentEq(double sampleRate) const;
    double eqMagnitudeDb(double hz) const { return currentEq(192000.0).magnitudeDb(hz); }

private:
    static constexpr int kQualities = 3; // 2x, 4x, 8x
    blk73::ChannelParams readParams() const;
    void activateQuality(int q);

    // Wet and dry each get their own oversampler of the same kind: the dry signal takes the
    // identical up/down filter pass, so the two are phase-matched at every frequency and partial
    // Mix never comb-filters the top octave.
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, kQualities> oversamplers, dryOversamplers;
    std::array<blk73::Channel, 2> channels;
    juce::AudioBuffer<float> dryBuffer;
    juce::SmoothedValue<float> outGain, phaseSign, wetMix;
    juce::SmoothedValue<float> qualityFade; // fades the output out and back in around a Quality swap
    double baseRate = 44100.0;
    int maxBlock = 512, activeQuality = -1;

    std::atomic<float>* p[14] {};
    enum PIdx { kGain, kInput, kHpf, kLowF, kLowG, kMidF, kMidG, kHigh, kEqIn, kPhase, kOut, kMix, kAuto, kQual };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Blk73Processor)
};
