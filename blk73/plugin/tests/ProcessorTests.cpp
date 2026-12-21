// Headless tests for the BLK-73 processor: host-facing behaviour the DSP tests cannot see.
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include <cstdio>
#include <random>
#include <set>

using namespace juce;

static int failures = 0;
#define EXPECT(cond) do { if (!(cond)) { std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static void setParam(Blk73Processor& p, const char* id, float plainValue) {
    auto* prm = p.apvts.getParameter(id);
    prm->setValueNotifyingHost(prm->convertTo0to1(plainValue));
}

static float plainValue(Blk73Processor& p, const char* id) {
    auto* prm = p.apvts.getParameter(id);
    return prm->convertFrom0to1(prm->getValue());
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

static double rmsDb(const AudioBuffer<float>& b, int from) {
    double acc = 0;
    for (int i = from; i < b.getNumSamples(); ++i) acc += (double) b.getSample(0, i) * b.getSample(0, i);
    return 10.0 * std::log10(acc / (b.getNumSamples() - from) + 1e-30);
}

static void comp_compresses_and_meters() {
    Blk73Processor p;
    configure(p);
    setParam(p, blk73::ids::mix, 100.0f);
    setParam(p, blk73::ids::compThresh, -20.0f);
    setParam(p, blk73::ids::compRatio, 4.0f);   // 6:1
    p.prepareToPlay(44100.0, 512);
    const auto in = noise(2, 44100, 3);
    const auto dry = render(p, in, { 512 });
    const auto off = p.takeMeters();
    EXPECT(off.has_value() && off->grDb < 0.01f); // off: no reduction reported
    setParam(p, blk73::ids::compIn, 1.0f);
    const auto wet = render(p, in, { 512 });
    (void) p.takeMeters(); // drop the attack onset: measure the settled level
    render(p, noise(2, 512, 4), { 512 });
    const auto m = p.takeMeters();
    EXPECT(m.has_value());
    if (!m) return;
    std::printf("  comp in: %.1f dB quieter, meter GR %.1f dB, in %.1f dBFS, out %.1f dBFS\n",
                rmsDb(dry, 22050) - rmsDb(wet, 22050), (double) m->grDb, (double) m->inDb, (double) m->outDb);
    EXPECT(rmsDb(dry, 22050) - rmsDb(wet, 22050) > 6.0);
    EXPECT(m->grDb > 6.0f);
    EXPECT(m->outDb < m->inDb);
}

static void meters_keep_transients_between_polls() {
    // At 48 kHz with 128-sample blocks about twelve blocks run between two 30 Hz screen polls.
    // A transient in the first of them must still reach the meters.
    Blk73Processor p;
    setParam(p, blk73::ids::compIn, 1.0f);
    setParam(p, blk73::ids::compThresh, -20.0f);
    p.prepareToPlay(48000.0, 128);
    const auto silence = [](int n) { AudioBuffer<float> b(2, n); b.clear(); return b; }; // not zeroed by default
    render(p, silence(4800), { 128 }); // settle, then drain whatever it reported
    (void) p.takeMeters();
    AudioBuffer<float> burst(2, 128 * 12);
    burst.clear();
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < 64; ++i) burst.setSample(c, i, 0.5f * (float) std::sin(0.3 * i));
    render(p, burst, { 128 });
    const auto m = p.takeMeters();
    EXPECT(m.has_value());
    if (m) {
        std::printf("  after 12 blocks: in %.1f dBFS, out %.1f dBFS, GR %.1f dB\n", (double) m->inDb, (double) m->outDb,
                    (double) m->grDb);
        EXPECT(m->inDb > -12.0f);  // the burst, not the silence of the last block
        EXPECT(m->grDb > 1.0f);
    }
    EXPECT(!p.takeMeters().has_value()); // nothing new since: the screen keeps what it has
    render(p, silence(128), { 128 });
    const auto quiet = p.takeMeters();
    if (quiet) std::printf("  next block: in %.1f dBFS\n", (double) quiet->inDb);
    EXPECT(quiet.has_value() && quiet->inDb < -60.0f); // a taken peak does not linger
}

