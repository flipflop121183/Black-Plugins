// Headless tests for the BLK-73 processor: host-facing behaviour the DSP tests cannot see.
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include <cstdio>
#include <random>

using namespace juce;

static int failures = 0;
#define EXPECT(cond) do { if (!(cond)) { std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static void setParam(Blk73Processor& p, const char* id, float plainValue) {
    auto* prm = p.apvts.getParameter(id);
    prm->setValueNotifyingHost(prm->convertTo0to1(plainValue));
}

static AudioBuffer<float> noise(int ch, int n, unsigned seed) {
    AudioBuffer<float> b(ch, n);
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> d(-0.5f, 0.5f);
    for (int c = 0; c < ch; ++c)
        for (int i = 0; i < n; ++i) b.setSample(c, i, d(rng));
    return b;
}

static void configure(Blk73Processor& p) {
    setParam(p, blk73::ids::gain, 8.0f);      // +20 dB
    setParam(p, blk73::ids::input, 1.0f);     // Mic
    setParam(p, blk73::ids::hpf, 2.0f);
    setParam(p, blk73::ids::lowFreq, 2.0f);
    setParam(p, blk73::ids::lowGain, 8.0f);
    setParam(p, blk73::ids::midFreq, 3.0f);
    setParam(p, blk73::ids::midGain, -6.0f);
    setParam(p, blk73::ids::highGain, 5.0f);
    setParam(p, blk73::ids::mix, 70.0f);
}

// Process `in` in blocks whose sizes come from `sizes` (cycled).
static AudioBuffer<float> render(Blk73Processor& p, const AudioBuffer<float>& in, const std::vector<int>& sizes) {
    AudioBuffer<float> out(in);
    MidiBuffer midi;
    int pos = 0, k = 0;
    while (pos < out.getNumSamples()) {
        const int len = jmin(sizes[(size_t) (k++ % (int) sizes.size())], out.getNumSamples() - pos);
        AudioBuffer<float> view(out.getArrayOfWritePointers(), out.getNumChannels(), pos, len);
        p.processBlock(view, midi);
        pos += len;
    }
    return out;
}

static void block_size_invariance() {
    const auto in = noise(2, 44100, 7);
    Blk73Processor a, b;
    configure(a); configure(b);
    a.prepareToPlay(44100.0, 512);
    b.prepareToPlay(44100.0, 512);
    const auto ra = render(a, in, { 512 });
    const auto rb = render(b, in, { 1, 7, 333, 512, 1000, 64, 2 }); // includes a block larger than announced
    float maxDiff = 0;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < in.getNumSamples(); ++i)
            maxDiff = jmax(maxDiff, std::abs(ra.getSample(c, i) - rb.getSample(c, i)));
    std::printf("  block-size max diff %g\n", (double) maxDiff);
    EXPECT(maxDiff < 1e-4f);
}

static void quality_switch_is_safe() {
    Blk73Processor p;
    configure(p);
    p.prepareToPlay(48000.0, 256);
    const auto in = noise(2, 256, 3);
    MidiBuffer midi;
    bool finite = true;
    int lastLatency = -1;
    for (int blk = 0; blk < 300; ++blk) {
        if (blk % 50 == 0) setParam(p, blk73::ids::quality, (float) ((blk / 50) % 3));
        AudioBuffer<float> b(in);
        p.processBlock(b, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < b.getNumSamples(); ++i)
                finite = finite && std::isfinite(b.getSample(c, i)) && std::abs(b.getSample(c, i)) < 16.0f;
        if (blk % 50 == 1) { EXPECT(p.getLatencySamples() > 0); lastLatency = p.getLatencySamples(); }
    }
    EXPECT(finite);
    EXPECT(lastLatency > 0);
}

static AudioBuffer<float> sine(int ch, int n, double hz, double sr, float amp) {
    AudioBuffer<float> b(ch, n);
    for (int c = 0; c < ch; ++c)
        for (int i = 0; i < n; ++i)
            b.setSample(c, i, amp * (float) std::sin(2.0 * MathConstants<double>::pi * hz * i / sr));
    return b;
}

static float peakFrom(const AudioBuffer<float>& b, int from) {
    float p = 0;
    for (int i = from; i < b.getNumSamples(); ++i) p = jmax(p, std::abs(b.getSample(0, i)));
    return p;
}

static void zero_mix_removes_processing() {
    // Mix 0 %: heavy drive (+30 dB, Mic, EQ boosts) must be completely gone from the output.
    Blk73Processor p;
    configure(p);
    setParam(p, blk73::ids::gain, 10.0f);
    setParam(p, blk73::ids::mix, 0.0f);
    p.prepareToPlay(44100.0, 512);
    for (double hz : { 100.0, 1000.0, 10000.0 }) {
        const auto out = render(p, sine(2, 44100, hz, 44100.0, 0.25f), { 512 });
        const float db = Decibels::gainToDecibels(peakFrom(out, 22050) / 0.25f);
        std::printf("  mix 0 %%, %.0f Hz: %.2f dB\n", hz, (double) db);
        EXPECT(std::abs(db) < 0.2f);
    }
}

