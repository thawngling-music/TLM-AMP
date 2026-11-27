#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <vector>

// Two-voice modulated-delay chorus. The two voices run 180 degrees apart:
//   stereo -> voice A to the left, voice B to the right (wide, "analog chorus" image)
//   mono   -> both voices summed into one channel
class ModChorus
{
public:
    void prepare (double sr)
    {
        sampleRate = sr;
        const int size = juce::nextPowerOfTwo ((int) (sr * 0.05) + 4);
        buffer.assign ((size_t) size, 0.0f);
        mask = size - 1;
        writePos = 0;
        phase = 0.0f;
        mixSmooth.reset (sr, 0.03);
        depthSmooth.reset (sr, 0.03);
        mixSmooth.setCurrentAndTargetValue (0.0f);
        depthSmooth.setCurrentAndTargetValue (0.0f);
    }

    void setParams (float rateHz, float depth01, float mix01)
    {
        phaseInc = juce::MathConstants<float>::twoPi * rateHz / (float) sampleRate;
        depthSmooth.setTargetValue (depth01);
        mixSmooth.setTargetValue (mix01);
    }

    // l is the (mono) input and output; r, if not null, receives the second voice.
    void process (float* l, float* r, int n)
    {
        const float centre = (float) (0.009 * sampleRate);
        const float maxMod = (float) (0.0045 * sampleRate);

        for (int i = 0; i < n; ++i)
        {
            const float x = l[i];
            buffer[(size_t) writePos] = x;

            const float depth = depthSmooth.getNextValue() * maxMod;
            const float mix = mixSmooth.getNextValue();
            const float lfo = std::sin (phase);
            const float wetA = tap (centre + depth * lfo);
            const float wetB = tap (centre - depth * lfo);

            if (r != nullptr)
            {
                l[i] = x + mix * (wetA - x);
                r[i] = x + mix * (wetB - x);
            }
            else
            {
                l[i] = x + mix * (0.5f * (wetA + wetB) - x);
            }

            phase += phaseInc;
            if (phase > juce::MathConstants<float>::twoPi)
                phase -= juce::MathConstants<float>::twoPi;
            writePos = (writePos + 1) & mask;
        }
    }

private:
    float tap (float delaySamples) const
    {
        const float pos = (float) writePos - delaySamples;
        const float fl = std::floor (pos);
        const int i0 = ((int) fl) & mask;
        const int i1 = (i0 + 1) & mask;
        const float frac = pos - fl;
        return buffer[(size_t) i0] + frac * (buffer[(size_t) i1] - buffer[(size_t) i0]);
    }

    std::vector<float> buffer;
    int mask = 0, writePos = 0;
    double sampleRate = 44100.0;
    float phase = 0.0f, phaseInc = 0.0f;
    juce::SmoothedValue<float> mixSmooth, depthSmooth;
};