static void old_sessions_load_with_comp_off() {
    // A session saved before the compressor existed has no comp parameters: they must come up
    // at their defaults (Comp In off), whatever the instance was set to before.
    Blk73Processor p;
    configure(p);
    MemoryBlock state;
    p.getStateInformation(state);
    auto xml = AudioProcessor::getXmlFromBinary(state.getData(), (int) state.getSize());
    for (auto* child = xml->getFirstChildElement(); child != nullptr;) {
        auto* next = child->getNextElement();
        if (child->getStringAttribute("id").startsWith("comp")) xml->removeChildElement(child, true);
        child = next;
    }
    MemoryBlock old;
    AudioProcessor::copyXmlToBinary(*xml, old);
    Blk73Processor q;
    setParam(q, blk73::ids::compIn, 1.0f);
    setParam(q, blk73::ids::compThresh, -25.0f);
    q.setStateInformation(old.getData(), (int) old.getSize());
    EXPECT(plainValue(q, blk73::ids::compIn) < 0.5f);
    EXPECT(std::abs(plainValue(q, blk73::ids::compThresh)) < 1e-3f);
    EXPECT(std::abs(plainValue(q, blk73::ids::gain) - 8.0f) < 1e-3f); // the rest still loads
}

static void editor_renders_and_resizes() {
    // Renders the editor (and, with BLK73_SNAPSHOT=<file.png>, saves it for review;
    // BLK73_SNAPSHOT_OPEN=1 opens the extras drawer first).
    Blk73Processor p;
    configure(p);
    std::unique_ptr<AudioProcessorEditor> ed(p.createEditor());
    EXPECT(ed->getWidth() == Blk73Editor::kBaseW && ed->getHeight() == Blk73Editor::kBaseH);
    ed->setSize(Blk73Editor::kBaseW * 3 / 2, Blk73Editor::kBaseH * 3 / 2);
    EXPECT(ed->getWidth() == Blk73Editor::kBaseW * 3 / 2);
    EXPECT(ed->getHeight() == Blk73Editor::kBaseH * 3 / 2); // aspect stays locked
    ed->setSize(Blk73Editor::kBaseW, Blk73Editor::kBaseH);
    if (std::getenv("BLK73_SNAPSHOT_OPEN")) dynamic_cast<Blk73Editor&>(*ed).drawer.setOpen(true, false);
    if (std::getenv("BLK73_SNAPSHOT")) {
        // Show the compressor working: engaged, with a few seconds of program on the screen.
        setParam(p, blk73::ids::compIn, 1.0f);
        setParam(p, blk73::ids::compThresh, -12.0f);
        setParam(p, blk73::ids::compRatio, 2.0f);
        setParam(p, blk73::ids::compRec, 4.0f);
        setParam(p, blk73::ids::compMakeup, 4.0f);
        auto& sc = dynamic_cast<Blk73Editor&>(*ed).screen;
        Random rng(73);
        for (int i = 0; i < blk73::ui::CompScreen::kHistory; ++i) {
            const float beat = std::pow(0.5f + 0.5f * std::sin((float) i * 0.42f), 3.0f);
            const float inDbu = -6.0f + 14.0f * beat + rng.nextFloat() * 2.0f;
            const float gr = (float) blk73::Compressor::staticGrDb(inDbu, -12.0f, 3.0f);
            p.publishMeters(inDbu - 18.0f, inDbu - gr + 4.0f - 18.0f, gr);
            sc.poll();
        }
    }
    const float scale = std::getenv("BLK73_SNAPSHOT_SCALE") ? (float) std::atof(std::getenv("BLK73_SNAPSHOT_SCALE")) : 2.0f;
    const auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, scale);
    EXPECT(img.isValid());
    if (auto* path = std::getenv("BLK73_SNAPSHOT")) {
        File f(String::fromUTF8(path));
        f.deleteFile();
        FileOutputStream os(f);
        PNGImageFormat().writeImageToStream(img, os);
    }
}

