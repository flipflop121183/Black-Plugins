#pragma once
// BLK-73 bus compressor, after the British diode-bridge compressor/limiter style:
// stereo-linked, stepped ratio and recovery (with a programme-dependent AUTO),
// fast/slow attack, makeup gain. AUTO recovery lengthens the release (100 ms → 1.5 s) the
// longer compression has been sustained, so transients let go quickly and dense material
// does not pump. Feed-forward with a soft 6 dB knee, so the static law
// is exact. Works on dBFS samples; threshold is in dBu (−18 dBFS == 0 dBu).
#include <algorithm>
#include <cmath>

namespace blk73 {

inline constexpr float kCompRatios[] = { 1.5f, 2.0f, 3.0f, 4.0f, 6.0f };
inline constexpr double kCompRecoverySec[] = { 0.1, 0.4, 0.8, 1.5 }; // index 4 = AUTO
inline constexpr int kCompRecoveryAuto = 4;

struct CompParams {
    bool in = false;
    float threshDb = 0.0f;  // dBu, −30 … +10
    int ratioIdx = 1;       // kCompRatios
    bool fast = false;      // attack 2 ms (fast) or 20 ms
    int recIdx = 1;         // kCompRecoverySec, or kCompRecoveryAuto
    float makeupDb = 0.0f;  // 0 … +20
};

class Compressor {
public:
    static constexpr double kKneeDb = 6.0;
    static constexpr double kDbuToDbfs = -18.0;

    // Gain reduction (positive dB) the gain computer asks for at a steady input level.
    static double staticGrDb(double inDbu, float threshDbu, float ratio) {
        const double over = inDbu - threshDbu, slope = 1.0 - 1.0 / ratio;
        if (2.0 * over <= -kKneeDb) return 0.0;
        if (2.0 * over < kKneeDb) {
            const double t = over + kKneeDb * 0.5;
            return slope * t * t / (2.0 * kKneeDb);
        }
        return slope * over;
    }

    void prepare(double sampleRate) {
        fs = sampleRate;
        detRelease = coef(0.030);
        mixCoef = coef(0.010);
        makeupCoef = coef(0.020);
        chargeUp = coef(3.0);
        chargeDown = coef(1.5);
        reset();
        snapParams();
    }

    void reset() { env = 0.0; gr = charge = 0.0; peakIn = peakOut = grMax = 0.0f; }

    void setParams(const CompParams& p) { target = p; }

    void snapParams() {
        inMix = target.in ? 1.0 : 0.0;
        makeup = target.makeupDb;
    }

    // l and r are processed in place; r may be null (mono).
    void process(float* l, float* r, int n) {
        const double ratio = kCompRatios[std::clamp(target.ratioIdx, 0, 4)];
        const double attack = coef(target.fast ? 0.002 : 0.020);
        const bool autoRec = target.recIdx >= kCompRecoveryAuto;
        const double fixedRelease = autoRec ? 0.0 : coef(kCompRecoverySec[std::clamp(target.recIdx, 0, 3)]);
        const double mixTarget = target.in ? 1.0 : 0.0;
        peakIn = peakOut = grMax = 0.0f;

        for (int i = 0; i < n; ++i) {
            const double xl = l[i], xr = r ? (double) r[i] : xl;
            const double det = std::max(std::fabs(xl), std::fabs(xr));
            env = det > env ? det : env + (det - env) * detRelease; // peak: instant attack, 30 ms decay
            const double levelDbu = 20.0 * std::log10(env + 1e-12) - kDbuToDbfs;
            const double want = staticGrDb(levelDbu, target.threshDb, (float) ratio);

            double release = fixedRelease;
            if (autoRec) {
                // `charge` (0..1) builds while the input asks for more than 1 dB of reduction
                // (not while recovering) and drains otherwise.
                const bool compressing = want > 1.0;
                charge += ((compressing ? 1.0 : 0.0) - charge) * (compressing ? chargeUp : chargeDown);
                release = 1.0 / ((0.1 + 1.4 * charge) * fs); // ≈ coef(τ) for τ·fs ≫ 1
            }
            gr += (want - gr) * (want > gr ? attack : release);

            inMix += (mixTarget - inMix) * mixCoef;
            makeup += (target.makeupDb - makeup) * makeupCoef;
            const bool out = !target.in && inMix < 1e-6; // fully out: exactly unity
            if (out) inMix = 0.0;
            const double g = out ? 1.0 : 1.0 + (std::pow(10.0, (makeup - gr) / 20.0) - 1.0) * inMix;

            const double yl = xl * g, yr = xr * g;
            l[i] = (float) yl;
            if (r) r[i] = (float) yr;
            peakIn = std::max(peakIn, (float) det);
            peakOut = std::max(peakOut, (float) std::max(std::fabs(yl), std::fabs(yr)));
            grMax = std::max(grMax, (float) (gr * inMix));
        }
    }

    // Meters for the last process() call: peaks in dBFS, the largest gain reduction in dB.
    float lastInPeakDb() const { return toDb(peakIn); }
    float lastOutPeakDb() const { return toDb(peakOut); }
    float lastGrDb() const { return grMax; }
    double currentGrDb() const { return gr * inMix; }

private:
    double coef(double seconds) const { return 1.0 - std::exp(-1.0 / (seconds * fs)); }
    static float toDb(float v) { return 20.0f * std::log10(std::max(v, 1e-6f)); }

    double fs = 48000.0;
    double detRelease = 0.0, mixCoef = 0.0, makeupCoef = 0.0, chargeUp = 0.0, chargeDown = 0.0;
    double env = 0.0, gr = 0.0, charge = 0.0, inMix = 0.0, makeup = 0.0;
    float peakIn = 0.0f, peakOut = 0.0f, grMax = 0.0f;
    CompParams target;
};

} // namespace blk73
