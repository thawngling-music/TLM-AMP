#pragma once
// v0.17.10 own-DSP additions: Dattorro-style plate (clean-room from the
// published topology, J. Dattorro, JAES 45(9) 1997 "Effect Design
// Part 1" - delay lengths/gains are the published constants, all code
// here is TLM's own), Velvet Drive transparent boost (BSD-3 model data
// in VelvetModels.h running on RTNeural + own biquads), power-amp
// sag/bias/speaker-load, and a K-weighted loudness meter for preset
// loudness matching. No third-party code in this file.
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <vector>
#include <RTNeural/RTNeural.h>
#include "VelvetModels.h"

namespace tlm10
{

inline float sanitize (float x, float limit = 8.0f)
{
    return std::isfinite (x) ? std::clamp (x, -limit, limit) : 0.0f;
}

// Fractional delay line (linear interpolation), fixed max length.
struct DelayF
{
    std::vector<float> buf;
    int w = 0;
    void prepare (int maxLen) { buf.assign ((size_t) std::max (16, maxLen), 0.0f); w = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    void push (float x)
    {
        if (buf.empty()) return;
        buf[(size_t) w] = x;
        w = (w + 1) % (int) buf.size();
    }
    float read (float delaySamples) const
    {
        if (buf.empty()) return 0.0f;
        const int n = (int) buf.size();
        float d = std::clamp (delaySamples, 1.0f, (float) n - 2.0f);
        const int i0 = (int) d;
        const float fr = d - (float) i0;
        const int a = ((w - i0) % n + n) % n;
        const int b = ((w - i0 - 1) % n + n) % n;
        return buf[(size_t) a] * (1.0f - fr) + buf[(size_t) b] * fr;
    }
    // allpass: y = -g*x + read(d); push(x + g*y)
    float allpass (float x, float delaySamples, float g)
    {
        const float y = read (delaySamples) - g * x;
        push (x + g * y);
        return y;
    }
};

// ------------------------------------------------------------------
// PLATE: figure-of-eight tank plate in the Dattorro topology.
// Wet-only output; the processor mixes send-style like SPRING/HALL.
// Knobs (0..1): size (tank scale + decay time), damp (HF loss).
struct PlateVerb
{
    double sr = 48000.0;
    float size01 = 0.5f, damp01 = 0.5f;
    DelayF inAp[4];
    // tank branch A / B
    DelayF modAp[2], delay1[2], ap2[2], delay2[2];
    float lpState[2] { 0, 0 };       // damping low-pass per branch
    float bwState = 0.0f;            // input bandwidth low-pass
    float lfoPhase = 0.0f;
    float tankFb[2] { 0, 0 };        // cross-coupled feedback
    static constexpr float refRate = 29761.0f;   // published design rate

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const float s = (float) (sr / refRate) * 1.6f;   // headroom for size up to ~1.4
        auto len = [s] (float base) { return (int) (base * s) + 64; };
        const float inLens[4] = { 142, 107, 379, 277 };
        for (int i = 0; i < 4; ++i) inAp[i].prepare (len (inLens[i]));
        const float modLens[2] = { 672, 908 }, d1[2] = { 4453, 4217 };
        const float apLens[2] = { 1800, 2656 }, d2[2] = { 3720, 3163 };
        for (int b = 0; b < 2; ++b)
        {
            modAp[b].prepare (len (modLens[b]));
            delay1[b].prepare (len (d1[b]));
            ap2[b].prepare (len (apLens[b]));
            delay2[b].prepare (len (d2[b]));
        }
        reset();
    }
    void reset()
    {
        for (auto& d : inAp) d.clear();
        for (int b = 0; b < 2; ++b)
        {
            modAp[b].clear(); delay1[b].clear(); ap2[b].clear(); delay2[b].clear();
            lpState[b] = 0.0f; tankFb[b] = 0.0f;
        }
        bwState = 0.0f; lfoPhase = 0.0f;
    }