// ── hardware UI ──────────────────────────────────────────────────────────────
namespace assets = blk73::ui::assets;
using blk73::ui::ConcentricKnob;
using blk73::ui::LampButton;
using blk73::ui::StripKnob;

static MouseEvent mouseAt(Component& c, Point<float> pos, Point<float> down, ModifierKeys mods = {}) {
    return MouseEvent(Desktop::getInstance().getMainMouseSource(), pos, mods, MouseInputSource::defaultPressure,
                      0.0f, 0.0f, 0.0f, 0.0f, &c, &c, Time::getCurrentTime(), down, Time::getCurrentTime(), 1, false);
}

static void drag(Component& c, Point<float> from, Point<float> to) {
    c.mouseDown(mouseAt(c, from, from, ModifierKeys::leftButtonModifier));
    c.mouseDrag(mouseAt(c, to, from, ModifierKeys::leftButtonModifier));
    c.mouseUp(mouseAt(c, to, from));
}

static float plain(Blk73Processor& p, const char* id) {
    auto* prm = p.apvts.getParameter(id);
    return prm->convertFrom0to1(prm->getValue());
}

// Parameter values snap to their 0.1 grid, which leaves float residue (about 1e-6 on
// arm64 with FMA), so compare plain values with a tolerance far below one step.
static bool near(float a, float b) { return std::abs(a - b) < 1e-3f; }

static void assets_present_and_sized() {
    const auto square = [](const char* name, int frames, int px) {
        const auto img = assets::load(name);
        EXPECT(img.isValid());
        EXPECT(img.getWidth() == px && img.getHeight() == px * frames);
    };
    square(assets::gainRed.resource, assets::gainRed.frames, 240);
    square(assets::ring5.resource, assets::ring5.frames, 240);
    square(assets::ring7.resource, assets::ring7.frames, 240);
    square(assets::cap.resource, assets::cap.frames, 140);
    square(assets::trim.resource, assets::trim.frames, 128);
    const auto lamp = assets::load(assets::lamp);
    EXPECT(lamp.getWidth() == 96 && lamp.getHeight() == 128);
    const auto plate = assets::load(assets::plate);
    EXPECT(plate.getWidth() == 2 * Blk73Editor::kBaseW && plate.getHeight() == 2 * Blk73Editor::kBaseH);
}

static void strip_frame_mapping() {
    using blk73::ui::frameForValue;
    EXPECT(frameForValue(0.0f, 11, 11) == 0);
    EXPECT(frameForValue(1.0f, 11, 11) == 10);
    EXPECT(frameForValue(0.5f, 11, 11) == 5);
    EXPECT(frameForValue(0.5f, 129, 0) == 64);
    EXPECT(frameForValue(1.0f, 129, 3) == 128 && frameForValue(0.5f, 129, 3) == 64);
    // Every HPF position shows its own exact frame, never one in between.
    Blk73Processor p;
    StripKnob k(*p.apvts.getParameter(blk73::ids::hpf), assets::ring5);
    for (int i = 0; i < 5; ++i) {
        setParam(p, blk73::ids::hpf, (float) i);
        EXPECT(k.frameIndex() == i);
    }
}

static void strip_follows_automation() {
    Blk73Processor p;
    StripKnob k(*p.apvts.getParameter(blk73::ids::gain), assets::gainRed);
    setParam(p, blk73::ids::gain, 9.0f); // host automation while the editor is open
    EXPECT(k.frameIndex() == 9);
}

static void stepped_drag_snaps() {
    Blk73Processor p;
    StripKnob k(*p.apvts.getParameter(blk73::ids::hpf), assets::ring5);
    k.setBounds(0, 0, 120, 120);
    const float perStep = k.control.pixelsForFullRange / 4.0f;
    drag(k, { 60, 60 }, { 60.0f + perStep / 3.0f, 60 });
    EXPECT(near(plain(p, blk73::ids::hpf), 0.0f));
    drag(k, { 60, 60 }, { 60.0f + perStep * 2.0f / 3.0f, 60 });
    EXPECT(near(plain(p, blk73::ids::hpf), 1.0f));
    // Continuous control: shift-drag moves far less than a plain drag.
    StripKnob out(*p.apvts.getParameter(blk73::ids::output), assets::trim);
    out.setBounds(0, 0, 64, 64);
    out.mouseDown(mouseAt(out, { 32, 32 }, { 32, 32 }, ModifierKeys::leftButtonModifier));
    out.mouseDrag(mouseAt(out, { 32, 12 }, { 32, 32 }, ModifierKeys(ModifierKeys::leftButtonModifier | ModifierKeys::shiftModifier)));
    out.mouseUp(mouseAt(out, { 32, 12 }, { 32, 32 }));
    const float fine = plain(p, blk73::ids::output);
    EXPECT(fine > 0.0f && fine < 0.5f);
}

