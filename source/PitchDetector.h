#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

// YIN pitch detector (de Cheveigne & Kawahara, 2002) for the tuner. Runs on the message thread.
class PitchDetector
{
public:
    // x: the latest n samples. Returns the frequency in Hz, or 0 if no stable pitch is present.
    float detect (const float* x, int n, double sampleRate)
    {
        const int tauMax = (int) (sampleRate / 60.0);                    // lowest note ~60 Hz
        const int tauMin = std::max (2, (int) (sampleRate / 1500.0));    // highest ~1.5 kHz
        const int w = n - tauMax;
        if (tauMax < 8 || w < tauMax)
            return 0.0f;

        diff.assign ((size_t) tauMax + 1, 0.0f);

        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double sum = 0.0;
            for (int j = 0; j < w; ++j)
            {
                const float d = x[j] - x[j + tau];
                sum += (double) (d * d);
            }
            diff[(size_t) tau] = (float) sum;
        }

        // cumulative mean normalised difference function
        diff[0] = 1.0f;
        double running = 0.0;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            running += (double) diff[(size_t) tau];
            diff[(size_t) tau] = running > 0.0 ? (float) ((double) diff[(size_t) tau] * (double) tau / running) : 1.0f;
        }

        // first dip below the absolute threshold, followed down to its local minimum
        int tauEst = -1;
        for (int tau = tauMin; tau < tauMax; ++tau)
        {
            if (diff[(size_t) tau] < 0.12f)
            {
                while (tau + 1 < tauMax && diff[(size_t) tau + 1] < diff[(size_t) tau])
                    ++tau;
                tauEst = tau;
                break;
            }
        }
        if (tauEst < 0)
            return 0.0f;

        // parabolic interpolation for sub-sample accuracy
        float better = (float) tauEst;
        if (tauEst > 1 && tauEst < tauMax)
        {
            const float s0 = diff[(size_t) tauEst - 1], s1 = diff[(size_t) tauEst], s2 = diff[(size_t) tauEst + 1];
            const float denom = 2.0f * (2.0f * s1 - s2 - s0);
            if (std::abs (denom) > 1.0e-9f)
                better += (s2 - s0) / denom;
        }
        return (float) (sampleRate / (double) better);
    }

private:
    std::vector<float> diff;
};
