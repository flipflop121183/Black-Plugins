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
                            blk73::ids::autoGain, blk73::ids::quality, blk73::ids::compIn,
                            blk73::ids::compThresh, blk73::ids::compRatio, blk73::ids::compFast,
                            blk73::ids::compRec, blk73::ids::compMakeup };
    static_assert(std::size(names) == kNumParams);
    for (int i = 0; i < kNumParams; ++i) {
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

blk73::CompParams Blk73Processor::readCompParams() const
{
    blk73::CompParams c;
    c.in = p[kCompIn]->load() > 0.5f;
    c.threshDb = p[kCompThr]->load();
    c.ratioIdx = (int) p[kCompRatio]->load();
    c.fast = p[kCompFast]->load() > 0.5f;
    c.recIdx = (int) p[kCompRec]->load();
    c.makeupDb = p[kCompMakeup]->load();
    return c;
}

void Blk73Processor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    baseRate = sampleRate;
    maxBlock = jmax(1, samplesPerBlock);
    const auto numCh = (size_t) jmax(1, getTotalNumOutputChannels());

    for (auto* set : { &oversamplers, &dryOversamplers })
        for (int q = 0; q < kQualities; ++q) {
            (*set)[(size_t) q] = std::make_unique<dsp::Oversampling<float>>(
                numCh, (size_t) (q + 1), dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
            (*set)[(size_t) q]->initProcessing((size_t) maxBlock);
        }
    dryBuffer.setSize((int) numCh, maxBlock);

    // Start at the saved values instead of gliding from defaults.
    wetMix.reset(sampleRate, 0.02);
    wetMix.setCurrentAndTargetValue(p[kMix]->load() / 100.0f);
    qualityFade.reset(sampleRate, 0.005);
    qualityFade.setCurrentAndTargetValue(1.0f);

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
    dryOversamplers[(size_t) q]->reset();
    const double rate = baseRate * (double) os.getOversamplingFactor();
    const auto params = readParams();
    for (auto& c : channels) {
        c.prepare(rate);
        c.setParams(params);
        c.snapParams();
    }
    comp.prepare(rate);
    comp.setParams(readCompParams());
    comp.snapParams();
    setLatencySamples((int) std::lround(os.getLatencyInSamples()));
}

void Blk73Processor::processBlock(AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int numCh = jmin(buffer.getNumChannels(), (int) channels.size());
    const int n = buffer.getNumSamples();
    if (n == 0 || numCh == 0)
        return;

    // Quality change: fade out (5 ms), swap and reset the chain while silent, fade back in.
    const int requestedQuality = jlimit(0, kQualities - 1, (int) p[kQual]->load());
    if (requestedQuality != activeQuality) {
        if (qualityFade.getCurrentValue() <= 0.0f && !qualityFade.isSmoothing()) {
            activateQuality(requestedQuality);
            qualityFade.setTargetValue(1.0f);
        } else {
            qualityFade.setTargetValue(0.0f);
        }
    } else {
        qualityFade.setTargetValue(1.0f);
    }

    const auto params = readParams();
    for (auto& c : channels)
        c.setParams(params);
    comp.setParams(readCompParams());
    float inPk = -120.0f, outPk = -120.0f, grPk = 0.0f;

    wetMix.setTargetValue(p[kMix]->load() / 100.0f);
    outGain.setTargetValue(Decibels::decibelsToGain(p[kOut]->load()));
    phaseSign.setTargetValue(p[kPhase]->load() > 0.5f ? -1.0f : 1.0f);

    // Hosts may send blocks larger than announced: work in slices of at most maxBlock.
    for (int start = 0; start < n; start += maxBlock) {
        const int len = jmin(maxBlock, n - start);
        dsp::AudioBlock<float> block(buffer.getArrayOfWritePointers(), (size_t) numCh, (size_t) start, (size_t) len);

        // Dry: the same up/down filter pass with no processing in between.
        dsp::AudioBlock<float> dry(dryBuffer.getArrayOfWritePointers(), (size_t) numCh, 0, (size_t) len);
        dry.copyFrom(block);
        dryOversamplers[(size_t) activeQuality]->processSamplesUp(dry);
        dryOversamplers[(size_t) activeQuality]->processSamplesDown(dry);

        // Wet.
        auto up = oversamplers[(size_t) activeQuality]->processSamplesUp(block);
        for (int ch = 0; ch < numCh; ++ch)
            channels[(size_t) ch].process(up.getChannelPointer((size_t) ch), (int) up.getNumSamples());
        comp.process(up.getChannelPointer(0), numCh > 1 ? up.getChannelPointer(1) : nullptr, (int) up.getNumSamples());
        inPk = jmax(inPk, comp.lastInPeakDb());
        outPk = jmax(outPk, comp.lastOutPeakDb());
        grPk = jmax(grPk, comp.lastGrDb());
        oversamplers[(size_t) activeQuality]->processSamplesDown(block);

        for (int i = 0; i < len; ++i) {
            const float m = wetMix.getNextValue();
            const float g = outGain.getNextValue() * phaseSign.getNextValue() * qualityFade.getNextValue();
            for (int ch = 0; ch < numCh; ++ch) {
                float* w = block.getChannelPointer((size_t) ch);
                const float d = dry.getChannelPointer((size_t) ch)[i];
                w[i] = (d + (w[i] - d) * m) * g;
            }
        }
    }

    for (int ch = numCh; ch < buffer.getNumChannels(); ++ch)
        buffer.clear(ch, 0, n);

    publishMeters(inPk, outPk, grPk);
}

namespace {
// Lock-free running maximum: the audio thread never waits on the editor.
void foldMax(std::atomic<float>& a, float v)
{
    float cur = a.load(std::memory_order_relaxed);
    while (v > cur && !a.compare_exchange_weak(cur, v, std::memory_order_relaxed)) {}
}
} // namespace

void Blk73Processor::publishMeters(float inDb, float outDb, float grDb)
{
    foldMax(meterInDb, inDb);
    foldMax(meterOutDb, outDb);
    foldMax(meterGrDb, grDb);
    meterBlocks.fetch_add(1, std::memory_order_release);
}

std::optional<Blk73Processor::MeterReading> Blk73Processor::takeMeters()
{
    const auto blocks = meterBlocks.load(std::memory_order_acquire);
    if (blocks == meterBlocksTaken) return std::nullopt;
    meterBlocksTaken = blocks;
    // Take and reset in one step each, so a peak published meanwhile is kept for the next take.
    return MeterReading { meterInDb.exchange(-120.0f, std::memory_order_relaxed),
                          meterOutDb.exchange(-120.0f, std::memory_order_relaxed),
                          meterGrDb.exchange(0.0f, std::memory_order_relaxed) };
}

blk73::Eq Blk73Processor::currentEq(double sampleRate) const
{
    blk73::Eq eq;
    eq.prepare(sampleRate);
    const auto c = readParams();
    eq.setEnabled(c.eqIn);
    eq.setHpf(c.hpfIdx);
    eq.setLow(c.lowIdx, c.lowDb);
    eq.setMid(c.midIdx, c.midDb);
    eq.setHigh(c.highDb);
    return eq;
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