static void concentric_hit_test() {
    Blk73Processor p;
    auto& ap = p.apvts;
    ConcentricKnob k(*ap.getParameter(blk73::ids::midFreq), assets::ring7, *ap.getParameter(blk73::ids::midGain), assets::cap);
    k.setBounds(0, 0, 120, 120);
    EXPECT(k.partAt({ 60, 60 }) == ConcentricKnob::Part::inner);
    EXPECT(k.partAt({ 60.0f + 0.4f * 120.0f, 60 }) == ConcentricKnob::Part::outer);
    // The visible ring starts where the cap ends (~26.5 px at 120 px): its inner edge is the ring.
    EXPECT(k.partAt({ 92, 60 }) == ConcentricKnob::Part::outer);
    EXPECT(k.partAt({ 84, 60 }) == ConcentricKnob::Part::inner); // on the cap, near its edge
    EXPECT(k.partAt({ 2, 2 }) == ConcentricKnob::Part::none);
}

static void concentric_drag_routes() {
    Blk73Processor p;
    auto& ap = p.apvts;
    ConcentricKnob k(*ap.getParameter(blk73::ids::midFreq), assets::ring7, *ap.getParameter(blk73::ids::midGain), assets::cap);
    k.setBounds(0, 0, 120, 120);
    drag(k, { 60, 60 }, { 60, 20 });                    // on the cap, upwards
    EXPECT(plain(p, blk73::ids::midGain) > 1.0f);
    EXPECT(near(plain(p, blk73::ids::midFreq), 0.0f));
    setParam(p, blk73::ids::midGain, 0.0f);
    drag(k, { 60, 12 }, { 60, -80 });                   // on the ring
    EXPECT(plain(p, blk73::ids::midFreq) >= 1.0f);
    EXPECT(near(plain(p, blk73::ids::midGain), 0.0f));
}

static void concentric_drag_is_captured() {
    Blk73Processor p;
    auto& ap = p.apvts;
    ConcentricKnob k(*ap.getParameter(blk73::ids::lowFreq), assets::ring5, *ap.getParameter(blk73::ids::lowGain), assets::cap);
    k.setBounds(0, 0, 120, 120);
    drag(k, { 60, 60 }, { 60, 10 }); // starts on the cap, ends over the ring
    EXPECT(plain(p, blk73::ids::lowGain) > 1.0f);
    EXPECT(near(plain(p, blk73::ids::lowFreq), 0.0f));
}

static void lamp_toggles_param() {
    Blk73Processor p;
    LampButton eq(*p.apvts.getParameter(blk73::ids::eqIn), "EQ IN");
    LampButton mic(*p.apvts.getParameter(blk73::ids::input), "MIC");
    for (auto* b : { &eq, &mic }) b->setBounds(0, 0, 64, 52);
    EXPECT(eq.isOn() && !mic.isOn());
    for (auto* b : { &eq, &mic }) {
        b->mouseDown(mouseAt(*b, { 30, 20 }, { 30, 20 }, ModifierKeys::leftButtonModifier));
        b->mouseUp(mouseAt(*b, { 30, 20 }, { 30, 20 }));
    }
    EXPECT(!eq.isOn() && mic.isOn());
    EXPECT(near(plain(p, blk73::ids::input), 1.0f)); // Mic
}

