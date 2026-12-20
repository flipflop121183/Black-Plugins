#pragma once
// Non-linear building blocks for BLK-73. All work in "dBu units": 1.0 == 0 dBu.
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace blk73 {

// Padé [7/6] tanh, clamped to ±1. Error stays under 1e-6 for |x| < 3 and peaks near 1e-4 at
// |x| ≈ 5, where the clamp leaves a tiny slope kink (inaudible). Several times faster than
// std::tanh, which dominated the cost of the saturation stages at 4x-8x oversampling.
inline double fastTanh(double x) {
    if (x > 5.0) return 1.0;
    if (x < -5.0) return -1.0;
    const double x2 = x * x;
    const double num = x * (135135.0 + x2 * (17325.0 + x2 * (378.0 + x2)));
    const double den = 135135.0 + x2 * (62370.0 + x2 * (3150.0 + 28.0 * x2));
    const double y = num / den;
    return y > 1.0 ? 1.0 : (y < -1.0 ? -1.0 : y);
}

inline double flushDenormal(double v) { return std::fabs(v) < 1e-30 ? 0.0 : v; }

// One-pole DC blocker (high-pass).
struct DcBlocker {
    double r = 0.9998, x1 = 0, y1 = 0;
    void prepare(double fs, double hz) { r = std::exp(-2.0 * M_PI * hz / fs); reset(); }
    void reset() { x1 = y1 = 0; }
    double process(double x) {
        const double y = x - x1 + r * y1;
        x1 = x; y1 = flushDenormal(y);
        return y1;
    }
};

// Single-ended Class-A gain stage. A biased tanh gives the asymmetric transfer curve of a
// single transistor stage: second harmonic first, odd harmonics as it is pushed. Small-signal
// gain is normalised to 1 and the bias offset is removed, so silence in gives silence out.
struct ClassAStage {
    double clip = 20.0;   // dBu units at which the stage runs out of headroom
    double bias = 0.1;    // asymmetry
    double tb = 0, norm = 1;
    DcBlocker dc;

    void prepare(double fs, double clipLevel, double asym) {
        clip = clipLevel; bias = asym;
        tb = fastTanh(bias); // same curve as process(), so 0 in gives exactly 0 out
        norm = 1.0 - tb * tb; // sech^2(bias): slope at the operating point
        dc.prepare(fs, 4.0);
    }
    void reset() { dc.reset(); }
    double process(double x) {
        const double y = clip * (fastTanh(x / clip + bias) - tb) / norm;
        return dc.process(y);
    }
};

// Transformer core saturation in the flux domain.
// Flux is the integral of the voltage, so for the same level a low note drives the core much
// harder than a high one. We integrate to estimate flux, apply a soft saturation to it, and
// add the time derivative of the flux error back to the signal. The result: distortion that
// grows as frequency falls, with harmonics that sit on the low end, as in a real transformer.
// A small hysteresis term (flux lags its own direction) thickens the low end at high level.
struct Transformer {
    double fs = 48000, wRef = 2 * M_PI * 20.0;
    double leak = 0.9999, satLevel = 4.0, hyst = 0.0;
    double phi = 0, ePrev = 0, dirState = 0, dirCoef = 0.005;

    // satLevel: flux (in dBu units at refHz) where the core starts to saturate.
    void prepare(double sampleRate, double saturationLevel, double hysteresis, double refHz = 20.0) {
        fs = sampleRate; satLevel = saturationLevel; hyst = hysteresis;
        wRef = 2 * M_PI * refHz;
        leak = std::exp(-2.0 * M_PI * 3.0 / fs); // integrator leaks below ~3 Hz so DC cannot build up
        dirCoef = 1.0 - std::exp(-2.0 * M_PI * 150.0 / fs); // direction sensed below ~150 Hz
        reset();
    }
    void reset() { phi = ePrev = dirState = 0; }

    double process(double x) {
        phi = flushDenormal(leak * phi + x * wRef / fs);
        // Hysteresis: the operating point on the curve lags the direction of travel (the input
        // voltage is the flux's rate of change). The lag scales with |flux|, so it only matters where
        // the core is driven. Direction is sensed from a low-passed voltage: a raw one flips within
        // samples when quiet treble rides on bass, and differentiating that flip produced spikes.
        // Only the non-linear part of the curve is fed back: at low level the transformer is transparent.
        dirState = flushDenormal(dirState + (x - dirState) * dirCoef);
        const double p = phi - hyst * std::fabs(phi) * fastTanh(8.0 * dirState / satLevel);
        const double e = satLevel * fastTanh(p / satLevel) - p;
        const double d = (e - ePrev) * fs / wRef; // back to the voltage domain
        ePrev = flushDenormal(e);
        return x + d;
    }
};

} // namespace blk73
