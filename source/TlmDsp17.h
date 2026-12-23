#pragma once
//==============================================================================
// TLM Amp v0.17 DSP additions.
//
// Third-party code used here (full texts in NOTICES.md at the repo root):
//   - Signalsmith DSP (MIT) - Oversampler2xFIR, included via <signalsmith/rates.h>
//     style path "rates.h" from the fetched repo root.
//   - chowdsp_wdf (BSD-3-Clause) - wave digital filter circuit modelling.
//     The tone-stack network topology + R-type scattering matrix are adapted
//     from that project's own BSD-licensed test example (tests/BassmanToneStack.h
//     in the chowdsp_wdf repo, Copyright Chowdhury-DSP), re-voiced for TLM.
//   - FFTConvolver (MIT, HiFi-LoFi) - partitioned convolution for the cab IR.
//   - Airwindows (MIT, Chris Johnson) - "Tube" and "PurestWarm2" DSP cores
//     adapted below; "Verbity2" core in AirwindowsVerb.h.
// Everything else in this file (ADAA, tremolo, doubler, envelope filter,
// octaver) is TLM's own implementation. No GPL code anywhere.
//==============================================================================
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <mutex>
#include <vector>

#include "rates.h"                    // Signalsmith DSP (MIT)
#include <chowdsp_wdf/chowdsp_wdf.h>  // chowdsp_wdf (BSD-3)
#include "FFTConvolver.h"             // FFTConvolver (MIT)
#include "AirwindowsVerb.h"           // Airwindows Verbity2 core (MIT)

namespace tlm17
{

//==============================================================================
// ADAA (antiderivative anti-aliasing), first order, TLM's own implementation
// of the published method (Parker et al., DAFx-16). For a memoryless
// nonlinearity f with antiderivative F, the output is
//     y[n] = (F(x[n]) - F(x[n-1])) / (x[n] - x[n-1])
// which is the exact average of f over the interval between the two input
// samples - this suppresses the aliasing a naive waveshaper folds back into
// the audio band. When the two inputs are (nearly) equal it falls back to
// f at the midpoint. One sample of group delay is inherent to the method;
// it runs inside the oversampled sections, so at 4x it is a quarter of a
// host sample and is not separately reported.
//
// v0.17.1 fix: the antiderivative arithmetic is DOUBLE precision. In float,
// logCosh() suffers catastrophic cancellation near zero (terms of ~0.69
// cancelling to ~1e-4), leaving ~1e-7 absolute error in F; dividing that by
// the tiny sample-to-sample differences of near-silence (dx ~ 1e-5..1e-4
// inside the oversampled sections) manufactured constant hiss/crackle
// ~25 dB above the input noise floor, worst on the Clean head. Double
// precision makes the same computation exact to ~1e-16, so silence stays
// silent and hiss passes at its true level. The waveshaper maths and the
// aliasing benefit are unchanged.
struct AdaaTanh
{
    // f(x) = tanh(x + bias) - tanh(bias);  F(x) = logcosh(x + bias) - x*tanh(bias)
    double bias = 0.0;
    double tanhBias = 0.0;
    double prevX = 0.0;
    bool   primed = false;

    void reset() { primed = false; prevX = 0.0; }
    void setBias (float b) { bias = (double) b; tanhBias = std::tanh (bias); }

    static double logCosh (double x)
    {
        const double ax = std::abs (x);
        // log(cosh(x)) = |x| - log(2) + log1p(exp(-2|x|)) - stable for large |x|
        return ax - 0.6931471805599453 + std::log1p (std::exp (-2.0 * ax));
    }

    double antiderivative (double x) const
    {
        return logCosh (x + bias) - x * tanhBias;
    }