static void curve_refreshes_only_while_open() {
    Blk73Processor p;
    std::unique_ptr<AudioProcessorEditor> ed(p.createEditor());
    auto& e = dynamic_cast<Blk73Editor&>(*ed);
    EXPECT(!e.drawer.curve.isPolling());   // closed drawer: no timer at all
    e.drawer.setOpen(true, false);
    EXPECT(e.drawer.curve.isPolling());    // open: follows knobs and automation
    e.drawer.setOpen(false, false);
    EXPECT(!e.drawer.curve.isPolling());
}

struct GestureDepth final : AudioProcessorParameter::Listener {
    int depth = 0, maxDepth = 0;
    void parameterValueChanged(int, float) override {}
    void parameterGestureChanged(int, bool starting) override {
        depth += starting ? 1 : -1;
        maxDepth = jmax(maxDepth, depth);
    }
};

static void concentric_wheel_refreshes_readout() {
    // Wheel over a hovered part (no mouse button): the value read-out follows the change.
    Blk73Processor p;
    std::unique_ptr<AudioProcessorEditor> ed(p.createEditor());
    auto& e = dynamic_cast<Blk73Editor&>(*ed);
    auto& k = e.mid;
    const auto c = k.getLocalBounds().toFloat().getCentre();
    k.mouseMove(mouseAt(k, c, c));
    const auto before = e.readout.text;
    MouseWheelDetails w {};
    w.deltaY = 0.5f;
    k.mouseWheelMove(mouseAt(k, c, c), w);
    std::printf("  read-out '%s' -> '%s'\n", before.toRawUTF8(), e.readout.text.toRawUTF8());
    EXPECT(e.readout.text != before);
    EXPECT(e.readout.text.contains(blk73::ui::formatValue(k.inner.param)));
}

static void double_click_is_one_gesture() {
    Blk73Processor p;
    setParam(p, blk73::ids::output, 6.0f);
    auto* prm = p.apvts.getParameter(blk73::ids::output);
    GestureDepth g;
    prm->addListener(&g);
    StripKnob k(*prm, assets::trim);
    k.setBounds(0, 0, 64, 64);
    const auto at = mouseAt(k, { 32, 32 }, { 32, 32 }, ModifierKeys::leftButtonModifier);
    k.mouseDown(at);           // JUCE order for a double-click: down, double-click, up
    k.mouseDoubleClick(at);
    k.mouseUp(mouseAt(k, { 32, 32 }, { 32, 32 }));
    prm->removeListener(&g);
    EXPECT(near(plain(p, blk73::ids::output), 0.0f));
    EXPECT(g.maxDepth == 1 && g.depth == 0);
}

static void wheel_steps_need_real_travel() {
    Blk73Processor p;
    StripKnob k(*p.apvts.getParameter(blk73::ids::gain), assets::gainRed); // starts at 0 dB (index 4)
    k.setBounds(0, 0, 120, 120);
    const auto ev = mouseAt(k, { 60, 60 }, { 60, 60 });
    MouseWheelDetails w {};
    w.deltaY = 0.01f;                                // a light trackpad swipe: many tiny events
    for (int i = 0; i < 5; ++i) k.mouseWheelMove(ev, w);
    EXPECT(near(plain(p, blk73::ids::gain), 4.0f));
    w.isInertial = true;                             // momentum after the finger lifts is ignored
    for (int i = 0; i < 50; ++i) k.mouseWheelMove(ev, w);
    EXPECT(near(plain(p, blk73::ids::gain), 4.0f));
    w.isInertial = false;
    w.deltaY = 0.14f;                                // one notch of a mouse wheel = one detent
    k.mouseWheelMove(ev, w);
    EXPECT(near(plain(p, blk73::ids::gain), 5.0f));
}

static void drawer_only_takes_clicks_on_its_parts() {
    Blk73Processor p;
    std::unique_ptr<AudioProcessorEditor> ed(p.createEditor());
    auto& d = dynamic_cast<Blk73Editor&>(*ed).drawer;
    d.setOpen(true, false);
    EXPECT(d.hitTest(d.getWidth() / 2, 10));         // the handle
    EXPECT(!d.hitTest(10, 10));                      // beside the handle: knobs underneath get it
    EXPECT(d.hitTest(10, blk73::ui::Drawer::handleH + 20)); // the tray
}

