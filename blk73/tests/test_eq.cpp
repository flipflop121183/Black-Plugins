#include "Check.h"
#include "Filters.h"
#include <random>

using blk73::Eq;
static constexpr double kFs = 176400.0; // 44.1 kHz × 4x oversampling, as in the plugin

static Eq makeEq() { Eq e; e.prepare(kFs); e.setEnabled(true); return e; }

TEST(hpf_18db_per_octave) {
    auto e = makeEq();
    e.setHpf(2); // 80 Hz
    CHECK_NEAR(e.magnitudeDb(80.0), -3.0, 1.0);
    CHECK(e.magnitudeDb(10.0) <= -42.0);
    CHECK_NEAR(e.magnitudeDb(1000.0), 0.0, 0.1);
}

TEST(hpf_works_with_eq_out) {
    // The high-pass sits outside the EQ In switch, as on the hardware module.
    auto e = makeEq();
    e.setHpf(4); // 300 Hz
    e.setEnabled(false);
    CHECK(e.magnitudeDb(50.0) < -20.0);
}

TEST(mid_bell_peak) {
    for (int i = 1; i < (int) blk73::kMidFreqs.size(); ++i) {
        auto e = makeEq();
        e.setMid(i, 18.0f);
        CHECK_NEAR(e.magnitudeDb(blk73::kMidFreqs[(size_t) i]), 18.0, 0.5);
        e.setMid(i, -18.0f);
        CHECK_NEAR(e.magnitudeDb(blk73::kMidFreqs[(size_t) i]), -18.0, 0.5);
    }
}

TEST(high_shelf) {
    auto e = makeEq();
    e.setHigh(16.0f);
    CHECK(e.magnitudeDb(20000.0) >= 12.0);
    CHECK(e.magnitudeDb(1000.0) < 1.0);
}

TEST(low_shelf_resonant_dip) {
    auto e = makeEq();
    e.setLow(3, 16.0f); // 110 Hz
    CHECK(e.magnitudeDb(30.0) >= 14.0);
    double minDb = 100.0;
    for (double f = 220.0; f <= 550.0; f += 5.0) minDb = std::min(minDb, e.magnitudeDb(f));
    CHECK(minDb < 0.0); // the inductor shelf's dip above the turnover
    CHECK_NEAR(e.magnitudeDb(5000.0), 0.0, 0.2);
}

TEST(eq_off_is_flat) {
    auto e = makeEq();
    e.setLow(2, 16.0f); e.setMid(3, 18.0f); e.setHigh(16.0f);
    e.setEnabled(false);
    for (double f : {20.0, 100.0, 1000.0, 10000.0, 20000.0})
        CHECK_NEAR(e.magnitudeDb(f), 0.0, 0.05);
    // Off positions are flat even with EQ In.
    auto f = makeEq();
    f.setLow(0, 16.0f); f.setMid(0, 18.0f); f.setHigh(0.0f);
    for (double hz : {20.0, 1000.0, 20000.0}) CHECK_NEAR(f.magnitudeDb(hz), 0.0, 0.05);
}

TEST(processed_sine_matches_magnitude) {
    auto e = makeEq();
    e.setMid(3, 12.0f); // 1.6 kHz
    const double hz = 1600.0;
    double peak = 0.0;
    for (int n = 0; n < (int) kFs / 2; ++n) {
        float y = e.process((float) std::sin(2.0 * M_PI * hz * n / kFs));
        if (n > (int) kFs / 4) peak = std::max(peak, (double) std::fabs(y));
    }
    CHECK_NEAR(20.0 * std::log10(peak), e.magnitudeDb(hz), 0.1);
}

TEST(switch_sweep_stable) {
    auto e = makeEq();
    std::mt19937 rng(1);
    std::uniform_real_distribution<float> d(-1.0f, 1.0f);
    bool finite = true;
    for (int n = 0; n < (int) kFs; ++n) {
        if (n % 64 == 0) {
            const int k = n / 64;
            e.setHpf(k % 5);
            e.setLow(k % 5, (float) ((k * 7) % 33 - 16));
            e.setMid(k % 7, (float) ((k * 5) % 37 - 18));
            e.setHigh((float) ((k * 3) % 33 - 16));
        }
        float y = e.process(d(rng));
        finite = finite && std::isfinite(y) && std::fabs(y) < 100.0f;
    }
    CHECK(finite);
}