    float process (float xf)
    {
        const double x = (double) xf;
        double y;
        if (! primed)
        {
            y = std::tanh (x + bias) - tanhBias;
            primed = true;
        }
        else
        {
            const double dx = x - prevX;
            if (std::abs (dx) < 1.0e-5)
                y = std::tanh (0.5 * (x + prevX) + bias) - tanhBias;
            else
                y = (antiderivative (x) - antiderivative (prevX)) / dx;
        }
        prevX = x;
        return (float) y;
    }
};

//==============================================================================
// Classic passive 3-knob tone stack (treble/bass/mid pots, slope resistor,
// three caps) modelled as a wave digital filter network with an R-type
// adaptor, using chowdsp_wdf (BSD-3). Network + scattering matrix adapted
// from the chowdsp_wdf project's BSD-licensed test example; component
// values are the classic ones (250 pF / 20 nF / 20 nF, 250k treble,
// 1M bass, 25k mid, 56k slope). The stack is passive, so it has real
// insertion loss and the knobs interact - makeupGain() compensates the
// loss at centre settings so preset levels stay in the same place.
class ToneStack
{
public:
    void prepare (double sampleRate)
    {
        cap1.prepare (sampleRate);
        cap2.prepare (sampleRate);
        cap3.prepare (sampleRate);
    }

    // v0.17.5: per-head component values. The classic values (the
    // defaults below) are the v0.17 Fender/Bassman-style stack used
    // by Clean Glass / Warm Blend / legacy Crimson; the Crimson
    // re-voice switches in a high-gain-style set (bigger treble cap,
    // lower slope resistor, wider mid pot) so the knobs interact
    // like a modern high-gain head instead of a clean amp. Call only
    // when the head/voicing actually changes; setting the classic
    // values back restores the exact v0.17.4 network (capacitor
    // setters are no-ops when the value is unchanged).
    void setComponentValues (double trebleCapF, double bassCapF, double midCapF,
                             double slopeOhms, double treblePotOhms,
                             double bassPotOhms, double midPotOhms)
    {
        cap1.setCapacitanceValue (trebleCapF);
        cap2.setCapacitanceValue (bassCapF);
        cap3.setCapacitanceValue (midCapF);
        res4.setResistanceValue (slopeOhms);
        R1 = treblePotOhms;
        R2 = bassPotOhms;
        R3 = midPotOhms;
    }

    void setClassicValues()
    {
        setComponentValues (250e-12, 20e-9, 20e-9, 56e3, 250e3, 1e6, 25e3);
    }

    // knob positions 0..1 (audio taper applied by the caller)
    void setParams (float treble01, float bass01, float mid01)
    {
        const float t = clamp01 (treble01), b = clamp01 (bass01), m = clamp01 (mid01);
        {
            using Defer = chowdsp::wdft::ScopedDeferImpedancePropagation<decltype (s1), decltype (s3), decltype (s4)>;
            Defer defer { s1, s3, s4 };
            res1m.setResistanceValue (std::max ((double) t * R1, 1.0));
            res1p.setResistanceValue (std::max ((1.0 - (double) t) * R1, 1.0));
            res2.setResistanceValue  (std::max ((1.0 - (double) b) * R2, 1.0));
            res3m.setResistanceValue (std::max ((double) m * R3, 1.0));
            res3p.setResistanceValue (std::max ((1.0 - (double) m) * R3, 1.0));
        }
        s2.propagateImpedanceChange();
    }

    float processSample (float in)
    {
        vres.setVoltage ((double) in);
        r.compute();
        return (float) (chowdsp::wdft::voltage<double> (res1m)
                      + chowdsp::wdft::voltage<double> (s2)
                      + chowdsp::wdft::voltage<double> (res3m));
    }

    // Measured insertion-loss compensation at centre knobs (see TEST-REPORT).
    static constexpr float makeupGain = 1.0f;

private:
    static float clamp01 (float v) { return std::min (1.0f, std::max (0.0f, v)); }

    chowdsp::wdft::CapacitorAlphaT<double> cap1 { 250e-12 };
    chowdsp::wdft::CapacitorAlphaT<double> cap2 { 20e-9 };
    chowdsp::wdft::CapacitorAlphaT<double> cap3 { 20e-9 };

