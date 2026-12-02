// Grave808 DSP engine - header-only, no dependencies.
// Signal flow (per channel):
//   in -> [2x oversample] -> Drive -> Fat saturator (+Chaos mod) -> 5 FX slots -> [downsample]
//      -> Bass Guard (swap the sub band of the wet signal back to the clean sub) -> DC block
//      -> Mix with latency-aligned dry -> Output gain -> safety soft clip
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace g808
{
constexpr double kPi = 3.14159265358979323846;
constexpr int kNumSlots = 5;

enum SlotType { Off = 0, Fold, Attack, Crush, Saturate, Clip, Ring, kNumSlotTypes };

struct SlotParams
{
    int type = Off;
    float amt = 0.5f;  // 0..1
    float tone = 0.5f; // 0..1 (meaning depends on type)
    float mix = 1.0f;  // 0..1
};

struct Params
{
    float driveDb = 6.0f;  // -12..24
    float chaos = 0.0f;    // 0..1
    float fat = 0.3f;      // 0..1
    float mix = 1.0f;      // 0..1
    float guard = 0.5f;    // 0..1  how much clean sub replaces the processed sub
    float guardHz = 70.0f; // 30..150
    float outDb = 0.0f;    // -24..12
    float mood = 0.0f;     // -1 (calm) .. +1 (distortion) macro
    float toneHz = 20000.0f; // post low-pass 200..20000
    float soften = 0.0f;   // 0..1 treble tilt-down / rounding
    float subDb = 0.0f;    // -6..+9 low shelf at 60 Hz
    std::array<SlotParams, kNumSlots> slot {};
};

// ---------------------------------------------------------------- helpers
inline float dbToLin (float db) { return std::pow (10.0f, db * 0.05f); }

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    inline float process (float xf)
    {
        const double x = xf;
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }
    void reset() { z1 = z2 = 0; }
    void set (double fs, double f, bool highpass, double q = 0.70710678118)
    {
        f = std::min (f, fs * 0.45);
        const double w = 2.0 * kPi * f / fs, c = std::cos (w), s = std::sin (w), al = s / (2.0 * q);
        const double a0 = 1.0 + al;
        if (! highpass) { b0 = (1 - c) / 2 / a0; b1 = (1 - c) / a0; b2 = b0; }
        else            { b0 = (1 + c) / 2 / a0; b1 = -(1 + c) / a0; b2 = b0; }
        a1 = -2.0 * c / a0;
        a2 = (1.0 - al) / a0;
    }
};

inline void setLowShelf (Biquad& b, double fs, double f, double gainDb)
{
    const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * kPi * f / fs;
    const double c = std::cos (w), sn = std::sin (w), al = sn / 2.0 * std::sqrt (2.0); // S = 1
    const double t = 2.0 * std::sqrt (A) * al;
    const double a0 = (A + 1) + (A - 1) * c + t;
    b.b0 = A * ((A + 1) - (A - 1) * c + t) / a0;
    b.b1 = 2 * A * ((A - 1) - (A + 1) * c) / a0;
    b.b2 = A * ((A + 1) - (A - 1) * c - t) / a0;
    b.a1 = -2 * ((A - 1) + (A + 1) * c) / a0;
    b.a2 = ((A + 1) + (A - 1) * c - t) / a0;
}

// Linkwitz-Riley 4th order: two cascaded Butterworth sections
struct LR4
{
    Biquad a, b;
    void set (double fs, double f, bool hp) { a.set (fs, f, hp); b.set (fs, f, hp); }
    inline float process (float x) { return b.process (a.process (x)); }
    void reset() { a.reset(); b.reset(); }
};

struct OnePole
{
    float z = 0;
    inline float lp (float x, float a) { z += a * (x - z); return z; }
};

struct EnvFollower
{
    float e = 0;
    inline float process (float x, float atk, float rel)
    {
        const float r = std::fabs (x);
        e += (r > e ? atk : rel) * (r - e);
        return e;
    }
};

