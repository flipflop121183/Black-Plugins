#pragma once
// BLK-73 linear filter section: high-pass, resonant low shelf, broad mid bell, 12 kHz high shelf.
// Every section is an analog prototype mapped with the bilinear transform, pre-warped at its corner.
// The plugin runs this at the oversampled rate, so warping near 20 kHz is negligible.
#include <array>
#include <cmath>
#include <algorithm>
#include <complex>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace blk73 {

// Stepped switch positions. Index 0 is "Off" where the hardware has one.
inline constexpr std::array<double, 5> kHpfFreqs  {0.0, 50.0, 80.0, 160.0, 300.0};
inline constexpr std::array<double, 5> kLowFreqs  {0.0, 35.0, 60.0, 110.0, 220.0};
inline constexpr std::array<double, 7> kMidFreqs  {0.0, 360.0, 700.0, 1600.0, 3200.0, 4800.0, 7200.0};
inline constexpr double kHighShelfHz = 12000.0;

inline constexpr double kLowShelfQ  = 1.4;   // > 0.707 gives the inductor "bump and dip"
inline constexpr double kHighShelfQ = 0.55;  // gentle, RC-like shelf

struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; // normalised, a0 == 1
    double s1 = 0, s2 = 0;                         // transposed direct form II state
    bool active = false;

    // Turning a section off also clears its memory, so nothing stale is replayed when it returns.
    void setIdentity() { b0 = 1; b1 = b2 = a1 = a2 = 0; active = false; reset(); }
    void set(double nb0, double nb1, double nb2, double na0, double na1, double na2) {
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0;
        active = true;
    }
    void reset() { s1 = s2 = 0; }

    float process(float xf) {
        if (!active) return xf;
        const double x = xf;
        const double y = b0 * x + s1;
        s1 = b1 * x - a1 * y + s2;
        s2 = b2 * x - a2 * y;
        // Flush denormals in the recursive state.
        if (std::fabs(s1) < 1e-30) s1 = 0;
        if (std::fabs(s2) < 1e-30) s2 = 0;
        return (float) y;
    }

    std::complex<double> response(double w) const {
        if (!active) return 1.0;
        const std::complex<double> z1 = std::polar(1.0, -w), z2 = z1 * z1;
        return (b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2);
    }

    // --- Designs (RBJ forms == bilinear transform of the analog prototype, pre-warped at f0) ---
    void designHighPass1(double fs, double f0) {
        const double k = std::tan(M_PI * f0 / fs);
        set(1.0, -1.0, 0.0, 1.0 + k, k - 1.0, 0.0);
    }
    void designHighPass2(double fs, double f0, double q) {
        const double w = 2 * M_PI * f0 / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void designPeak(double fs, double f0, double q, double dB) {
        const double A = std::pow(10.0, dB / 40.0), w = 2 * M_PI * f0 / fs;
        const double c = std::cos(w), al = std::sin(w) / (2 * q);
        set(1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void designLowShelf(double fs, double f0, double q, double dB) {
        const double A = std::pow(10.0, dB / 40.0), w = 2 * M_PI * f0 / fs;
        const double c = std::cos(w), al = std::sin(w) / (2 * q), sa = 2 * std::sqrt(A) * al;
        set(A * ((A + 1) - (A - 1) * c + sa), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa),
            (A + 1) + (A - 1) * c + sa, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa);
    }
    void designHighShelf(double fs, double f0, double q, double dB) {
        const double A = std::pow(10.0, dB / 40.0), w = 2 * M_PI * f0 / fs;
        const double c = std::cos(w), al = std::sin(w) / (2 * q), sa = 2 * std::sqrt(A) * al;
        set(A * ((A + 1) + (A - 1) * c + sa), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa),
            (A + 1) - (A - 1) * c + sa, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa);
    }
};

inline bool differs(float a, float b) { return a < b || a > b; }

// A biquad that crossfades (10 ms) from its old response to its new one whenever the change is a
// discrete switch (a stepped frequency, a section turning on or off). Continuous gain glides update
// the coefficients in place. The new filter starts from the old one's state, and the old one keeps
// running on the input during the fade, so neither path has a transient to expose.
struct FadingBiquad {
    Biquad cur, prev;
    float fade = 1.0f, step = 0.01f;

    void prepare(double fs) { step = (float) (1.0 / (0.010 * fs)); reset(); }
    void reset() { cur.reset(); prev.setIdentity(); fade = 1.0f; }

    template <typename Design>
    void change(bool discrete, Design&& design) {
        if (discrete) {
            prev = cur;           // old response, live state
            fade = 0.0f;
        }
        design(cur);
        if (discrete && cur.active && prev.active) { cur.s1 = prev.s1; cur.s2 = prev.s2; }
    }