static void partial_mix_is_flat_to_18k() {
    // Dry and wet must be phase-matched: 50 % mix may not comb-filter the top octave.
    for (int q = 0; q < 3; ++q) {
        for (double hz : { 15000.0, 18000.0 }) {
            float level[2] {};
            for (int m = 0; m < 2; ++m) {
                Blk73Processor p;
                setParam(p, blk73::ids::eqIn, 0.0f);
                setParam(p, blk73::ids::quality, (float) q);
                setParam(p, blk73::ids::mix, m == 0 ? 50.0f : 100.0f);
                p.prepareToPlay(44100.0, 512);
                level[m] = peakFrom(render(p, sine(2, 44100, hz, 44100.0, 0.03f), { 512 }), 22050);
            }
            const float diff = Decibels::gainToDecibels(level[0] / level[1]);
            std::printf("  %dx %.0f Hz: 50%% vs 100%% mix %.2f dB\n", 2 << q, hz, (double) diff);
            EXPECT(std::abs(diff) < 0.5f);
        }
    }
}

static void quality_switch_does_not_click() {
    Blk73Processor p;
    p.prepareToPlay(48000.0, 256);
    const int blocks = 80, n = 256 * blocks;
    auto buf = sine(2, n, 440.0, 48000.0, 0.25f);
    MidiBuffer midi;
    for (int b = 0; b < blocks; ++b) {
        if (b == 40) setParam(p, blk73::ids::quality, 0.0f); // 4x -> 2x
        if (b == 60) setParam(p, blk73::ids::quality, 2.0f); // 2x -> 8x
        AudioBuffer<float> view(buf.getArrayOfWritePointers(), 2, b * 256, 256);
        p.processBlock(view, midi);
    }
    const auto jump = [&](int from, int to) {
        float m = 0;
        for (int i = from; i < to; ++i) m = jmax(m, std::abs(buf.getSample(0, i) - buf.getSample(0, i - 1)));
        return m;
    };
    const float steady = jump(256 * 20, 256 * 40);
    const float atSwitches = jmax(jump(256 * 40, 256 * 50), jump(256 * 60, 256 * 70));
    std::printf("  quality switch jump %.4f vs steady %.4f\n", (double) atSwitches, (double) steady);
    EXPECT(atSwitches < 1.5f * steady);
}

static void wet_is_time_aligned_with_dry() {
    // Neutral settings at low level: the wet path is near-linear, so 50 % mix must not comb-filter.
    Blk73Processor p;
    setParam(p, blk73::ids::eqIn, 0.0f);
    setParam(p, blk73::ids::mix, 50.0f);
    p.prepareToPlay(44100.0, 512);
    AudioBuffer<float> in(2, 44100);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < in.getNumSamples(); ++i)
            in.setSample(c, i, 0.03f * (float) std::sin(2.0 * MathConstants<double>::pi * 5000.0 * i / 44100.0));
    const auto out = render(p, in, { 512 });
    float peak = 0;
    for (int i = 22050; i < 44100; ++i) peak = jmax(peak, std::abs(out.getSample(0, i)));
    std::printf("  50%% mix 5 kHz level %.2f dB\n", (double) Decibels::gainToDecibels(peak / 0.03f));
    EXPECT(std::abs(Decibels::gainToDecibels(peak / 0.03f)) < 0.5f);
}

static void all_sample_rates_run() {
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 }) {
        Blk73Processor p;
        configure(p);
        setParam(p, blk73::ids::quality, 2.0f); // 8x: worst case
        p.prepareToPlay(sr, 128);
        const auto out = render(p, noise(2, 4096, 5), { 128 });
        bool finite = true;
        for (int i = 0; i < out.getNumSamples(); ++i) finite = finite && std::isfinite(out.getSample(1, i));
        EXPECT(finite);
    }
}

static void layouts() {
    Blk73Processor p;
    AudioProcessor::BusesLayout mono, stereo, surround, mismatch;
    mono.inputBuses.add(AudioChannelSet::mono()); mono.outputBuses.add(AudioChannelSet::mono());
    stereo.inputBuses.add(AudioChannelSet::stereo()); stereo.outputBuses.add(AudioChannelSet::stereo());
    surround.inputBuses.add(AudioChannelSet::create5point1()); surround.outputBuses.add(AudioChannelSet::create5point1());
    mismatch.inputBuses.add(AudioChannelSet::mono()); mismatch.outputBuses.add(AudioChannelSet::stereo());
    EXPECT(p.isBusesLayoutSupported(mono));
    EXPECT(p.isBusesLayoutSupported(stereo));
    EXPECT(!p.isBusesLayoutSupported(surround));
    EXPECT(!p.isBusesLayoutSupported(mismatch));
}

