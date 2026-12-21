#include "Check.h"
#include "Compressor.h"
#include <algorithm>
#include <vector>

using blk73::CompParams;
using blk73::Compressor;
static constexpr double kCompFs = 96000.0;
static constexpr double kTwoPi = 6.283185307179586; // M_PI is not standard (MSVC lacks it)
static constexpr double kDbuToDbfs = -18.0;

static double dbToLin(double db) { return std::pow(10.0, db / 20.0); }
static double linToDb(double v) { return 20.0 * std::log10(std::max(v, 1e-12)); }

static CompParams on(float thrDbu, int ratioIdx) {
    CompParams p; p.in = true; p.threshDb = thrDbu; p.ratioIdx = ratioIdx; return p;
}

// Peak of the last `tail` seconds after running `secs` of a 1 kHz sine at `peakDbu`.
static double settledOutPeakDbu(Compressor& c, double peakDbu, double secs = 1.0, double tail = 0.1) {
    const int n = (int) (kCompFs * secs);
    std::vector<float> l((size_t) n), r((size_t) n);
    const double a = dbToLin(peakDbu + kDbuToDbfs);
    for (int i = 0; i < n; ++i) l[(size_t) i] = r[(size_t) i] = (float) (a * std::sin(kTwoPi * 1000.0 * i / kCompFs));
    c.process(l.data(), r.data(), n);
    double pk = 0;
    for (int i = n - (int) (kCompFs * tail); i < n; ++i) pk = std::max(pk, (double) std::fabs(l[(size_t) i]));
    return linToDb(pk) - kDbuToDbfs;
}

TEST(comp_static_law_and_soft_knee) {
    // 6 dB knee centred on the threshold; exact ratio law outside it.
    CHECK_NEAR(Compressor::staticGrDb(-10.0, 0.0f, 4.0f), 0.0, 1e-12);
    CHECK_NEAR(Compressor::staticGrDb(10.0, 0.0f, 4.0f), 7.5, 1e-9);
    CHECK_NEAR(Compressor::staticGrDb(0.0, 0.0f, 4.0f), 0.75 * 9.0 / 12.0, 1e-9); // (1-1/R)(W/2)^2/(2W)
    CHECK_NEAR(Compressor::staticGrDb(3.0, 0.0f, 4.0f), 0.75 * 3.0, 1e-9);        // continuous at the knee's top
    CHECK_NEAR(Compressor::staticGrDb(-3.0, 0.0f, 4.0f), 0.0, 1e-12);
}

TEST(comp_below_threshold_is_unity) {
    Compressor c; c.prepare(kCompFs); c.setParams(on(0.0f, 3)); c.snapParams();
    CHECK_NEAR(settledOutPeakDbu(c, -12.0), -12.0, 0.01);
}

TEST(comp_steady_state_matches_ratio) {
    // +10 dBu into a 0 dBu threshold at 4:1 → 7.5 dB of reduction → +2.5 dBu out.
    Compressor c; c.prepare(kCompFs); c.setParams(on(0.0f, 3)); c.snapParams();
    CHECK_NEAR(settledOutPeakDbu(c, 10.0), 2.5, 0.3);
    CHECK_NEAR(c.lastGrDb(), 7.5, 0.4);
}

TEST(comp_makeup_gain) {
    CompParams p = on(0.0f, 3); p.makeupDb = 6.0f;
    Compressor c; c.prepare(kCompFs); c.setParams(p); c.snapParams();
    CHECK_NEAR(settledOutPeakDbu(c, -12.0), -6.0, 0.01);
}

// Gain reduction (dB) `ms` after a step from silence to +10 dBu over a 0 dBu threshold (4:1).
static double grAfterStep(bool fast, double ms) {
    CompParams p = on(0.0f, 3); p.fast = fast;
    Compressor c; c.prepare(kCompFs); c.setParams(p); c.snapParams();
    const int n = (int) (kCompFs * ms / 1000.0);
    std::vector<float> l((size_t) n, (float) dbToLin(10.0 + kDbuToDbfs)), r = l; // DC step at the peak level
    c.process(l.data(), r.data(), n);
    return c.currentGrDb();
}

TEST(comp_attack_fast_and_slow) {
    CHECK(grAfterStep(true, 10.0) > 0.9 * 7.5);   // 2 ms: done within 10 ms
    CHECK(grAfterStep(false, 10.0) < 0.5 * 7.5);  // 20 ms: well under half way at 10 ms
    CHECK(grAfterStep(false, 150.0) > 0.9 * 7.5); // ... but it gets there
}