static void collectParams(Component& c, std::set<String>& ids) {
    const auto add = [&](const RangedAudioParameter& prm) { ids.insert(prm.getParameterID()); };
    if (auto* k = dynamic_cast<StripKnob*>(&c)) add(k->control.param);
    if (auto* k = dynamic_cast<ConcentricKnob*>(&c)) { add(k->outer.param); add(k->inner.param); }
    if (auto* k = dynamic_cast<LampButton*>(&c)) add(k->control.param);
    for (auto* child : c.getChildren()) collectParams(*child, ids);
}

static void every_parameter_has_a_control() {
    Blk73Processor p;
    std::unique_ptr<AudioProcessorEditor> ed(p.createEditor());
    auto& e = dynamic_cast<Blk73Editor&>(*ed);
    std::set<String> all, inDrawer;
    collectParams(e, all);
    collectParams(e.drawer, inDrawer);
    for (auto* prm : p.getParameters())
        EXPECT(all.count(dynamic_cast<RangedAudioParameter*>(prm)->getParameterID()) == 1);
    EXPECT((inDrawer == std::set<String> { blk73::ids::mix, blk73::ids::autoGain, blk73::ids::quality }));
}

static void screen_drag_sets_threshold_and_ratio() {
    Blk73Processor p;
    std::unique_ptr<AudioProcessorEditor> ed(p.createEditor());
    auto& sc = dynamic_cast<Blk73Editor&>(*ed).screen;
    const auto c = sc.graph.getCentre();
    // One graph division (10 dB) per 10 dB of drag: the curve follows the pointer.
    const float pxPerDb = sc.graph.getWidth() / (blk73::ui::CompScreen::kHiDbu - blk73::ui::CompScreen::kLoDbu);
    drag(sc, c, c + Point<float>(-20.0f * pxPerDb, 0.0f));
    EXPECT(near(plain(p, blk73::ids::compThresh), -20.0f));
    EXPECT(near(plain(p, blk73::ids::compRatio), 1.0f)); // a horizontal drag leaves the ratio alone
    drag(sc, c, c + Point<float>(0.0f, 2.0f * sc.ratio.pixelsForFullRange / 4.0f + 1.0f));
    EXPECT(near(plain(p, blk73::ids::compRatio), 3.0f)); // two detents down: 2:1 -> 4:1
    EXPECT(near(plain(p, blk73::ids::compThresh), -20.0f));
    // Outside the graph the screen does not edit anything.
    drag(sc, sc.history.getCentre(), sc.history.getCentre() + Point<float>(-80.0f, 80.0f));
    EXPECT(near(plain(p, blk73::ids::compThresh), -20.0f) && near(plain(p, blk73::ids::compRatio), 3.0f));
    // Double-click resets both, inside one gesture each.
    sc.mouseDown(mouseAt(sc, c, c, ModifierKeys::leftButtonModifier));
    sc.mouseDoubleClick(mouseAt(sc, c, c, ModifierKeys::leftButtonModifier));
    sc.mouseUp(mouseAt(sc, c, c));
    EXPECT(near(plain(p, blk73::ids::compThresh), 0.0f) && near(plain(p, blk73::ids::compRatio), 1.0f));
}

static void screen_meters_and_idle() {
    Blk73Processor p;
    std::unique_ptr<AudioProcessorEditor> ed(p.createEditor());
    auto& sc = dynamic_cast<Blk73Editor&>(*ed).screen;
    EXPECT(!sc.isPolling()); // never on screen here, so it never polls
    p.publishMeters(-8.0f, -14.0f, 6.0f); // in +10 dBu, 6 dB reduction
    EXPECT(sc.poll());
    EXPECT(std::abs(sc.shownGrDb() - 6.0f) < 1e-3f && std::abs(sc.shownInDbu() - 10.0f) < 1e-3f);
    // Signal stops: the meters fall, the history scrolls out, then the screen goes quiet.
    int polls = 0;
    do p.publishMeters(-120.0f, -120.0f, 0.0f); // silence, one block per poll
    while (sc.poll() && ++polls < 1000);
    std::printf("  screen idle after %d polls (%.1f s)\n", polls, polls / 30.0);
    EXPECT(polls >= blk73::ui::CompScreen::kHistory && polls < 300);
    EXPECT(sc.shownGrDb() < 0.05f);
    EXPECT(!sc.poll()); // nothing moves: no repaint
}