// Windowed-sinc half-band-ish FIR used for 2x up/down sampling
struct FIR
{
    static constexpr int N = 47;
    std::array<float, N> h {};
    std::array<float, N> buf {};
    int pos = 0;
    void design()
    {
        const double fc = 0.25; // cycles/sample at the 2x rate => original Nyquist
        double sum = 0;
        for (int i = 0; i < N; ++i)
        {
            const double m = i - (N - 1) / 2.0;
            const double sinc = (m == 0.0) ? 2.0 * fc : std::sin (2.0 * kPi * fc * m) / (kPi * m);
            const double t = (double) i / (N - 1);
            const double win = 0.42 - 0.5 * std::cos (2 * kPi * t) + 0.08 * std::cos (4 * kPi * t); // Blackman
            h[(size_t) i] = (float) (sinc * win);
            sum += sinc * win;
        }
        for (auto& v : h) v = (float) (v / sum);
    }
    void reset() { buf.fill (0); pos = 0; }
    inline float push (float x)
    {
        buf[(size_t) pos] = x;
        float acc = 0;
        int idx = pos;
        for (int k = 0; k < N; ++k)
        {
            acc += h[(size_t) k] * buf[(size_t) idx];
            if (--idx < 0) idx = N - 1;
        }
        if (++pos >= N) pos = 0;
        return acc;
    }
};

inline float satCurve (float v, float k, float bias)
{
    return (std::tanh (k * v + bias) - std::tanh (bias)) / std::tanh (k);
}

// ---------------------------------------------------------------- engine
class Engine
{
public:
    static constexpr int kMaxCh = 2;
    static constexpr int kLatency = (FIR::N - 1) / 2; // base-rate samples (23)

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        fs2 = 2.0 * sampleRate;
        for (auto& c : ch) c.init();
        smoothA = 1.0f - std::exp (-1.0f / (0.015f * (float) fs));
        reset();
    }
    void reset()
    {
        for (auto& c : ch) c.reset();
        cur = target;
        first = true;
    }
    static int latency() { return kLatency; }

    void process (float* const* io, int numChannels, int numSamples, const Params& p)
    {
        target = applyMood (p);
        if (first) { cur = p; first = false; }
        numChannels = std::min (numChannels, kMaxCh);
        const float gA = smoothA;

        for (int n = 0; n < numSamples; ++n)
        {
            // parameter smoothing (shared by channels)
            smooth (cur.driveDb, target.driveDb, gA);
            smooth (cur.chaos, target.chaos, gA);
            smooth (cur.fat, target.fat, gA);
            smooth (cur.mix, target.mix, gA);
            smooth (cur.guard, target.guard, gA);
            smooth (cur.outDb, target.outDb, gA);
            smooth (cur.guardHz, target.guardHz, gA);
            smooth (cur.toneHz, target.toneHz, gA);
            smooth (cur.soften, target.soften, gA);
            smooth (cur.subDb, target.subDb, gA);
            for (int s = 0; s < kNumSlots; ++s)
            {
                cur.slot[(size_t) s].type = target.slot[(size_t) s].type;
                smooth (cur.slot[(size_t) s].amt,  target.slot[(size_t) s].amt,  gA);
                smooth (cur.slot[(size_t) s].tone, target.slot[(size_t) s].tone, gA);
                smooth (cur.slot[(size_t) s].mix,  target.slot[(size_t) s].mix,  gA);
            }
            if ((n & 31) == 0)
                updateCrossover();

            for (int c = 0; c < numChannels; ++c)
                io[c][n] = ch[(size_t) c].tick (io[c][n], cur, fs2);
        }
    }