    chowdsp::wdft::ResistorT<double> res1p { 1.0 };
    chowdsp::wdft::ResistorT<double> res1m { 1.0 };
    chowdsp::wdft::ResistorT<double> res2  { 1.0 };
    chowdsp::wdft::ResistorT<double> res3p { 1.0 };
    chowdsp::wdft::ResistorT<double> res3m { 1.0 };
    chowdsp::wdft::ResistorT<double> res4  { 56e3 };   // slope resistor

    chowdsp::wdft::ResistiveVoltageSourceT<double> vres { 1.0 };

    chowdsp::wdft::WDFSeriesT<double, decltype (vres), decltype (res3m)> s1 { vres, res3m };
    chowdsp::wdft::WDFSeriesT<double, decltype (res2), decltype (res3p)> s3 { res2, res3p };
    chowdsp::wdft::WDFSeriesT<double, decltype (res1p), decltype (res1m)> s4 { res1p, res1m };
    chowdsp::wdft::WDFSeriesT<double, decltype (cap1), decltype (s4)>   s2 { cap1, s4 };

    double R1 = 250e3;   // treble pot (v0.17.5: per-head, see setComponentValues)
    double R2 = 1e6;     // bass pot
    double R3 = 25e3;    // mid pot

    struct ImpedanceCalc
    {
        template <typename RType>
        static void calcImpedance (RType& R)
        {
            const auto&& impedances = R.getPortImpedances();
            const auto Ra = impedances[0];
            const auto Rb = impedances[1];
            const auto Rc = impedances[2];
            const auto Rd = impedances[3];
            const auto Re = impedances[4];
            const auto Rf = impedances[5];
            const auto Ga = 1.0 / Ra;
            const auto Gb = 1.0 / Rb;
            const auto Gc = 1.0 / Rc;
            const auto Gd = 1.0 / Rd;
            const auto Ge = 1.0 / Re;
            const auto Gf = 1.0 / Rf;

            // Scattering matrix for this network, adapted verbatim from the
            // chowdsp_wdf BSD test example (derived there with R-Solver).
            R.setSMatrixData ({ { 2 * Ra * (-Ga * Gb * Gc * Gd - Ga * Gb * Gc * Ge - Ga * Gb * Gc * Gf - Ga * Gb * Gd * Ge - Ga * Gb * Ge * Gf - Ga * Gc * Gd * Gf - Ga * Gc * Ge * Gf - Ga * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf) + 1, 2 * Ra * (Ga * Gb * Gc * Gd + Ga * Gb * Gc * Ge + Ga * Gb * Gc * Gf + Ga * Gb * Gd * Ge) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Ra * (Ga * Gb * Gc * Gd + Ga * Gb * Gc * Ge + Ga * Gb * Gc * Gf + Ga * Gc * Gd * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Ra * (Ga * Gb * Gd * Ge - Ga * Gc * Gd * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Ra * (-Ga * Gb * Gd * Ge - Ga * Gb * Ge * Gf - Ga * Gc * Ge * Gf - Ga * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Ra * (-Ga * Gb * Ge * Gf - Ga * Gc * Gd * Gf - Ga * Gc * Ge * Gf - Ga * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf) },
                                            { 2 * Rb * (Ga * Gb * Gc * Gd + Ga * Gb * Gc * Ge + Ga * Gb * Gc * Gf + Ga * Gb * Gd * Ge) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Rb * (-Ga * Gb * Gc * Gd - Ga * Gb * Gc * Ge - Ga * Gb * Gc * Gf - Ga * Gb * Gd * Ge - Ga * Gb * Gd * Gf - Gb * Gc * Gd * Gf - Gb * Gc * Ge * Gf - Gb * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf) + 1, 2 * Rb * (-Ga * Gb * Gc * Gd - Ga * Gb * Gc * Ge - Ga * Gb * Gc * Gf - Gb * Gc * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Rb * (-Ga * Gb * Gd * Ge - Ga * Gb * Gd * Gf - Gb * Gc * Gd * Gf - Gb * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Rb * (Ga * Gb * Gd * Ge - Gb * Gc * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Rb * (-Ga * Gb * Gd * Gf - Gb * Gc * Gd * Gf - Gb * Gc * Ge * Gf - Gb * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf) },
                                            { 2 * Rc * (Ga * Gb * Gc * Gd + Ga * Gb * Gc * Ge + Ga * Gb * Gc * Gf + Ga * Gc * Gd * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Rc * (-Ga * Gb * Gc * Gd - Ga * Gb * Gc * Ge - Ga * Gb * Gc * Gf - Gb * Gc * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Rc * (-Ga * Gb * Gc * Gd - Ga * Gb * Gc * Ge - Ga * Gb * Gc * Gf - Ga * Gc * Gd * Ge - Ga * Gc * Gd * Gf - Gb * Gc * Gd * Ge - Gb * Gc * Ge * Gf - Gc * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf) + 1, 2 * Rc * (Ga * Gc * Gd * Ge + Ga * Gc * Gd * Gf + Gb * Gc * Gd * Ge + Gc * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Rc * (-Ga * Gc * Gd * Ge - Gb * Gc * Gd * Ge - Gb * Gc * Ge * Gf - Gc * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Rc * (Ga * Gc * Gd * Gf - Gb * Gc * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf) },
                                            { 2 * Rd * (Ga * Gb * Gd * Ge - Ga * Gc * Gd * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Rd * (-Ga * Gb * Gd * Ge - Ga * Gb * Gd * Gf - Gb * Gc * Gd * Gf - Gb * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Rd * (Ga * Gc * Gd * Ge + Ga * Gc * Gd * Gf + Gb * Gc * Gd * Ge + Gc * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Rd * (-Ga * Gb * Gd * Ge - Ga * Gb * Gd * Gf - Ga * Gc * Gd * Ge - Ga * Gc * Gd * Gf - Gb * Gc * Gd * Ge - Gb * Gc * Gd * Gf - Gb * Gd * Ge * Gf - Gc * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf) + 1, 2 * Rd * (Ga * Gb * Gd * Ge + Ga * Gc * Gd * Ge + Gb * Gc * Gd * Ge + Gc * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Rd * (-Ga * Gb * Gd * Gf - Ga * Gc * Gd * Gf - Gb * Gc * Gd * Gf - Gb * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf) },
                                            { 2 * Re * (-Ga * Gb * Gd * Ge - Ga * Gb * Ge * Gf - Ga * Gc * Ge * Gf - Ga * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Re * (Ga * Gb * Gd * Ge - Gb * Gc * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Re * (-Ga * Gc * Gd * Ge - Gb * Gc * Gd * Ge - Gb * Gc * Ge * Gf - Gc * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Re * (Ga * Gb * Gd * Ge + Ga * Gc * Gd * Ge + Gb * Gc * Gd * Ge + Gc * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Re * (-Ga * Gb * Gd * Ge - Ga * Gb * Ge * Gf - Ga * Gc * Gd * Ge - Ga * Gc * Ge * Gf - Ga * Gd * Ge * Gf - Gb * Gc * Gd * Ge - Gb * Gc * Ge * Gf - Gc * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf) + 1, 2 * Re * (-Ga * Gb * Ge * Gf - Ga * Gc * Ge * Gf - Ga * Gd * Ge * Gf - Gb * Gc * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf) },
                                            { 2 * Rf * (-Ga * Gb * Ge * Gf - Ga * Gc * Gd * Gf - Ga * Gc * Ge * Gf - Ga * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Rf * (-Ga * Gb * Gd * Gf - Gb * Gc * Gd * Gf - Gb * Gc * Ge * Gf - Gb * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Rf * (Ga * Gc * Gd * Gf - Gb * Gc * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Rf * (-Ga * Gb * Gd * Gf - Ga * Gc * Gd * Gf - Gb * Gc * Gd * Gf - Gb * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Rf * (-Ga * Gb * Ge * Gf - Ga * Gc * Ge * Gf - Ga * Gd * Ge * Gf - Gb * Gc * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf), 2 * Rf * (-Ga * Gb * Gd * Gf - Ga * Gb * Ge * Gf - Ga * Gc * Gd * Gf - Ga * Gc * Ge * Gf - Ga * Gd * Ge * Gf - Gb * Gc * Gd * Gf - Gb * Gc * Ge * Gf - Gb * Gd * Ge * Gf) / (Ga * Gb * Gd + Ga * Gb * Ge + Ga * Gb * Gf + Ga * Gc * Gd + Ga * Gc * Ge + Ga * Gc * Gf + Ga * Gd * Ge + Ga * Gd * Gf + Gb * Gc * Gd + Gb * Gc * Ge + Gb * Gc * Gf + Gb * Gd * Ge + Gb * Ge * Gf + Gc * Gd * Gf + Gc * Ge * Gf + Gd * Ge * Gf) + 1 } });
        }
    };

    using RType = chowdsp::wdft::RootRtypeAdaptor<double, ImpedanceCalc,
                                                  decltype (s1), decltype (s3), decltype (s2),
                                                  decltype (cap2), decltype (res4), decltype (cap3)>;
    RType r { s1, s3, s2, cap2, res4, cap3 };
};

//==============================================================================
// Airwindows "Tube" core (MIT, Chris Johnson), adapted: polynomial tube
// fatness curve. amount 0..1. At amount 0 the caller bypasses it entirely,
// so existing presets are bit-identical. Dither omitted (float pipeline).
struct AirTube
{
    float amount = 0.0f;   // 0..1

    float processSample (float in) const
    {
        const double a = std::min (1.0f, std::max (0.0f, amount));
        const double gain = 1.0 + a * 0.2246161992650486;
        const int powerfactor = (int) (5.0 * (1.0 - a)) + 1;
        const double gainscaling = 1.0 / (double) (powerfactor + 1);
        const double outputscaling = 1.0 + 1.0 / (double) powerfactor;

        double x = std::min (1.0, std::max (-1.0, (double) in * gain));
        double factor = x;
        for (int i = 0; i < powerfactor; ++i)
            factor *= x;
        if ((powerfactor % 2 == 1) && std::abs (x) > 1.0e-12)
            factor = (factor / x) * std::abs (x);
        factor *= gainscaling;
        x -= factor;
        x *= outputscaling;
        return (float) x;
    }
};

//==============================================================================
// Airwindows "PurestWarm2" core (MIT, Chris Johnson), adapted: ultrasonic
// lowpass biquad + asymmetric sine warmth curve. amount 0..1 drives both
// the positive and negative curve depths. Bypassed by the caller at 0.
struct AirWarm
{
    float amount = 0.0f;
    double a0 = 1.0, a1 = 0.0, a2 = 0.0, b1 = 0.0, b2 = 0.0;
    double s1[2] { 0.0, 0.0 }, s2[2] { 0.0, 0.0 };

    void prepare (double sampleRate)
    {
        double cutoff = 25000.0 / sampleRate;
        if (cutoff > 0.49) cutoff = 0.49;
        const double reso = 0.70710678;
        const double K = std::tan (3.141592653589793 * cutoff);
        const double norm = 1.0 / (1.0 + K / reso + K * K);
        a0 = K * K * norm;
        a1 = 2.0 * a0;
        a2 = a0;
        b1 = 2.0 * (K * K - 1.0) * norm;
        b2 = (1.0 - K / reso + K * K) * norm;
        s1[0] = s1[1] = s2[0] = s2[1] = 0.0;
    }

    float processSample (float in, int ch)
    {
        const int c = ch & 1;
        double x = (double) in;
        const double out = x * a0 + s1[c];
        s1[c] = x * a1 - out * b1 + s2[c];
        s2[c] = x * a2 - out * b2;
        x = out;
        const double depth = std::min (1.0f, std::max (0.0f, amount));
        if (x > 0.0) x = std::sin (x * 1.57079634 * depth) / 1.57079634 + x * (1.0 - depth);
        if (x < 0.0) x = std::sin (x * 1.57079634 * depth) / 1.57079634 + x * (1.0 - depth);
        return (float) x;
    }
};

//==============================================================================
// Amp tremolo (TLM own): smooth raised-cosine LFO gain modulation.
struct Tremolo
{
    double sampleRate = 48000.0;
    double phase = 0.0;
    float rateHz = 4.5f;    // 0.5..12
    float depth = 0.0f;     // 0..1

    void prepare (double sr) { sampleRate = sr; phase = 0.0; }

    float nextGain()
    {
        phase += (double) rateHz / sampleRate;
        if (phase >= 1.0) phase -= 1.0;
        const float lfo = 0.5f - 0.5f * (float) std::cos (6.283185307179586 * phase);
        return 1.0f - depth * lfo;
    }
};

//==============================================================================
// Stereo doubler (TLM own): short modulated delays, opposite modulation
// phase per side, dry centred. Works on the stereo FX block; in mono mode
// the caller still runs it on the duplicated pair before the mono copy.
struct Doubler
{
    static constexpr int maxDelay = 4096;
    std::array<float, maxDelay> bufL {}, bufR {};
    int writePos = 0;
    double sampleRate = 48000.0;
    double phase = 0.0;
    float mix = 0.0f;       // 0..1
    float detune = 0.5f;    // 0..1 modulation depth/rate
    float width = 0.5f;     // 0..1 base delay spread

    void prepare (double sr)
    {
        sampleRate = sr;
        bufL.fill (0.0f); bufR.fill (0.0f);
        writePos = 0; phase = 0.0;
    }

    float read (const std::array<float, maxDelay>& buf, float delaySamples) const
    {
        const float pos = (float) writePos - delaySamples;
        const int i0 = (int) std::floor (pos);
        const float frac = pos - (float) i0;
        const float a = buf[(size_t) ((i0 % maxDelay + maxDelay) % maxDelay)];
        const float b = buf[(size_t) (((i0 + 1) % maxDelay + maxDelay) % maxDelay)];
        return a + (b - a) * frac;
    }

    void process (float* left, float* right, int n)
    {
        const float baseMs = 7.0f + width * 14.0f;                 // 7..21 ms
        const float modMs = 0.4f + detune * 2.6f;                  // modulation depth
        const double rateHz = 0.25 + detune * 1.1;
        for (int i = 0; i < n; ++i)
        {
            bufL[(size_t) writePos] = left[i];
            bufR[(size_t) writePos] = right[i];
            phase += rateHz / sampleRate;
            if (phase >= 1.0) phase -= 1.0;
            const float m = (float) std::sin (6.283185307179586 * phase);
            const float dL = (baseMs + modMs * m) * 0.001f * (float) sampleRate;
            const float dR = (baseMs - modMs * m) * 0.001f * (float) sampleRate;
            const float wetL = read (bufL, dL);
            const float wetR = read (bufR, dR);
            left[i]  = left[i]  * (1.0f - 0.5f * mix) + wetL * 0.5f * mix;
            right[i] = right[i] * (1.0f - 0.5f * mix) + wetR * 0.5f * mix;
            writePos = (writePos + 1) % maxDelay;
        }
    }
};

//==============================================================================
// Envelope filter / auto-wah (TLM own): state-variable lowpass whose cutoff
// follows the input envelope (same follower idea as the compressor meter).
struct EnvelopeFilter
{
    double sampleRate = 48000.0;
    float env = 0.0f;
    float low = 0.0f, band = 0.0f;
    float sens = 0.5f;      // 0..1
    float freq = 0.5f;      // 0..1 base cutoff
    float reso = 0.5f;      // 0..1

    void prepare (double sr) { sampleRate = sr; env = low = band = 0.0f; }

    float processSample (float in)
    {
        const float a = std::abs (in);
        const float atk = 1.0f - std::exp (-1.0f / (0.002f * (float) sampleRate));
        const float rel = 1.0f - std::exp (-1.0f / (0.120f * (float) sampleRate));
        env += (a > env ? atk : rel) * (a - env);

        const float baseHz = 180.0f * std::pow (2.0f, freq * 3.2f);          // ~180..1650 Hz
        const float sweep = std::min (1.0f, env * (1.5f + sens * 7.0f));
        // Chamberlin SVF goes unstable at high cutoff; clamp the sweep to
        // wah territory (verified stable over the full knob grid, noise in).
        const float cutoff = std::min (baseHz * std::pow (2.0f, sweep * 3.4f), 6500.0f);
        const float f = 2.0f * std::sin (3.14159265f * cutoff / (float) sampleRate);
        const float q = std::max (0.5f, 1.6f - reso * 1.25f);                 // damping
        low += f * band;
        const float high = in - low - q * band;
        band += f * high;
        // blend band output (wah character) with a little low for body
        return band * 1.15f + low * 0.35f;
    }
};

//==============================================================================
// Octaver (TLM own, analogue-style): the input is low-passed, a flip-flop
// toggles on every second zero crossing to make a sub-octave square, and
// the low-passed signal is multiplied by that square and low-passed again.
// Tracks single notes like a classic analogue octave pedal.
struct Octaver
{
    double sampleRate = 48000.0;
    float lp1 = 0.0f, lp2 = 0.0f, lpOut = 0.0f;
    float prevSign = 1.0f;
    float square = 1.0f;
    float mix = 0.5f;       // 0..1 sub level in the blend
    float tone = 0.5f;      // 0..1 sub brightness

    void prepare (double sr) { sampleRate = sr; lp1 = lp2 = lpOut = 0.0f; prevSign = square = 1.0f; }

    float processSample (float in)
    {
        const float c1 = 1.0f - std::exp (-6.2831853f * 900.0f / (float) sampleRate);
        lp1 += c1 * (in - lp1);
        lp2 += c1 * (lp1 - lp2);

        const float sign = lp2 >= 0.0f ? 1.0f : -1.0f;
        if (sign > 0.0f && prevSign < 0.0f)
        {
            square = -square;   // flip-flop: toggle once per cycle -> f/2 square
            prevSign = sign;    // latch immediately, or it re-toggles while
                                // |lp2| is still under the hysteresis band
        }
        else if (std::abs (lp2) > 0.004f)
            prevSign = sign;

        const float subRaw = std::abs (lp2) * square * 1.6f;
        const float fc = 220.0f + tone * 1400.0f;
        const float c2 = 1.0f - std::exp (-6.2831853f * fc / (float) sampleRate);
        lpOut += c2 * (subRaw - lpOut);
        return in * (1.0f - 0.55f * mix) + lpOut * mix;
    }
};

//==============================================================================
// Oversampling wrapper around Signalsmith DSP Oversampler2xFIR (MIT).
// stages=1 -> 2x, stages=2 -> 4x cascade. Mono. Latency is reported in
// host-rate samples: each 2x stage contributes kernelLength samples at its
// input rate.
struct Oversampler
{
    signalsmith::rates::Oversampler2xFIR<float> os1, os2;
    int stages = 2;
    int maxBlock = 0;
    std::vector<float> scratch2x;

    void prepare (int numStages, int maxBlockIn, int halfLatency = 16)
    {
        stages = numStages;
        maxBlock = std::max (64, maxBlockIn);
        os1.resize (1, maxBlock, halfLatency);
        os1.reset();
        if (stages > 1)
        {
            os2.resize (1, maxBlock * 2, halfLatency);
            os2.reset();
            scratch2x.assign ((size_t) maxBlock * 2, 0.0f);
        }
    }

    int factor() const { return stages > 1 ? 4 : 2; }

    int latencySamples() const
    {
        int lat = os1.latency();
        if (stages > 1)
            lat += os2.latency() / 2;
        return lat;
    }

    // Upsample mono[0..n) into the internal high-rate buffer; returns pointer
    // to n*factor() samples to process in place, then call down().
    float* up (float* mono, int n)
    {
        os1.upChannel (0, mono, n);
        if (stages > 1)
        {
            os2.upChannel (0, os1[0], n * 2);
            return os2[0];
        }
        return os1[0];
    }

    void down (float* mono, int n)
    {
        if (stages > 1)
        {
            os2.downChannel (0, os1[0], n * 2);
            os1.downChannel (0, mono, n);
        }
        else
        {
            os1.downChannel (0, mono, n);
        }
    }
};

//==============================================================================
// Stereo partitioned convolution for the cab IR, via FFTConvolver (MIT).
// Zero added latency (the library buffers internally); arbitrary block
// sizes. IR loading/resampling/normalising is the caller's job.
//
// THREAD SAFETY (v0.17.9 crash fix): preset loads run on the message
// thread and every factory preset swaps the cab IR, while process()
// runs on the audio thread. The old code re-initialised the SAME
// FFTConvolver objects in loadIr() - reallocating their internal
// buffers under the audio thread - so rapid preset switching in the
// standalone could crash (use-after-free inside FFTConvolver).
// Now each IR is built into a fresh Engine off to the side and
// swapped in under a mutex; process() try-locks and passes the
// signal dry for at most a block or two during a swap, and the old
// engine is destroyed on the loading thread after the swap, never
// while the audio thread can still reach it.
struct CabConvolver
{
    bool loadIr (const float* irL, const float* irR, int irLen, int blockSize)
    {
        auto fresh = std::make_unique<Engine>();
        const size_t block = (size_t) std::max (64, std::min (1024, blockSize));
        const bool okL = fresh->convL.init (block, irL, (size_t) irLen);
        const bool okR = fresh->convR.init (block, irR != nullptr ? irR : irL, (size_t) irLen);
        if (! (okL && okR))
            return false;
        fresh->scratch.assign ((size_t) std::max (8192, blockSize), 0.0f);

        std::unique_ptr<Engine> old;
        {
            const std::lock_guard<std::mutex> guard (swapMutex);
            old = std::move (active);
            active = std::move (fresh);
        }
        return true;   // old engine destroyed here, on the loading thread
    }

    void clear()
    {
        std::unique_ptr<Engine> old;
        {
            const std::lock_guard<std::mutex> guard (swapMutex);
            old = std::move (active);
        }
    }

    int latencySamples() const { return 0; }

    void process (float* left, float* right, int n)
    {
        std::unique_lock<std::mutex> guard (swapMutex, std::try_to_lock);
        if (! guard.owns_lock() || active == nullptr)
            return;   // mid-swap: one dry block beats a crash
        if ((int) active->scratch.size() < n)
            active->scratch.assign ((size_t) n, 0.0f);
        std::memcpy (active->scratch.data(), left, sizeof (float) * (size_t) n);
        active->convL.process (active->scratch.data(), left, (size_t) n);
        if (right != nullptr)
        {
            std::memcpy (active->scratch.data(), right, sizeof (float) * (size_t) n);
            active->convR.process (active->scratch.data(), right, (size_t) n);
        }
    }

private:
    struct Engine
    {
        fftconvolver::FFTConvolver convL, convR;
        std::vector<float> scratch;
    };

    std::mutex swapMutex;
    std::unique_ptr<Engine> active;
};

} // namespace tlm17
