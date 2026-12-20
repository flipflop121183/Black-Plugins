#include "Check.h"
#include "Channel.h"
#include <random>
#include <vector>

using blk73::Channel;
using blk73::ChannelParams;
static constexpr double kFs = 176400.0;

// Run a sine through a fresh channel and return harmonic amplitudes H1..H5 (linear, from Goertzel).
static std::array<double, 6> harmonics(const ChannelParams& p, double hz, double dbfs) {
    Channel c; c.prepare(kFs); c.setParams(p); c.snapParams();
    const int settle = (int) kFs, len = (int) std::lround(kFs / hz) * (int) std::ceil(hz / 4.0); // ~0.25 s, whole cycles
    std::vector<float> buf((size_t) (settle + len));
    const double a = std::pow(10.0, dbfs / 20.0);
    for (size_t n = 0; n < buf.size(); ++n) buf[n] = (float) (a * std::sin(2 * M_PI * hz * (double) n / kFs));
    c.process(buf.data(), (int) buf.size());
    std::array<double, 6> h{};
    for (int k = 1; k <= 5; ++k) {
        double re = 0, im = 0;
        for (int n = 0; n < len; ++n) {
            const double ph = 2 * M_PI * k * hz * n / kFs;
            re += buf[(size_t) (settle + n)] * std::cos(ph);
            im += buf[(size_t) (settle + n)] * std::sin(ph);
        }
        h[(size_t) k] = 2.0 * std::sqrt(re * re + im * im) / len;
    }
    return h;
}
static double thd(const std::array<double, 6>& h) {
    return std::sqrt(h[2] * h[2] + h[3] * h[3] + h[4] * h[4] + h[5] * h[5]) / h[1];
}
static ChannelParams lineParams(int gainDb) {
    ChannelParams p; p.mic = false; p.gainDb = (float) gainDb; p.eqIn = false; return p;
}

TEST(second_harmonic_dominant) {
    // Moderate drive: +10 dBu into the preamp (−18 dBFS, +10 gain), well below clipping.
    auto h = harmonics(lineParams(10), 1000.0, -18.0);
    CHECK(h[2] > h[3]);
}

TEST(thd_rises_with_gain) {
    const double t0 = thd(harmonics(lineParams(0), 1000.0, -12.0));
    const double t10 = thd(harmonics(lineParams(10), 1000.0, -12.0));
    const double t20 = thd(harmonics(lineParams(20), 1000.0, -12.0));
    CHECK(t10 > t0 * 1.5);
    CHECK(t20 > t10 * 1.5);
}

TEST(nominal_level_is_clean) {
    // 0 dBu (−18 dBFS) at unity gain: well under 0.5 % THD, like the hardware at operating level.
    CHECK(thd(harmonics(lineParams(0), 1000.0, -18.0)) < 0.005);
}

TEST(transformer_lf_more_distorted) {
    ChannelParams p = lineParams(0); p.mic = true;
    const double lf = thd(harmonics(p, 40.0, -12.0));
    const double mf = thd(harmonics(p, 1000.0, -12.0));
    CHECK(lf > 4.0 * mf);
}

TEST(unity_when_neutral) {
    auto h = harmonics(lineParams(0), 1000.0, -30.0);
    CHECK_NEAR(20.0 * std::log10(h[1]), -30.0, 0.5);
}

TEST(auto_gain_compensates) {
    ChannelParams p = lineParams(10); p.autoGain = true;
    auto h = harmonics(p, 1000.0, -30.0);
    CHECK_NEAR(20.0 * std::log10(h[1]), -30.0, 1.5);
    auto raw = harmonics(lineParams(10), 1000.0, -30.0);
    CHECK_NEAR(20.0 * std::log10(raw[1]), -20.0, 1.0);
}

TEST(silence_decays_to_zero) {
    Channel c; c.prepare(kFs);
    ChannelParams p; p.mic = true; p.gainDb = 30; p.eqIn = true; p.lowIdx = 1; p.lowDb = 16; p.hpfIdx = 1;
    c.setParams(p);
    std::vector<float> buf((size_t) kFs * 3, 0.0f);
    for (size_t n = 0; n < (size_t) kFs / 10; ++n) buf[n] = (float) std::sin(n * 0.01);
    c.process(buf.data(), (int) buf.size());
    float tail = 0;
    for (size_t n = buf.size() - 1000; n < buf.size(); ++n) tail = std::max(tail, std::fabs(buf[n]));
    CHECK(tail < 1e-20f);
}