    // in: mono send. outL/outR: wet only (added by caller with mix).
    void process (const float* in, float* outL, float* outR, int n)
    {
        const float scale = (float) (sr / refRate) * (0.65f + 0.75f * size01);
        const float decay = 0.48f + 0.44f * size01;   // harness: tail was too short at 0.30+0.62*size              // tank feedback gain
        const float dampCoef = 0.92f - 0.75f * damp01;           // LP coefficient in tank
        const float bwCoef = 0.98f - 0.55f * damp01;             // input bandwidth
        const float inLens[4] = { 142, 107, 379, 277 };
        const float inGains[4] = { 0.75f, 0.75f, 0.625f, 0.625f };
        const float modLens[2] = { 672, 908 }, d1[2] = { 4453, 4217 };
        const float apLens[2] = { 1800, 2656 }, d2[2] = { 3720, 3163 };
        const float lfoInc = 0.9f / (float) sr;                   // ~0.9 Hz tank modulation

        for (int i = 0; i < n; ++i)
        {
            float x = sanitize (in[i], 4.0f) * 0.85f;
            bwState += bwCoef * (x - bwState);
            x = bwState;
            for (int a = 0; a < 4; ++a)
                x = inAp[a].allpass (x, inLens[a] * scale, inGains[a]);

            lfoPhase += lfoInc;
            if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
            const float lfo = std::sin (6.2831853f * lfoPhase) * 8.0f * scale;

            float branchOut[2];
            for (int b = 0; b < 2; ++b)
            {
                float y = x + tankFb[1 - b] * decay;
                y = modAp[b].allpass (y, modLens[b] * scale + (b == 0 ? lfo : -lfo), 0.70f);
                delay1[b].push (y);
                y = delay1[b].read (d1[b] * scale);
                lpState[b] += dampCoef * (y - lpState[b]);
                y = lpState[b] * decay;
                y = ap2[b].allpass (y, apLens[b] * scale, 0.50f);
                delay2[b].push (y);
                branchOut[b] = delay2[b].read (d2[b] * scale);
            }
            tankFb[0] = sanitize (branchOut[0], 4.0f);
            tankFb[1] = sanitize (branchOut[1], 4.0f);

            // Output taps (published tap positions, simplified to the
            // two branch ends + cross taps for stereo spread).
            outL[i] = sanitize (branchOut[0] * 1.25f + delay1[1].read (2666.0f * scale) * 0.35f
                                - ap2[1].read (1913.0f * scale) * 0.30f, 4.0f);
            outR[i] = sanitize (branchOut[1] * 1.25f + delay1[0].read (2666.0f * scale) * 0.35f
                                - ap2[0].read (1913.0f * scale) * 0.30f, 4.0f);
        }
    }
};

// ------------------------------------------------------------------
// VELVET DRIVE: transparent boost. Gain stage = crossfade between the
// two nearest BSD-3 GRU models (gain steps 0/25/50/75/100) on the
// existing RTNeural; input HP + tone shelf are own one-pole/biquad
// stages. Mono, pre-amp position. Models were trained at an
// unspecified rate (assumed ~48 kHz, as is standard for this model
// family); it runs at host rate - character shifts slightly at
// 44.1/96 kHz, noted in FIX-NOTES as ear-test item.
struct VelvetDrive
{
    std::unique_ptr<RTNeural::Model<float>> models[5];
    bool ready = false;
    double sr = 48000.0;
    float hpState = 0.0f, toneLpState = 0.0f, toneLpState2 = 0.0f, dcState = 0.0f;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        hpState = toneLpState = toneLpState2 = dcState = 0.0f;
        if (ready)
        {
            for (auto& m : models) if (m) m->reset();
            return;
        }
        ready = true;
        for (int i = 0; i < 5; ++i)
        {
            try
            {
                // Build the GRU+dense model directly from the embedded
                // weights (no JSON parse, no temp files at runtime).
                const auto& w = tlmvelvet::models[i];
                auto toVec = [] (const auto& mat)
                {
                    std::vector<std::vector<float>> v;
                    for (const auto& row : mat)
                        v.emplace_back (std::begin (row), std::end (row));
                    return v;
                };
                auto* gru = new RTNeural::GRULayer<float> (1, 8);
                gru->setWVals (toVec (w.w));
                gru->setUVals (toVec (w.u));
                gru->setBVals (toVec (w.b));
                auto* dense = new RTNeural::Dense<float> (8, 1);
                // JSON kernel is [in][out]; RTNeural wants [out][in].
                std::vector<std::vector<float>> denseW (1, std::vector<float> (8));
                for (int i = 0; i < 8; ++i) denseW[0][(size_t) i] = w.denseW[i][0];
                dense->setWeights (denseW);
                dense->setBias (w.denseB);
                models[i] = std::make_unique<RTNeural::Model<float>> (1);
                models[i]->addLayer (gru);
                models[i]->addLayer (dense);
                models[i]->reset();
            }
            catch (...) { models[i].reset(); }
            if (models[i] == nullptr) ready = false;
        }
    }
    void reset()
    {
        for (auto& m : models) if (m) m->reset();
        hpState = toneLpState = toneLpState2 = dcState = 0.0f;
    }
    bool isReady() const { return ready; }