static void state_round_trip() {
    Blk73Processor a, b;
    configure(a);
    MemoryBlock m;
    a.getStateInformation(m);
    b.setStateInformation(m.getData(), (int) m.getSize());
    for (auto* prm : a.getParameters()) {
        auto* other = b.getParameters()[prm->getParameterIndex()];
        EXPECT(std::abs(prm->getValue() - other->getValue()) < 1e-6f);
    }
}

static void editor_renders_and_resizes() {
    // Renders the editor (and, with BLK73_SNAPSHOT=<file.png>, saves it for review).
    Blk73Processor p;
    configure(p);
    std::unique_ptr<AudioProcessorEditor> ed(p.createEditor());
    EXPECT(ed->getWidth() == Blk73Editor::kBaseW && ed->getHeight() == Blk73Editor::kBaseH);
    ed->setSize(Blk73Editor::kBaseW * 3 / 2, Blk73Editor::kBaseH * 3 / 2);
    EXPECT(ed->getWidth() == Blk73Editor::kBaseW * 3 / 2);
    ed->setSize(Blk73Editor::kBaseW, Blk73Editor::kBaseH);
    const auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 2.0f);
    EXPECT(img.isValid());
    if (auto* path = std::getenv("BLK73_SNAPSHOT")) {
        File f(String::fromUTF8(path));
        f.deleteFile();
        FileOutputStream os(f);
        PNGImageFormat().writeImageToStream(img, os);
    }
}

static void report_cpu() {
    // Not a pass/fail test: prints the realtime cost per stereo instance at each quality.
    for (int q = 0; q < 3; ++q) {
        Blk73Processor p;
        configure(p);
        setParam(p, blk73::ids::quality, (float) q);
        p.prepareToPlay(44100.0, 512);
        const auto in = noise(2, 512, 1);
        MidiBuffer midi;
        const int blocks = 44100 * 10 / 512;
        const auto t0 = Time::getHighResolutionTicks();
        for (int b = 0; b < blocks; ++b) { AudioBuffer<float> buf(in); p.processBlock(buf, midi); }
        const double secs = Time::highResolutionTicksToSeconds(Time::getHighResolutionTicks() - t0);
        std::printf("  %dx: %.2f %% of one core per stereo instance (10 s of audio in %.3f s)\n",
                    2 << q, secs / 10.0 * 100.0, secs);
    }
}

static void tail_length_covers_ringing() {
    // After an impulse, everything past the reported tail must be 60 dB below the peak.
    Blk73Processor p;
    configure(p);
    setParam(p, blk73::ids::lowFreq, 1.0f);   // 35 Hz resonant shelf: the longest ringer
    setParam(p, blk73::ids::lowGain, 16.0f);
    setParam(p, blk73::ids::mix, 100.0f);
    p.prepareToPlay(44100.0, 512);
    const double tail = p.getTailLengthSeconds();
    EXPECT(tail > 0.0);
    AudioBuffer<float> b(2, 44100 * 2);
    b.clear();
    b.setSample(0, 0, 0.5f); b.setSample(1, 0, 0.5f);
    const auto out = render(p, b, { 512 });
    float peak = 0, after = 0;
    const int tailEnd = p.getLatencySamples() + (int) std::ceil(tail * 44100.0);
    for (int i = 0; i < out.getNumSamples(); ++i) {
        const float v = std::abs(out.getSample(0, i));
        peak = jmax(peak, v);
        if (i >= tailEnd) after = jmax(after, v);
    }
    std::printf("  tail %.2f s, residual after tail %.1f dB\n", tail,
                (double) Decibels::gainToDecibels(after / peak, -200.0f));
    EXPECT(after < peak * 1e-3f);
}

int main() {
    ScopedJuceInitialiser_GUI juce;
    struct { const char* name; void (*fn)(); } tests[] = {
        { "block_size_invariance", block_size_invariance },
        { "quality_switch_is_safe", quality_switch_is_safe },
        { "zero_mix_removes_processing", zero_mix_removes_processing },
        { "partial_mix_is_flat_to_18k", partial_mix_is_flat_to_18k },
        { "quality_switch_does_not_click", quality_switch_does_not_click },
        { "wet_is_time_aligned_with_dry", wet_is_time_aligned_with_dry },
        { "all_sample_rates_run", all_sample_rates_run },
        { "layouts", layouts },
        { "state_round_trip", state_round_trip },
        { "editor_renders_and_resizes", editor_renders_and_resizes },
        { "tail_length_covers_ringing", tail_length_covers_ringing },
        { "report_cpu", report_cpu },
    };
    for (auto& t : tests) {
        const int before = failures;
        t.fn();
        std::printf("%s %s\n", failures == before ? "PASS" : "FAIL", t.name);
    }
    std::printf("%d failed checks\n", failures);
    return failures == 0 ? 0 : 1;
}
