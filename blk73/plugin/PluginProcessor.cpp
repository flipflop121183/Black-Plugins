#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

Blk73Processor::Blk73Processor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", AudioChannelSet::stereo(), true)
                         .withOutput("Output", AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "BLK73", blk73::createParameterLayout())
{
    const char* names[] = { blk73::ids::gain, blk73::ids::input, blk73::ids::hpf, blk73::ids::lowFreq,
                            blk73::ids::lowGain, blk73::ids::midFreq, blk73::ids::midGain, blk73::ids::highGain,
                            blk73::ids::eqIn, blk73::ids::phase, blk73::ids::output, blk73::ids::mix,
                            blk73::ids::autoGain, blk73::ids::quality };
    for (int i = 0; i < 14; ++i) {
        p[i] = apvts.getRawParameterValue(names[i]);
        jassert(p[i] != nullptr);
    }
}

bool Blk73Processor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

blk73::ChannelParams Blk73Processor::readParams() const
{
    blk73::ChannelParams c;
    c.gainDb = blk73::kGainMinDb + blk73::kGainStepDb * (float) (int) p[kGain]->load();
    c.mic = p[kInput]->load() > 0.5f;
    c.hpfIdx = (int) p[kHpf]->load();
    c.lowIdx = (int) p[kLowF]->load();
    c.lowDb = p[kLowG]->load();
    c.midIdx = (int) p[kMidF]->load();
    c.midDb = p[kMidG]->load();
    c.highDb = p[kHigh]->load();
    c.eqIn = p[kEqIn]->load() > 0.5f;
    c.autoGain = p[kAuto]->load() > 0.5f;
    return c;
}

void Blk73Processor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    baseRate = sampleRate;
    maxBlock = jmax(1, samplesPerBlock);
    const auto numCh = (size_t) jmax(1, getTotalNumOutputChannels());

    for (int q = 0; q < kQualities; ++q) {
        oversamplers[(size_t) q] = std::make_unique<dsp::Oversampling<float>>(
            numCh, (size_t) (q + 1), dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversamplers[(size_t) q]->initProcessing((size_t) maxBlock);
    }

    dsp::ProcessSpec spec { sampleRate, (uint32) maxBlock, (uint32) numCh };
    mixer.prepare(spec);
    mixer.setMixingRule(dsp::DryWetMixingRule::linear);
    // Start at the saved mix (the reset in activateQuality snaps to it) instead of gliding from 100 %.
    mixer.setWetMixProportion(p[kMix]->load() / 100.0f);

    outGain.reset(sampleRate, 0.02);
    phaseSign.reset(sampleRate, 0.01);
    outGain.setCurrentAndTargetValue(Decibels::decibelsToGain(p[kOut]->load()));
    phaseSign.setCurrentAndTargetValue(p[kPhase]->load() > 0.5f ? -1.0f : 1.0f);

    activeQuality = -1;
    activateQuality((int) p[kQual]->load());
}

void Blk73Processor::activateQuality(int q)
{
    q = jlimit(0, kQualities - 1, q);
    if (q == activeQuality)
        return;
    activeQuality = q;
    auto& os = *oversamplers[(size_t) q];
    os.reset();
    const double rate = baseRate * (double) os.getOversamplingFactor();
    const auto params = readParams();
    for (auto& c : channels) {
        c.prepare(rate);
        c.setParams(params);
        c.snapParams();
    }
    const int latency = (int) std::lround(os.getLatencyInSamples());
    mixer.reset();
    mixer.setWetLatency((float) latency);
    setLatencySamples(latency);
}

void Blk73Processor::processBlock(AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int numCh = jmin(buffer.getNumChannels(), (int) channels.size());
    const int n = buffer.getNumSamples();
    if (n == 0 || numCh == 0)
        return;

    activateQuality((int) p[kQual]->load());
    const auto params = readParams();
    for (auto& c : channels)
        c.setParams(params);

    mixer.setWetMixProportion(p[kMix]->load() / 100.0f);
    outGain.setTargetValue(Decibels::decibelsToGain(p[kOut]->load()));
    phaseSign.setTargetValue(p[kPhase]->load() > 0.5f ? -1.0f : 1.0f);

    // Hosts may send blocks larger than announced: work in slices of at most maxBlock.
    for (int start = 0; start < n; start += maxBlock) {
        const int len = jmin(maxBlock, n - start);
        dsp::AudioBlock<float> block(buffer.getArrayOfWritePointers(), (size_t) numCh, (size_t) start, (size_t) len);

        mixer.pushDrySamples(block);
        auto up = oversamplers[(size_t) activeQuality]->processSamplesUp(block);
        for (int ch = 0; ch < numCh; ++ch)
            channels[(size_t) ch].process(up.getChannelPointer((size_t) ch), (int) up.getNumSamples());
        oversamplers[(size_t) activeQuality]->processSamplesDown(block);
        mixer.mixWetSamples(block);

        for (int i = 0; i < len; ++i) {
            const float g = outGain.getNextValue() * phaseSign.getNextValue();
            for (int ch = 0; ch < numCh; ++ch)
                block.getChannelPointer((size_t) ch)[i] *= g;
        }
    }

    for (int ch = numCh; ch < buffer.getNumChannels(); ++ch)
        buffer.clear(ch, 0, n);
}

double Blk73Processor::eqMagnitudeDb(double hz) const
{
    blk73::Eq eq;
    eq.prepare(192000.0);
    const auto c = readParams();
    eq.setEnabled(c.eqIn);
    eq.setHpf(c.hpfIdx);
    eq.setLow(c.lowIdx, c.lowDb);
    eq.setMid(c.midIdx, c.midDb);
    eq.setHigh(c.highDb);
    return eq.magnitudeDb(hz);
}

void Blk73Processor::getStateInformation(MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary(*xml, destData);
}

void Blk73Processor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType()))
            apvts.replaceState(ValueTree::fromXml(*xml));
}

AudioProcessorEditor* Blk73Processor::createEditor() { return new Blk73Editor(*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Blk73Processor(); }