    // gain01/tone01/level01 from knobs 0..10. In place, mono.
    void process (float* x, int n, float gain01, float tone01, float level01)
    {
        if (! ready) return;
        const float pos = std::clamp (gain01, 0.0f, 1.0f) * 4.0f;
        const int lo = std::min (3, (int) pos);
        const float frac = pos - (float) lo;
        const float inGain = 0.45f + 0.95f * gain01;
        const float outGain = (0.16f + 1.05f * level01) * (1.05f - 0.38f * gain01);   // harness: default was +8 dB, now boost-like
        // tone: blend toward a low-passed copy (dark) or add HF (bright)
        const float toneCoef = 1.0f - std::exp (-6.2831853f * 2800.0f / (float) sr);
        const float hpCoef = 1.0f - std::exp (-6.2831853f * 95.0f / (float) sr);
        const float dark = std::max (0.0f, 0.5f - tone01) * 1.4f;    // 0..0.7
        const float bright = std::max (0.0f, tone01 - 0.5f) * 1.1f;  // 0..0.55
        for (int i = 0; i < n; ++i)
        {
            float v = sanitize (x[i], 4.0f);
            hpState += hpCoef * (v - hpState);
            v = (v - hpState) * inGain;
            float inArr[1] = { v };
            float y = 0.0f;
            try
            {
                const float a = models[lo]->forward (inArr);
                y = (frac < 0.001f) ? a
                    : a * (1.0f - frac) + models[lo + 1]->forward (inArr) * frac;
            }
            catch (...) { y = 0.0f; }
            y = sanitize (y, 4.0f);
            toneLpState += toneCoef * (y - toneLpState);
            toneLpState2 += toneCoef * (toneLpState - toneLpState2);
            y = y * (1.0f - dark) + toneLpState2 * dark + (y - toneLpState) * bright;
            // DC blocker: the GRU bias term otherwise leaks a small
            // offset that the amp turns into audible silence noise.
            const float dcCoef = 1.0f - std::exp (-6.2831853f * 30.0f / (float) sr);
            dcState += dcCoef * (y - dcState);
            x[i] = sanitize ((y - dcState) * outGain, 8.0f);
        }
    }
};

// ------------------------------------------------------------------
// Power-amp sag / bias shift / speaker load (own DSP from the
// published behaviour: supply droop under sustained level = gain
// bloom/compression, bias shift = growing asymmetry, speaker
// impedance = resonant LF emphasis + HF damping under load).
// amt 0 = caller bypasses entirely (bit-identical A/B).
struct PowerStage
{
    double sr = 48000.0;
    float env = 0.0f, lpState = 0.0f, hfState = 0.0f;
    float atkCoef = 0.0f, relCoef = 0.0f, lpCoef = 0.0f, hfCoef = 0.0f;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        auto coef = [this] (double tauSec) { return (float) (1.0 - std::exp (-1.0 / (tauSec * sr))); };
        atkCoef = coef (0.006);
        relCoef = coef (0.260);
        lpCoef = 1.0f - std::exp (-6.2831853f * 95.0f / (float) sr);    // speaker resonance region
        hfCoef = 1.0f - std::exp (-6.2831853f * 5200.0f / (float) sr);
        env = lpState = hfState = 0.0f;
    }
    void reset() { env = lpState = hfState = 0.0f; }

    // amt01: knob/10 already scaled per head by caller. In place mono.
    void process (float* x, int n, float amt01)
    {
        const float amt = std::clamp (amt01, 0.0f, 1.0f);
        for (int i = 0; i < n; ++i)
        {
            const float v = sanitize (x[i], 8.0f);
            const float level = std::abs (v);
            env += (level > env ? atkCoef : relCoef) * (level - env);
            const float load = std::min (env * 1.5f, 1.0f);        // 0..1 supply load
            // 1) supply droop: up to -2.2 dB at full knob + full load,
            //    recovering with the 260 ms release = bloom.
            float y = v * (1.0f - 0.22f * amt * load);
            // 2) bias shift: asymmetry grows with load (even harmonics),
            //    DC compensated so no offset accumulates.
            const float bias = 0.28f * amt * load;
            y = std::tanh (y * (1.0f + 0.35f * amt * load) + bias) - std::tanh (bias);
            y *= 1.0f + 0.10f * amt;                                // makeup, keeps level honest
            // 3) speaker load: resonant LF lift + HF damping under load.
            lpState += lpCoef * (y - lpState);
            y += 0.35f * amt * load * lpState;
            hfState += hfCoef * (y - hfState);
            y = y * (1.0f - 0.18f * amt * load) + hfState * (0.18f * amt * load);
            x[i] = sanitize (y, 8.0f);
        }
    }
};