TEST(gain_step_is_smoothed) {
    Channel c; c.prepare(kFs);
    ChannelParams p = lineParams(-20); c.setParams(p); c.snapParams();
    std::vector<float> dc(4096, 0.05f);
    c.process(dc.data(), (int) dc.size());
    const float before = dc.back();
    p.gainDb = 20; c.setParams(p);
    std::vector<float> next(4096, 0.05f);
    c.process(next.data(), (int) next.size());
    // First sample after a 40 dB jump moves only a small fraction of the way.
    CHECK(std::fabs(next[0] - before) < 0.05f * 0.1f);
}

TEST(odd_harmonics_take_over_near_clip) {
    // Pushed toward clipping (+22 dBu), the stage squares up and odd harmonics grow.
    auto h = harmonics(lineParams(20), 1000.0, -6.0);
    CHECK(h[3] > h[2]);
}

TEST(transformer_transparent_at_high_freq) {
    ChannelParams p = lineParams(0); p.mic = true;
    const double mic = thd(harmonics(p, 1000.0, -12.0));
    const double line = thd(harmonics(lineParams(0), 1000.0, -12.0));
    CHECK(mic < line * 1.5);
}

TEST(extreme_settings_stay_finite) {
    ChannelParams p; p.mic = true; p.gainDb = 30; p.eqIn = true;
    p.lowIdx = 1; p.lowDb = 16; p.midIdx = 1; p.midDb = 18; p.highDb = 16;
    auto h = harmonics(p, 50.0, 0.0);
    CHECK(std::isfinite(h[1]) && h[1] < 10.0);
}

TEST(fast_tanh_matches_std) {
    double worst = 0;
    for (double x = -8.0; x <= 8.0; x += 0.001) worst = std::max(worst, std::fabs(blk73::fastTanh(x) - std::tanh(x)));
    CHECK(worst < 1e-4);
    CHECK(blk73::fastTanh(0.0) == 0.0);
}

// ── Final-review regressions ────────────────────────────────────────────────
static float peakOf(Channel& c, std::vector<float> buf, size_t from) {
    c.process(buf.data(), (int) buf.size());
    float p = 0;
    for (size_t i = from; i < buf.size(); ++i) p = std::max(p, std::fabs(buf[i]));
    return p;
}

TEST(hysteresis_noise_on_bass_makes_no_spikes) {
    // Bass with a small noise floor on top must not explode, at any oversampled rate.
    struct Case { bool mic; float gain; double hz, amp, noise; };
    const Case cases[] = { { true, 0, 40, 0.5, 0.01 }, { false, 10, 40, 0.5, 0.01 },
                           { false, 20, 50, 0.25, 0.01 }, { false, 30, 50, 0.1, 0.003 } };
    for (double fs : { 88200.0, 176400.0, 352800.0, 1536000.0 }) {
        for (const auto& k : cases) {
            ChannelParams p; p.mic = k.mic; p.gainDb = k.gain; p.eqIn = false;
            const size_t n = (size_t) (fs * 0.5);
            std::vector<float> clean(n), noisy(n);
            std::mt19937 rng(42);
            std::uniform_real_distribution<float> d(-1.0f, 1.0f);
            for (size_t i = 0; i < n; ++i) {
                clean[i] = (float) (k.amp * std::sin(2 * M_PI * k.hz * (double) i / fs));
                noisy[i] = clean[i] + (float) k.noise * d(rng);
            }
            Channel a, b; a.prepare(fs); b.prepare(fs);
            a.setParams(p); a.snapParams(); b.setParams(p); b.snapParams();
            const float pc = peakOf(a, clean, n / 2), pn = peakOf(b, noisy, n / 2);
            const double diffDb = 20.0 * std::log10(pn / pc);
            if (diffDb >= 1.0) std::printf("  fs %.0f mic %d gain %.0f: +%.1f dB\n", fs, k.mic, k.gain, diffDb);
            CHECK(diffDb < 1.0);
        }
    }
}