    float process(float x) {
        const float y = cur.process(x);
        if (fade >= 1.0f) return y;
        const float yp = prev.process(x);
        fade += step;
        if (fade >= 1.0f) { fade = 1.0f; prev.setIdentity(); return y; }
        return yp + (y - yp) * fade;
    }
    std::complex<double> response(double w) const { return cur.response(w); }
};

class Eq {
public:
    void prepare(double sampleRate) {
        fs = sampleRate;
        for (auto* b : all()) b->prepare(fs);
        mixStep = (float) (1.0 / (0.010 * fs));
        eqMix = enabled ? 1.0f : 0.0f;
        rebuildHpf(false); rebuildLow(false); rebuildMid(false); rebuildHigh();
    }
    void reset() {
        for (auto* b : all()) b->reset();
        eqMix = enabled ? 1.0f : 0.0f;
    }

    void setEnabled(bool on) { enabled = on; }
    void setHpf(int idx) {
        idx = clampIdx(idx, kHpfFreqs.size());
        if (idx != hpfIdx) { hpfIdx = idx; rebuildHpf(true); }
    }
    void setLow(int idx, float dB) {
        idx = clampIdx(idx, kLowFreqs.size());
        const bool step = idx != lowIdx;
        if (step || differs(dB, lowDb)) { lowIdx = idx; lowDb = dB; rebuildLow(step); }
    }
    void setMid(int idx, float dB) {
        idx = clampIdx(idx, kMidFreqs.size());
        const bool step = idx != midIdx;
        if (step || differs(dB, midDb)) { midIdx = idx; midDb = dB; rebuildMid(step); }
    }
    void setHigh(float dB) { if (differs(dB, highDb)) { highDb = dB; rebuildHigh(); } }

    float process(float x) {
        x = hp1.process(x);
        x = hp2.process(x);
        // The bands always run, so EQ In crossfades between two live signals and never wakes
        // a filter with stale memory.
        const float y = high.process(mid.process(low.process(x)));
        const float target = enabled ? 1.0f : 0.0f;
        if (eqMix < target) eqMix = std::min(target, eqMix + mixStep);
        else if (eqMix > target) eqMix = std::max(target, eqMix - mixStep);
        return x + (y - x) * eqMix;
    }

    // Exact magnitude of the current settings, for tests and the UI curve.
    double magnitudeDb(double hz) const {
        const double w = 2 * M_PI * hz / fs;
        std::complex<double> h = hp1.response(w) * hp2.response(w);
        if (enabled) h *= low.response(w) * mid.response(w) * high.response(w);
        return 20.0 * std::log10(std::max(std::abs(h), 1e-12));
    }

private:
    static int clampIdx(int i, size_t n) { return i < 0 ? 0 : (i >= (int) n ? (int) n - 1 : i); }
    std::array<FadingBiquad*, 5> all() { return {&hp1, &hp2, &low, &mid, &high}; }

    void rebuildHpf(bool step) {
        const double f = kHpfFreqs[(size_t) hpfIdx];
        // 3rd-order Butterworth = 1st order + 2nd order (Q = 1) at the same corner: 18 dB/oct.
        hp1.change(step, [&](Biquad& b) { if (hpfIdx == 0) b.setIdentity(); else b.designHighPass1(fs, f); });
        hp2.change(step, [&](Biquad& b) { if (hpfIdx == 0) b.setIdentity(); else b.designHighPass2(fs, f, 1.0); });
    }
    // 0 dB is designed, not bypassed (the designs are exactly unity there), so a gain glide
    // through zero never toggles the section on and off.
    void rebuildLow(bool step) {
        low.change(step, [&](Biquad& b) {
            if (lowIdx == 0) b.setIdentity(); else b.designLowShelf(fs, kLowFreqs[(size_t) lowIdx], kLowShelfQ, lowDb);
        });
    }
    void rebuildMid(bool step) {
        // Inductor bell: broad at small settings, tighter as gain rises.
        const double q = 0.7 + 0.5 * std::fabs(midDb) / 18.0;
        mid.change(step, [&](Biquad& b) {
            if (midIdx == 0) b.setIdentity(); else b.designPeak(fs, kMidFreqs[(size_t) midIdx], q, midDb);
        });
    }
    void rebuildHigh() {
        high.change(false, [&](Biquad& b) { b.designHighShelf(fs, kHighShelfHz, kHighShelfQ, highDb); });
    }

    double fs = 48000.0;
    bool enabled = true;
    float eqMix = 1.0f, mixStep = 0.01f;
    int hpfIdx = 0, lowIdx = 0, midIdx = 0;
    float lowDb = 0, midDb = 0, highDb = 0;
    FadingBiquad hp1, hp2, low, mid, high;
};

} // namespace blk73