// Seconds for gain reduction to fall below 1 dB after `burst` seconds of +14 dBu.
static double recoverySeconds(int recIdx, double burst) {
    CompParams p = on(0.0f, 4); p.fast = true; p.recIdx = recIdx;
    Compressor c; c.prepare(kCompFs); c.setParams(p); c.snapParams();
    std::vector<float> l((size_t) (kCompFs * burst), (float) dbToLin(14.0 + kDbuToDbfs)), r = l;
    c.process(l.data(), r.data(), (int) l.size());
    float z[64] = {}, z2[64] = {};
    for (int i = 0; i < (int) (kCompFs * 10.0) / 64; ++i) {
        c.process(z, z2, 64);
        if (c.currentGrDb() < 1.0) return (i + 1) * 64 / kCompFs;
    }
    return 10.0;
}

TEST(comp_recovery_times_are_ordered) {
    const double r100 = recoverySeconds(0, 0.5), r400 = recoverySeconds(1, 0.5), r1500 = recoverySeconds(3, 0.5);
    CHECK(r100 < r400 && r400 < r1500);
    CHECK(r100 < 0.4);
    CHECK(r1500 > 1.0 && r1500 < 6.0);
}

TEST(comp_auto_recovery_is_program_dependent) {
    // AUTO: a short peak lets go quickly; sustained compression lets go slowly.
    const double shortBurst = recoverySeconds(4, 0.03), longBurst = recoverySeconds(4, 3.0);
    CHECK(shortBurst < 1.6 * recoverySeconds(0, 0.03)); // close to the 100 ms setting
    CHECK(longBurst > 4.0 * shortBurst);
}

TEST(comp_stereo_link) {
    // Loud left, quiet right: the right channel is turned down by the same amount.
    Compressor c; c.prepare(kCompFs); c.setParams(on(0.0f, 3)); c.snapParams();
    const int n = (int) kCompFs;
    std::vector<float> l((size_t) n), r((size_t) n);
    for (int i = 0; i < n; ++i) {
        const double s = std::sin(kTwoPi * 1000.0 * i / kCompFs);
        l[(size_t) i] = (float) (dbToLin(10.0 + kDbuToDbfs) * s);
        r[(size_t) i] = (float) (dbToLin(-20.0 + kDbuToDbfs) * s);
    }
    c.process(l.data(), r.data(), n);
    double pk = 0;
    for (int i = n - 9600; i < n; ++i) pk = std::max(pk, (double) std::fabs(r[(size_t) i]));
    CHECK_NEAR(linToDb(pk) - kDbuToDbfs, -20.0 - 7.5, 0.4);
}

TEST(comp_off_is_bit_transparent_and_switch_is_smooth) {
    Compressor c; c.prepare(kCompFs);
    CompParams p = on(-20.0f, 4); p.in = false; p.makeupDb = 10.0f;
    c.setParams(p); c.snapParams();
    const int n = 4800;
    std::vector<float> l((size_t) n), r((size_t) n);
    for (int i = 0; i < n; ++i) l[(size_t) i] = r[(size_t) i] = (float) (0.5 * std::sin(kTwoPi * 1000.0 * i / kCompFs));
    auto l0 = l;
    c.process(l.data(), r.data(), n);
    CHECK(l == l0); // off: untouched, even with heavy settings dialled in

    // Switching in mid-signal glides: no sample-to-sample jump bigger than the signal's own.
    p.in = true; c.setParams(p);
    double maxStep = 0, sigStep = 0;
    std::vector<float> a((size_t) n), b((size_t) n);
    for (int i = 0; i < n; ++i) a[(size_t) i] = b[(size_t) i] = (float) (0.5 * std::sin(kTwoPi * 1000.0 * (i + n) / kCompFs));
    auto a0 = a;
    c.process(a.data(), b.data(), n);
    for (int i = 1; i < n; ++i) {
        maxStep = std::max(maxStep, (double) std::fabs(a[(size_t) i] - a[(size_t) i - 1]));
        sigStep = std::max(sigStep, (double) std::fabs(a0[(size_t) i] - a0[(size_t) i - 1]));
    }
    CHECK(maxStep <= sigStep * 1.6);
}

TEST(comp_meters) {
    Compressor c; c.prepare(kCompFs); c.setParams(on(0.0f, 3)); c.snapParams();
    settledOutPeakDbu(c, 10.0);
    settledOutPeakDbu(c, 10.0, 0.1, 0.1); // meters cover the last block: a settled one
    CHECK_NEAR(c.lastInPeakDb(), 10.0 + kDbuToDbfs, 0.05);       // dBFS
    CHECK_NEAR(c.lastOutPeakDb(), 2.5 + kDbuToDbfs, 0.4);
}