// ------------------------------------------------------------------
// K-weighted loudness (BS.1770-style pre-filter + RLB high-pass,
// RBJ biquads computed per sample rate; own code). Momentary
// mean-square with 400 ms window; slow gated estimate for preset
// matching. This is LUFS-like, not a certified LUFS meter.
struct LoudnessMeter
{
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        float process (float x)
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        void reset() { z1 = z2 = 0.0f; }
    };
    Biquad shelf[2], hp[2];
    double sr = 48000.0;
    double msFast = 0.0;    // 400 ms momentary mean-square (summed channels)
    double msSlow = 0.0;    // gated slow estimate for matching
    bool slowValid = false;
    double playedSeconds = 0.0;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        // Stage 1: high shelf ~ +4 dB at 1682 Hz (head/diffuse-field approx)
        {
            const double f = 1681.97, G = 3.9998, Q = 0.70718;
            const double A = std::pow (10.0, G / 40.0);
            const double w = 6.283185307 * f / sr;
            const double alpha = std::sin (w) / (2.0 * Q);
            const double cw = std::cos (w), sqA = std::sqrt (A);
            const double b0 = A * ((A + 1) + (A - 1) * cw + 2 * sqA * alpha);
            const double b1 = -2 * A * ((A - 1) + (A + 1) * cw);
            const double b2 = A * ((A + 1) + (A - 1) * cw - 2 * sqA * alpha);
            const double a0 = (A + 1) - (A - 1) * cw + 2 * sqA * alpha;
            const double a1 = 2 * ((A - 1) - (A + 1) * cw);
            const double a2 = (A + 1) - (A - 1) * cw - 2 * sqA * alpha;
            for (auto& bq : shelf)
                bq = { (float) (b0 / a0), (float) (b1 / a0), (float) (b2 / a0),
                       (float) (a1 / a0), (float) (a2 / a0), 0, 0 };
        }
        // Stage 2: RLB high-pass at 38.1 Hz
        {
            const double f = 38.135, Q = 0.50033;
            const double w = 6.283185307 * f / sr;
            const double alpha = std::sin (w) / (2.0 * Q);
            const double cw = std::cos (w);
            const double b0 = (1 + cw) / 2, b1 = -(1 + cw), b2 = (1 + cw) / 2;
            const double a0 = 1 + alpha, a1 = -2 * cw, a2 = 1 - alpha;
            for (auto& bq : hp)
                bq = { (float) (b0 / a0), (float) (b1 / a0), (float) (b2 / a0),
                       (float) (a1 / a0), (float) (a2 / a0), 0, 0 };
        }
        reset();
    }
    void reset()
    {
        for (auto& bq : shelf) bq.reset();
        for (auto& bq : hp) bq.reset();
        msFast = msSlow = 0.0;
        slowValid = false;
        playedSeconds = 0.0;
    }
    // Feed final output. playing = input level gate from caller.
    void process (const float* l, const float* r, int n, bool playing)
    {
        const double fastCoef = 1.0 - std::exp (-1.0 / (0.400 * sr));
        const double slowCoef = 1.0 - std::exp (-1.0 / (1.200 * sr));
        for (int i = 0; i < n; ++i)
        {
            double ms = 0.0;
            const float kl = hp[0].process (shelf[0].process (sanitize (l[i], 16.0f)));
            ms += (double) kl * kl;
            if (r != nullptr)
            {
                const float kr = hp[1].process (shelf[1].process (sanitize (r[i], 16.0f)));
                ms += (double) kr * kr;
            }
            msFast += fastCoef * (ms - msFast);
            if (playing)
            {
                if (! slowValid) { msSlow = msFast; slowValid = msFast > 1e-9; }
                else msSlow += slowCoef * (ms - msSlow);
            }
        }
        if (playing) playedSeconds += n / sr;
    }
    static double toDb (double ms)
    {
        return ms > 1e-12 ? -0.691 + 10.0 * std::log10 (ms) : -80.0;
    }
    double momentaryDb() const { return toDb (msFast); }
    double slowDb() const { return slowValid ? toDb (msSlow) : -80.0; }
    bool hasReference() const { return slowValid && playedSeconds > 0.8 && slowDb() > -48.0; }
};

} // namespace tlm10
