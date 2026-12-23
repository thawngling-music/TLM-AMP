#pragma once
// v0.17.10 modulation units built on the vendored DaisySP MIT core
// (vendor/daisysp/, individual module headers only - never the
// umbrella header, never the LGPL submodule; see NOTICES.md).
// Stereo = one instance per channel, LFOs offset for width where the
// module allows it (phaser/flanger run free; the offset comes from
// initialising the right channel later is not possible, so width is
// added by the processor's mix law instead - see PluginProcessor).
#include <algorithm>
#include <cmath>
#include "vendor/daisysp/Effects/autowah.h"
#include "vendor/daisysp/Effects/phaser.h"
#include "vendor/daisysp/Effects/flanger.h"
#include "vendor/daisysp/Effects/pitchshifter.h"

namespace tlm10
{
inline float clampSan (float x, float limit = 4.0f)
{
    return std::isfinite (x) ? std::clamp (x, -limit, limit) : 0.0f;
}

// AUTOWAH (mono, pre-amp position in the processor).
struct AutoWahFx
{
    daisysp::Autowah fx;
    void prepare (double sr) { fx.Init ((float) sr); }
    // sens01: envelope sensitivity, range01: sweep amount, mix01: wet/dry
    void setParams (float sens01, float range01, float mix01)
    {
        fx.SetLevel (0.02f + 0.55f * sens01 * sens01);
        fx.SetWah (std::clamp (range01, 0.0f, 1.0f));
        fx.SetDryWet (std::clamp (mix01, 0.0f, 1.0f) * 100.0f);
    }
    void process (float* x, int n)
    {
        for (int i = 0; i < n; ++i)
            x[i] = clampSan (fx.Process (clampSan (x[i])));
    }
};

// PHASER (stereo pair, post-EQ FXS position).
struct PhaserFx
{
    daisysp::Phaser fx[2];
    void prepare (double sr)
    {
        for (auto& f : fx) { f.Init ((float) sr); f.SetPoles (6); }
    }
    // rate01 -> 0.05..6 Hz log, depth01, fb01 -> 0..0.85
    void setParams (float rate01, float depth01, float fb01)
    {
        const float hz = 0.05f * std::pow (120.0f, std::clamp (rate01, 0.0f, 1.0f));
        for (auto& f : fx)
        {
            f.SetLfoFreq (hz);
            f.SetLfoDepth (std::clamp (depth01, 0.0f, 1.0f));
            f.SetFeedback (std::clamp (fb01, 0.0f, 1.0f) * 0.85f);
            f.SetFreq (900.0f);
        }
    }
    void process (float* l, float* r, int n, float mix01)
    {
        const float wet = std::clamp (mix01, 0.0f, 1.0f) * 0.42f;   // harness: module output is hot (+9 dB at 0.85)
        for (int i = 0; i < n; ++i)
        {
            const float dryL = l[i];
            l[i] = clampSan (dryL * (1.0f - wet * 0.6f) + fx[0].Process (clampSan (dryL)) * wet);
            if (r != nullptr)
            {
                const float dryR = r[i];
                r[i] = clampSan (dryR * (1.0f - wet * 0.6f) + fx[1].Process (clampSan (dryR)) * wet);
            }
        }
    }
};

// FLANGER (stereo pair, post-EQ FXS position).
struct FlangerFx
{
    daisysp::Flanger fx[2];
    void prepare (double sr)
    {
        for (auto& f : fx) { f.Init ((float) sr); f.SetDelay (0.35f); }
    }
    // rate01 -> 0.03..4 Hz log, depth01, fb01 -> 0..0.9
    void setParams (float rate01, float depth01, float fb01)
    {
        const float hz = 0.03f * std::pow (133.0f, std::clamp (rate01, 0.0f, 1.0f));
        for (auto& f : fx)
        {
            f.SetLfoFreq (hz);
            f.SetLfoDepth (std::clamp (depth01, 0.0f, 1.0f));
            f.SetFeedback (std::clamp (fb01, 0.0f, 1.0f) * 0.9f);
        }
    }
    void process (float* l, float* r, int n, float mix01)
    {
        const float wet = std::clamp (mix01, 0.0f, 1.0f) * 0.8f;
        for (int i = 0; i < n; ++i)
        {
            const float dryL = l[i];
            l[i] = clampSan (dryL * (1.0f - wet) + fx[0].Process (clampSan (dryL)) * wet);
            if (r != nullptr)
            {
                const float dryR = r[i];
                r[i] = clampSan (dryR * (1.0f - wet) + fx[1].Process (clampSan (dryR)) * wet);
            }
        }
    }
};

// PITCH (stereo pair, post-EQ FXS position; simple delay-line
// crossfade shifter - basic quality, best as octave/5th blend).
struct PitchFx
{
    daisysp::PitchShifter fx[2];
    float toneLp[2] { 0, 0 };
    double sr = 48000.0;
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& f : fx)
        {
            f.Init ((float) sr);
            f.SetDelSize (2048);
        }
        toneLp[0] = toneLp[1] = 0.0f;
    }
    void setSemitones (float semis)
    {
        for (auto& f : fx) f.SetTransposition (std::clamp (semis, -12.0f, 12.0f));
    }
    // mix01 wet blend, tone01 darkens the shifted voice
    void process (float* l, float* r, int n, float mix01, float tone01)
    {
        const float wet = std::clamp (mix01, 0.0f, 1.0f);
        const float lpCoef = 1.0f - std::exp (-6.2831853f
            * (900.0f + 9000.0f * std::clamp (tone01, 0.0f, 1.0f)) / (float) sr);
        for (int i = 0; i < n; ++i)
        {
            float w = clampSan (fx[0].Process (clampSan (l[i])));
            toneLp[0] += lpCoef * (w - toneLp[0]);
            l[i] = clampSan (l[i] + toneLp[0] * wet);
            if (r != nullptr)
            {
                w = clampSan (fx[1].Process (clampSan (r[i])));
                toneLp[1] += lpCoef * (w - toneLp[1]);
                r[i] = clampSan (r[i] + toneLp[1] * wet);
            }
        }
    }
};
} // namespace tlm10