static void screen_curve_includes_makeup() {
    // The drawn transfer function must match what the compressor outputs, makeup included.
    Blk73Processor p;
    std::unique_ptr<AudioProcessorEditor> ed(p.createEditor());
    auto& sc = dynamic_cast<Blk73Editor&>(*ed).screen;
    setParam(p, blk73::ids::compIn, 1.0f);
    setParam(p, blk73::ids::compThresh, 0.0f);
    setParam(p, blk73::ids::compMakeup, 6.0f);
    EXPECT(near(sc.outputDbu(-12.0f), -6.0f));  // below threshold: only the makeup
    EXPECT(near(sc.outputDbu(10.0f), 10.0f - (float) blk73::Compressor::staticGrDb(10.0, 0.0f, 2.0f) + 6.0f));
    setParam(p, blk73::ids::compIn, 0.0f);
    EXPECT(near(sc.outputDbu(-12.0f), -12.0f)); // out: bit-transparent, no makeup
}

static void drawer_closed_by_default() {
    Blk73Processor p;
    std::unique_ptr<AudioProcessorEditor> ed(p.createEditor());
    auto& e = dynamic_cast<Blk73Editor&>(*ed);
    EXPECT(!e.drawer.isOpen());
    EXPECT(e.drawer.getY() == Blk73Editor::kBaseH - blk73::ui::Drawer::handleH);
    e.drawer.setOpen(true, false);
    EXPECT(e.drawer.isOpen() && e.drawer.getBottom() == Blk73Editor::kBaseH);
}

static void drawer_state_not_saved() {
    Blk73Processor p;
    configure(p);
    MemoryBlock before, after;
    p.getStateInformation(before);
    {
        std::unique_ptr<AudioProcessorEditor> ed(p.createEditor());
        dynamic_cast<Blk73Editor&>(*ed).drawer.setOpen(true, false);
    }
    p.getStateInformation(after);
    EXPECT(before == after);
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
        { "comp_compresses_and_meters", comp_compresses_and_meters },
        { "meters_keep_transients_between_polls", meters_keep_transients_between_polls },
        { "old_sessions_load_with_comp_off", old_sessions_load_with_comp_off },
        { "editor_renders_and_resizes", editor_renders_and_resizes },
        { "assets_present_and_sized", assets_present_and_sized },
        { "strip_frame_mapping", strip_frame_mapping },
        { "strip_follows_automation", strip_follows_automation },
        { "stepped_drag_snaps", stepped_drag_snaps },
        { "concentric_hit_test", concentric_hit_test },
        { "concentric_drag_routes", concentric_drag_routes },
        { "concentric_drag_is_captured", concentric_drag_is_captured },
        { "lamp_toggles_param", lamp_toggles_param },
        { "every_parameter_has_a_control", every_parameter_has_a_control },
        { "screen_drag_sets_threshold_and_ratio", screen_drag_sets_threshold_and_ratio },
        { "screen_meters_and_idle", screen_meters_and_idle },
        { "screen_curve_includes_makeup", screen_curve_includes_makeup },
        { "concentric_wheel_refreshes_readout", concentric_wheel_refreshes_readout },
        { "drawer_closed_by_default", drawer_closed_by_default },
        { "drawer_state_not_saved", drawer_state_not_saved },
        { "curve_refreshes_only_while_open", curve_refreshes_only_while_open },
        { "double_click_is_one_gesture", double_click_is_one_gesture },
        { "wheel_steps_need_real_travel", wheel_steps_need_real_travel },
        { "drawer_only_takes_clicks_on_its_parts", drawer_only_takes_clicks_on_its_parts },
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
