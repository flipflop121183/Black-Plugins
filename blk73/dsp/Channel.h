#pragma once
// One BLK-73 channel at the oversampled rate:
//   [Mic: input transformer] -> gain -> Class-A preamp -> HPF/EQ -> Class-A output stage
//   -> output transformer -> [auto gain]
// Calibration: -18 dBFS == 0 dBu. Internally 1.0 == 0 dBu.
#include "Filters.h"
#include "Saturation.h"
#include <algorithm>

namespace blk73 {

inline constexpr double kUnitsPerFullScale = 7.943282347242815; // 10^(18/20)

struct ChannelParams {
    float gainDb = 0.0f;   // stepped −20..+30 in 5 dB steps
    bool mic = false;      // Mic engages the input transformer
    int hpfIdx = 0;        // kHpfFreqs
    int lowIdx = 0;        // kLowFreqs
    float lowDb = 0.0f;    // ±16
    int midIdx = 0;        // kMidFreqs
    float midDb = 0.0f;    // ±18
    float highDb = 0.0f;   // ±16
    bool eqIn = true;
    bool autoGain = false;
};

class Channel {
public:
    void prepare(double sampleRate) {
        fs = sampleRate;
        inputXfmr.prepare(fs, 2.5, 0.15);
        preamp.prepare(fs, 20.0, 0.08);
        outputStage.prepare(fs, 25.0, 0.12);
        outputXfmr.prepare(fs, 10.0, 0.10);
        eq.prepare(fs);
        smoothCoef = 1.0 - std::exp(-1.0 / (0.010 * fs));   // 10 ms gain glide
        eqStep = 1.0f - (float) std::exp(-(double) kChunk / (0.030 * fs)); // 30 ms EQ glide
        applyEq(true);
        snapParams();
        reset();
    }

    void reset() {
        inputXfmr.reset(); preamp.reset(); outputStage.reset(); outputXfmr.reset(); eq.reset();
    }

    void setParams(const ChannelParams& p) { target = p; }

    // Jump smoothed values straight to the targets (on load / prepare).
    void snapParams() {
        gainLin = targetGainLin();
        autoMix = target.autoGain ? 1.0 : 0.0;
        micMix = target.mic ? 1.0 : 0.0;
        untilEqUpdate = 0;
        current = target;
        applyEq(true);
    }

    void process(float* data, int n) {
        const double gTarget = targetGainLin();
        const double autoTarget = target.autoGain ? 1.0 : 0.0;
        const double micTarget = target.mic ? 1.0 : 0.0;
        for (int i = 0; i < n; ++i) {
            // EQ glides advance every kChunk samples counted across calls, so their speed and the
            // output do not depend on the host's block size.
            if (--untilEqUpdate <= 0) { applyEq(false); untilEqUpdate = kChunk; }
            gainLin += (gTarget - gainLin) * smoothCoef;
            autoMix += (autoTarget - autoMix) * smoothCoef;
            double x = data[i] * kUnitsPerFullScale;
            // The input transformer always runs, so its flux tracks the signal (and decays in
            // silence) while Line is selected; Mic crossfades its output in and out.
            micMix += (micTarget - micMix) * smoothCoef;
            const double xf = inputXfmr.process(x);
            x += (xf - x) * micMix;
            x = preamp.process(x * gainLin);
            x = eq.process((float) x);
            x = outputStage.process(x);
            x = outputXfmr.process(x);
            // Auto Gain glides in and out; when fully on, compensation tracks the smoothed gain exactly.
            x *= autoMix / gainLin + (1.0 - autoMix);
            data[i] = (float) (x / kUnitsPerFullScale);
        }
    }

    const Eq& equaliser() const { return eq; }

private:
    static constexpr int kChunk = 32;

    double targetGainLin() const { return std::pow(10.0, target.gainDb / 20.0); }

    static float approach(float cur, float tgt, float step) {
        const float v = cur + (tgt - cur) * step;
        return std::fabs(tgt - v) < 0.01f ? tgt : v;
    }

    void applyEq(bool snap) {
        if (snap) { current.lowDb = target.lowDb; current.midDb = target.midDb; current.highDb = target.highDb; }
        else {
            current.lowDb = approach(current.lowDb, target.lowDb, eqStep);
            current.midDb = approach(current.midDb, target.midDb, eqStep);
            current.highDb = approach(current.highDb, target.highDb, eqStep);
        }
        eq.setEnabled(target.eqIn);
        eq.setHpf(target.hpfIdx);
        eq.setLow(target.lowIdx, current.lowDb);
        eq.setMid(target.midIdx, current.midDb);
        eq.setHigh(current.highDb);
    }

    double fs = 48000.0, smoothCoef = 0.01, gainLin = 1.0, autoMix = 0.0, micMix = 0.0;
    int untilEqUpdate = 0;
    float eqStep = 0.1f;
    ChannelParams target, current;
    Transformer inputXfmr, outputXfmr;
    ClassAStage preamp, outputStage;
    Eq eq;
};

} // namespace blk73