private:
    static constexpr float kPiF = (float) kPi;

    static Params applyMood (Params p)
    {
        const float m = p.mood;
        if (m > 0.0f)
        {
            p.driveDb += 18.0f * m;
            p.fat += (1.0f - p.fat) * 0.6f * m;
            p.chaos = std::min (1.0f, p.chaos + 0.5f * m);
            for (auto& sl : p.slot) sl.amt += (1.0f - sl.amt) * 0.4f * m;
        }
        else if (m < 0.0f)
        {
            const float k = -m;
            p.driveDb = p.driveDb > 0.0f ? p.driveDb * (1.0f - k) : p.driveDb;
            p.fat *= (1.0f - k);
            p.chaos *= (1.0f - k);
            for (auto& sl : p.slot) sl.mix *= (1.0f - k);
            p.toneHz = std::min (p.toneHz, 20000.0f * std::pow (0.05f, k)); // down to ~1 kHz
            p.soften += (1.0f - p.soften) * 0.7f * k;
        }
        return p;
    }

    static inline void smooth (float& c, float t, float a) { c += a * (t - c); }

    void updateCrossover()
    {
        for (auto& c : ch) c.setCrossover (fs, cur.guardHz, cur.toneHz, cur.subDb);
    }

    // ------------------------------------------------------------ channel
    struct Channel
    {
        FIR up, down;
        std::array<float, 64> dryBuf {};
        int dryPos = 0;
        LR4 lpWet, hpWet, lpDry;
        float dcX = 0, dcY = 0;

        // chaos
        uint32_t rng = 0x1234567u;
        float chaosTarget = 0, chaosVal = 0;
        double chaosPhase = 0;
        EnvFollower env;

        struct SlotState
        {
            OnePole lp1, lp2;
            EnvFollower fast, slow;
            float held = 0;
            int holdCount = 0;
            double phase = 0;
        };
        std::array<SlotState, kNumSlots> st {};

        void init() { up.design(); down.design(); }
        void reset()
        {
            up.reset(); down.reset(); dryBuf.fill (0); dryPos = 0;
            lpWet.reset(); hpWet.reset(); lpDry.reset();
            dcX = dcY = 0; toneA.reset(); toneB.reset(); shelf.reset(); softZ = 0;
            rng = 0x1234567u; chaosTarget = chaosVal = 0; chaosPhase = 0; env = {};
            for (auto& s : st) s = {};
        }
        Biquad toneA, toneB, shelf;
        float softZ = 0;
        void setCrossover (double fs, float f, float toneHz, float subDb)
        {
            lpWet.set (fs, f, false); hpWet.set (fs, f, true); lpDry.set (fs, f, false);
            toneA.set (fs, toneHz, false); toneB.set (fs, toneHz, false);
            setLowShelf (shelf, fs, 60.0, subDb);
        }
        inline float rand01()
        {
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            return (float) (rng & 0xFFFFFF) / 8388608.0f - 1.0f; // -1..1
        }

        // one oversampled sample through the whole nonlinear chain
        inline float shape (float v, const Params& p, double fs2)
        {
            const float fsf = (float) fs2;

            // ---- chaos: smoothed sample&hold noise + envelope follower
            const double rate = 3.0 + 25.0 * p.chaos;
            chaosPhase += rate / fs2;
            if (chaosPhase >= 1.0) { chaosPhase -= 1.0; chaosTarget = rand01(); }
            chaosVal += (1.0f - std::exp (-1.0f / (0.025f * fsf))) * (chaosTarget - chaosVal);
            const float rnd = chaosVal;

            // ---- drive
            const float g = dbToLin (p.driveDb) * (1.0f + 0.6f * p.chaos * rnd);
            v *= g;
            const float envN = std::min (1.5f, env.process (v, 1.0f - std::exp (-1.0f / (0.001f * fsf)),
                                                                 1.0f - std::exp (-1.0f / (0.100f * fsf))));

            // ---- fat saturator (asymmetric -> even harmonics)
            if (p.fat > 0.0001f || p.chaos > 0.0001f)
            {
                const float k = 1.0f + 3.0f * p.fat;
                const float b = 0.5f * p.fat + 0.4f * p.chaos * (0.7f * rnd + 0.3f * envN);
                const float y = satCurve (v, k, b);
                v += std::max (p.fat, 0.0f) * (y - v);
            }

            // ---- FX chain
            for (int s = 0; s < kNumSlots; ++s)
            {
                const SlotParams& sp = p.slot[(size_t) s];
                if (sp.type == Off || sp.mix <= 0.0001f) continue;
                v = runSlot (v, sp, st[(size_t) s], fs2, rnd);
            }
            return v;
        }

        inline float toneLP (SlotState& s, float x, float tone, float fs2f)
        {
            const float f = 300.0f * std::pow (60.0f, tone); // 300 Hz .. 18 kHz
            const float a = 1.0f - std::exp (-2.0f * kPiF * f / fs2f);
            return s.lp2.lp (s.lp1.lp (x, a), a);
        }

        inline float runSlot (float in, const SlotParams& sp, SlotState& s, double fs2, float /*rnd*/)
        {
            const float fs2f = (float) fs2;
            float w = in;
            switch (sp.type)
            {
                case Fold:
                {
                    const float gain = 1.0f + sp.amt * 10.0f;
                    w = std::sin (in * gain);
                    w = toneLP (s, w, sp.tone, fs2f);
                    break;
                }
                case Attack:
                {
                    const float aF = 1.0f - std::exp (-1.0f / (0.0003f * fs2f));
                    const float rF = 1.0f - std::exp (-1.0f / (0.015f * fs2f));
                    const float aS = 1.0f - std::exp (-1.0f / (0.015f * fs2f));
                    const float rS = 1.0f - std::exp (-1.0f / (0.150f * fs2f));
                    const float f = s.fast.process (in, aF, rF);
                    const float sl = s.slow.process (in, aS, rS);
                    float d = (f - sl) / (sl + 0.02f);
                    d = std::min (3.0f, std::max (-0.5f, d));
                    w = in * (1.0f + sp.amt * 2.5f * d);
                    w = toneLP (s, w, sp.tone, fs2f);
                    break;
                }
                case Crush:
                {
                    const float bits = 16.0f - sp.amt * 13.0f;
                    const float q = std::pow (2.0f, bits - 1.0f);
                    const int hold = 1 + (int) (sp.tone * 23.0f);
                    if (s.holdCount <= 0) { s.held = std::round (in * q) / q; s.holdCount = hold; }
                    --s.holdCount;
                    w = s.held;
                    break;
                }
                case Saturate:
                {
                    const float k = 1.0f + sp.amt * 9.0f;
                    const float bias = (sp.tone - 0.5f) * 1.2f;
                    w = satCurve (in, k, bias);
                    break;
                }
                case Clip:
                {
                    const float th = 1.0f - sp.amt * 0.9f;
                    const float pw = 1.5f + sp.tone * 10.0f;
                    const float a = std::fabs (in) / th;
                    w = in / std::pow (1.0f + std::pow (a, pw), 1.0f / pw);
                    break;
                }
                case Ring:
                {
                    const double f = 20.0 * std::pow (100.0, (double) sp.tone);
                    s.phase += f / fs2; if (s.phase >= 1.0) s.phase -= 1.0;
                    const float m = (float) std::sin (2.0 * kPi * s.phase);
                    w = in * ((1.0f - sp.amt) + sp.amt * m);
                    break;
                }
                default: break;
            }
            return in + sp.mix * (w - in);
        }

        inline float tick (float x, const Params& p, double fs2)
        {
            // dry path delayed to match oversampler latency
            const float dry = dryBuf[(size_t) dryPos];
            dryBuf[(size_t) dryPos] = x;
            if (++dryPos >= kLatency) dryPos = 0;
            // (ring buffer of length kLatency => delay of kLatency samples)

            // 2x up (zero-stuff, gain 2), nonlinear, down
            const float u0 = up.push (2.0f * x);
            const float u1 = up.push (0.0f);
            const float w0 = shape (u0, p, fs2);
            const float w1 = shape (u1, p, fs2);
            const float y = down.push (w0);
            down.push (w1);

            // bass guard
            const float lowW = lpWet.process (y);
            const float highW = hpWet.process (y);
            const float lowC = lpDry.process (dry);
            float wet = highW + lowW + p.guard * (lowC - lowW);

            // DC block (very low corner so 808 fundamentals survive)
            const float R = 0.9993f;
            const float dcOut = wet - dcX + R * dcY;
            dcX = wet; dcY = dcOut; wet = dcOut;

            // calm / tone section: sub shelf, soften (treble roll-off), tone low-pass
            wet = shelf.process (wet);
            if (p.soften > 0.0001f)
            {
                const float a = 1.0f - std::exp (-2.0f * kPiF * 2500.0f / (float) (fs2 * 0.5));
                softZ += a * (wet - softZ);
                wet += p.soften * (softZ - wet);
            }
            if (p.toneHz < 19000.0f) wet = toneB.process (toneA.process (wet));

            float out = dry + p.mix * (wet - dry);
            out *= dbToLin (p.outDb);

            // safety soft clip above 0.9
            const float a = std::fabs (out);
            if (a > 0.9f) out = std::copysign (0.9f + 0.1f * std::tanh ((a - 0.9f) / 0.1f), out);
            return out;
        }
    };

    double fs = 44100, fs2 = 88200;
    float smoothA = 0.001f;
    bool first = true;
    Params cur, target;
    std::array<Channel, kMaxCh> ch;
};

} // namespace g808