TEST(eq_glide_is_block_size_invariant) {
    ChannelParams p; p.midIdx = 3; p.midDb = 0; p.lowIdx = 2; p.lowDb = 0;
    Channel a, b; a.prepare(kFs); b.prepare(kFs);
    a.setParams(p); a.snapParams(); b.setParams(p); b.snapParams();
    p.midDb = 18; p.lowDb = -12; // automation move
    a.setParams(p); b.setParams(p);
    std::mt19937 rng(9);
    std::uniform_real_distribution<float> d(-0.2f, 0.2f);
    std::vector<float> x((size_t) kFs / 4);
    for (auto& v : x) v = d(rng);
    std::vector<float> ya(x), yb(x);
    for (size_t i = 0; i < ya.size(); i += 4) a.process(ya.data() + i, (int) std::min<size_t>(4, ya.size() - i));
    for (size_t i = 0; i < yb.size(); i += 256) b.process(yb.data() + i, (int) std::min<size_t>(256, yb.size() - i));
    float diff = 0;
    for (size_t i = 0; i < ya.size(); ++i) diff = std::max(diff, std::fabs(ya[i] - yb[i]));
    CHECK(diff < 1e-6f);
}

TEST(auto_gain_toggle_is_smoothed) {
    // Turning Auto Gain on at +30 drops the level 30 dB: that drop must glide, not step.
    ChannelParams p; p.gainDb = 30; p.autoGain = false; p.eqIn = false;
    Channel c; c.prepare(kFs); c.setParams(p); c.snapParams();
    const size_t half = (size_t) (kFs * 0.3) + 44, n = half * 2; // switch on a sine peak, not a zero crossing
    std::vector<float> y(n);
    for (size_t i = 0; i < n; ++i) y[i] = (float) (0.003 * std::sin(2 * M_PI * 1000.0 * (double) i / kFs));
    c.process(y.data(), (int) half);
    p.autoGain = true; c.setParams(p);
    c.process(y.data() + half, (int) half);
    float steadyBefore = 0, atSwitch = 0;
    for (size_t i = half - 20000; i < half; ++i) steadyBefore = std::max(steadyBefore, std::fabs(y[i] - y[i - 1]));
    // A step down of a 30 dB louder signal shows as a jump of ~ its full amplitude in one sample;
    // a glide keeps every sample-to-sample change at or below the steady slope.
    for (size_t i = half; i < half + 4000; ++i) atSwitch = std::max(atSwitch, std::fabs(y[i] - y[i - 1]));
    CHECK(atSwitch < 1.05f * steadyBefore);
}

// ── Codex review: Mic toggle ────────────────────────────────────────────────
TEST(mic_reengaged_on_silence_is_silent) {
    // Stop a hot 40 Hz note anywhere in its cycle, sit in Line on silence, re-engage Mic.
    float worst = 0;
    for (int off = 0; off < 4410; off += 147) {
        ChannelParams p; p.mic = true; p.eqIn = false;
        Channel c; c.prepare(kFs); c.setParams(p); c.snapParams();
        std::vector<float> b((size_t) kFs + (size_t) off);
        for (size_t i = 0; i < b.size(); ++i) b[i] = 0.5f * (float) std::sin(2 * M_PI * 40.0 * (double) i / kFs);
        c.process(b.data(), (int) b.size());
        p.mic = false; c.setParams(p);
        std::vector<float> z((size_t) kFs * 2, 0.0f);
        c.process(z.data(), (int) z.size());
        p.mic = true; c.setParams(p);
        std::vector<float> s((size_t) kFs / 5, 0.0f);
        c.process(s.data(), (int) s.size());
        for (float v : s) worst = std::max(worst, std::fabs(v));
    }
    CHECK(worst < 1e-4f); // below −80 dBFS
}

TEST(mic_toggle_while_playing_is_smooth) {
    ChannelParams p; p.mic = false; p.eqIn = false;
    Channel c; c.prepare(kFs); c.setParams(p); c.snapParams();
    const double hz = 60.0;
    const size_t half = (size_t) (kFs * 0.5 + kFs / (4.0 * hz)), n = half * 2;
    std::vector<float> y(n);
    for (size_t i = 0; i < n; ++i) y[i] = (float) (0.5 * std::sin(2 * M_PI * hz * (double) i / kFs));
    c.process(y.data(), (int) half);
    p.mic = true; c.setParams(p);
    c.process(y.data() + half, (int) half);
    float steady = 0, atSwitch = 0;
    for (size_t i = half - 20000; i < half; ++i) steady = std::max(steady, std::fabs(y[i] - y[i - 1]));
    for (size_t i = n - 20000; i < n; ++i) steady = std::max(steady, std::fabs(y[i] - y[i - 1]));
    for (size_t i = half; i < half + 4000; ++i) atSwitch = std::max(atSwitch, std::fabs(y[i] - y[i - 1]));
    CHECK(atSwitch < 1.5f * steady);
}
