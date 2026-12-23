#pragma once
// v0.17.10 HALL: large-space reverb built on the vendored MIT core in
// vendor/cloudseed/ (see NOTICES.md for credit/licence). TLM name in
// the UI is HALL only. Wet-only output; processor mixes send-style.
// CPU cap: multitap early reflections OFF, 6 late lines, 4-stage
// early diffusion - a fraction of the core's maximum configuration.
#include <algorithm>
#include <cmath>
#include <memory>

#ifndef BUFFER_SIZE
 #define BUFFER_SIZE 512
#endif
#ifndef MAX_STR_SIZE
 #define MAX_STR_SIZE 32
#endif
#include "vendor/cloudseed/DSP/ReverbController.h"

namespace tlm10
{
struct HallVerb
{
    std::unique_ptr<Cloudseed::ReverbController> core;
    double sr = 48000.0;
    float lastSize = -1.0f, lastDamp = -1.0f;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        core = std::make_unique<Cloudseed::ReverbController> ((int) sampleRate);
        seed();
        lastSize = lastDamp = -1.0f;
    }
    void reset() { if (core) core->ClearBuffers(); }

    void setParam (int id, double v) { if (core) core->SetParameter (id, std::clamp (v, 0.0, 1.0)); }

    // Base hall voicing (normalised 0..1 parameter values).
    void seed()
    {
        using namespace Cloudseed::Parameter;
        setParam (Interpolation, 1.0);
        setParam (InputMix, 0.5);
        setParam (DryOut, 0.0);          // -30 dB scaled = muted in the core: wet only
        setParam (EarlyOut, 0.82);
        setParam (LateOut, 0.92);
        setParam (LowCutEnabled, 1.0);
        setParam (LowCut, 0.18);         // ~120 Hz wet low cut
        setParam (HighCutEnabled, 1.0);
        setParam (HighCut, 0.72);
        setParam (TapEnabled, 0.0);      // CPU cap: no multitap early reflections
        setParam (TapCount, 0.05);
        setParam (TapDecay, 0.5);
        setParam (TapPredelay, 0.05);
        setParam (TapLength, 0.2);
        setParam (EarlyDiffuseEnabled, 1.0);
        setParam (EarlyDiffuseCount, 0.30);   // 4 stages (CPU cap)
        setParam (EarlyDiffuseDelay, 0.35);
        setParam (EarlyDiffuseModAmount, 0.12);
        setParam (EarlyDiffuseFeedback, 0.72);
        setParam (EarlyDiffuseModRate, 0.25);
        setParam (LateMode, 1.0);
        setParam (LateLineCount, 0.42);       // 6 lines (CPU cap, max is 12)
        setParam (LateDiffuseEnabled, 1.0);
        setParam (LateDiffuseCount, 0.38);    // 3 stages
        setParam (LateLineSize, 0.55);
        setParam (LateLineModAmount, 0.14);
        setParam (LateDiffuseDelay, 0.30);
        setParam (LateDiffuseModAmount, 0.14);
        setParam (LateLineDecay, 0.55);
        setParam (LateLineModRate, 0.20);
        setParam (LateDiffuseFeedback, 0.80);
        setParam (LateDiffuseModRate, 0.20);
        setParam (EqLowShelfEnabled, 0.0);
        setParam (EqHighShelfEnabled, 1.0);
        setParam (EqLowpassEnabled, 1.0);
        setParam (EqLowFreq, 0.30);
        setParam (EqHighFreq, 0.55);
        setParam (EqCutoff, 0.80);
        setParam (EqLowGain, 0.45);
        setParam (EqHighGain, 0.55);
        setParam (EqCrossSeed, 0.35);
        setParam (SeedTap, 0.123);
        setParam (SeedDiffusion, 0.456);
        setParam (SeedDelay, 0.789);
        setParam (SeedPostDiffusion, 0.321);
    }

    // size01/damp01 from knobs. Only touches the core on change.
    void setSizeDamp (float size01, float damp01)
    {
        using namespace Cloudseed::Parameter;
        if (std::abs (size01 - lastSize) > 0.002f)
        {
            lastSize = size01;
            setParam (LateLineSize, 0.22 + 0.68 * size01);
            setParam (LateLineDecay, 0.30 + 0.58 * size01);   // bigger hall rings longer
            setParam (EarlyDiffuseDelay, 0.20 + 0.35 * size01);
        }
        if (std::abs (damp01 - lastDamp) > 0.002f)
        {
            lastDamp = damp01;
            setParam (HighCut, 0.92 - 0.55 * damp01);
            setParam (EqCutoff, 0.95 - 0.45 * damp01);
            setParam (EqHighGain, 0.68 - 0.38 * damp01);
        }
    }

    // Wet-only, in place on copies supplied by the caller.
    void process (float* l, float* r, int n)
    {
        if (! core) { std::fill (l, l + n, 0.0f); if (r) std::fill (r, r + n, 0.0f); return; }
        int done = 0;
        while (done < n)
        {
            const int chunk = std::min (BUFFER_SIZE, n - done);
            core->Process (l + done, r != nullptr ? r + done : l + done,
                           l + done, r != nullptr ? r + done : l + done, chunk);
            done += chunk;
        }
        for (int i = 0; i < n; ++i)
        {
            l[i] = std::isfinite (l[i]) ? std::clamp (l[i], -4.0f, 4.0f) : 0.0f;
            if (r != nullptr)
                r[i] = std::isfinite (r[i]) ? std::clamp (r[i], -4.0f, 4.0f) : 0.0f;
        }
    }
};
} // namespace tlm10
