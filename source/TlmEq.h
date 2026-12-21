// TlmEq.h — TLM Amp dynamic EQ + spectrum analyser.
//
// Header-only, standard library only, no JUCE, no third-party/GPL code.
// All filter designs are written here from the classic RBJ Audio EQ
// Cookbook formulae (public-domain style cookbook maths, re-derived in
// this file) and standard Butterworth pole-Q tables.
//
// ---------------------------------------------------------------------------
// Dynamic EQ law (bell / low-shelf / high-shelf only; ignored otherwise)
// ---------------------------------------------------------------------------
//   detector signal : the signal entering the band, taken according to the
//                     band's channel mode (Stereo and Mid use (L+R)/2,
//                     Side uses (L-R)/2, Left/Right use that channel),
//                     passed through an RBJ band-pass (constant 0 dB peak
//                     gain) at the band frequency with Q = max(q, 0.7).
//   envelope        : one-pole follower on |detector|, attack 5 ms,
//                     release 120 ms.
//   envDb           = 20 * log10(envelope)
//   over            = envDb - dynThresholdDb
//   dynDb target    = 0                                        if over <= 0
//                   = sign(dynRangeDb) * min(|dynRangeDb|,
//                                            over * 0.5)       if over > 0
//   dynDb           : target smoothed with attack 5 ms (magnitude growing)
//                     / release 120 ms (magnitude shrinking).
//   effective gain  = gainDb + dynDb   (dynRangeDb == 0 => dynamic off)
//
// Coefficients are recomputed whenever the effective gain has moved by
// more than 0.02 dB; processing runs in sub-blocks of at most 32 samples
// so those updates stay timely. Detector/envelope/dynDb update per sample.
//
// Notes:
//  * BandPass shape is the RBJ constant-0-dB-peak-gain band-pass.
//  * Cuts are Butterworth cascades: 6 dB/oct = 1-pole, 12 = one biquad
//    (Q 0.7071), 24 = two biquads (Q 0.5412 / 1.3065), 48 = four biquads
//    (standard 8th-order Butterworth Qs). Other slope values snap to the
//    nearest of those four.
//  * Frequencies clamp to [10 Hz, min(30 kHz, 0.45 * sampleRate)],
//    gain to +/-18 dB (effective dynamic gain may reach +/-36 dB),
//    Q to [0.1, 10], dynRangeDb to +/-18 dB.
//  * responseDb()/bandResponseDb() give the static filter magnitude
//    (dynamic offset excluded), floored at -120 dB. A disabled band
//    contributes 0 dB. Channel mode does not alter the reported curve:
//    it is the response of the band's filter itself.
//  * process() performs no allocations and flushes denormal-scale state.
//  * Analyser::push() only writes a ring buffer (no allocation, no FFT),
//    so it is suitable for the audio thread with a single producer;
//    getSpectrumDb() does the FFT work and belongs on the UI thread.

#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace tlmeq {

enum Shape { Bell = 0, LowShelf = 1, HighShelf = 2, LowCut = 3, HighCut = 4, Notch = 5, BandPass = 6 };
enum ChanMode { Stereo = 0, Mid = 1, Side = 2, Left = 3, Right = 4 };

struct BandParams {
    bool enabled = true;
    int shape = Bell;
    float freq = 1000.f;        // Hz 10..30000
    float gainDb = 0.f;         // +-18 (ignored for cuts/notch/bandpass)
    float q = 1.f;              // 0.1..10
    int slopeDbOct = 12;        // cuts only: 6/12/24/48
    float dynThresholdDb = -24.f;
    float dynRangeDb = 0.f;     // -18..+18, 0 = dynamic off; sign = direction
    int chanMode = Stereo;
};

namespace detail {

constexpr double kPi = 3.14159265358979323846;

inline double clampd(double v, double lo, double hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}
// NaN-safe clamp: NaN input falls back to lo.
inline double clampFinite(double v, double lo, double hi, double fallback) {
    if (!std::isfinite(v)) return fallback;
    return clampd(v, lo, hi);
}
inline double flushDenormal(double v) {
    return (v > -1.0e-20 && v < 1.0e-20) ? 0.0 : v;
}

struct Section {
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

// One RBJ biquad section. gainDb is the (possibly dynamic) effective gain.
inline Section makeBiquad(int shape, double freq, double gainDb, double q, double sr) {
    const double w = 2.0 * kPi * freq / sr;
    const double cw = std::cos(w);
    const double alpha = std::sin(w) / (2.0 * q);
    const double A = std::pow(10.0, gainDb / 40.0);
    double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;
    switch (shape) {
        case Bell:
            b0 = 1.0 + alpha * A;  b1 = -2.0 * cw;  b2 = 1.0 - alpha * A;
            a0 = 1.0 + alpha / A;  a1 = -2.0 * cw;  a2 = 1.0 - alpha / A;
            break;
        case LowShelf: {
            const double t = 2.0 * std::sqrt(A) * alpha;
            b0 = A * ((A + 1.0) - (A - 1.0) * cw + t);
            b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cw);
            b2 = A * ((A + 1.0) - (A - 1.0) * cw - t);
            a0 = (A + 1.0) + (A - 1.0) * cw + t;
            a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cw);
            a2 = (A + 1.0) + (A - 1.0) * cw - t;
            break;
        }
        case HighShelf: {
            const double t = 2.0 * std::sqrt(A) * alpha;
            b0 = A * ((A + 1.0) + (A - 1.0) * cw + t);
            b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cw);
            b2 = A * ((A + 1.0) + (A - 1.0) * cw - t);
            a0 = (A + 1.0) - (A - 1.0) * cw + t;
            a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cw);
            a2 = (A + 1.0) - (A - 1.0) * cw - t;
            break;
        }
        case LowCut:  // RBJ high-pass
            b0 = (1.0 + cw) * 0.5;  b1 = -(1.0 + cw);  b2 = (1.0 + cw) * 0.5;
            a0 = 1.0 + alpha;       a1 = -2.0 * cw;    a2 = 1.0 - alpha;
            break;
        case HighCut:  // RBJ low-pass
            b0 = (1.0 - cw) * 0.5;  b1 = 1.0 - cw;     b2 = (1.0 - cw) * 0.5;
            a0 = 1.0 + alpha;       a1 = -2.0 * cw;    a2 = 1.0 - alpha;
            break;
        case Notch:
            b0 = 1.0;  b1 = -2.0 * cw;  b2 = 1.0;
            a0 = 1.0 + alpha;  a1 = -2.0 * cw;  a2 = 1.0 - alpha;
            break;
        case BandPass:  // constant 0 dB peak gain
        default:
            b0 = alpha;  b1 = 0.0;  b2 = -alpha;
            a0 = 1.0 + alpha;  a1 = -2.0 * cw;  a2 = 1.0 - alpha;
            break;
    }
    Section s;
    const double inv = 1.0 / a0;
    s.b0 = b0 * inv; s.b1 = b1 * inv; s.b2 = b2 * inv;
    s.a1 = a1 * inv; s.a2 = a2 * inv;
    return s;
}

// 1-pole Butterworth section (6 dB/oct cut), bilinear with pre-warping,
// expressed as a biquad with b2 = a2 = 0.
inline Section makeOnePoleCut(int shape, double freq, double sr) {
    const double K = std::tan(kPi * freq / sr);
    Section s;
    if (shape == LowCut) {           // high-pass: (1 - z^-1) / ((1+K) + (K-1) z^-1)
        s.b0 = 1.0 / (1.0 + K);
        s.b1 = -s.b0;
    } else {                         // low-pass: K (1 + z^-1) / ((1+K) + (K-1) z^-1)
        s.b0 = K / (1.0 + K);
        s.b1 = s.b0;
    }
    s.b2 = 0.0;
    s.a1 = (K - 1.0) / (K + 1.0);
    s.a2 = 0.0;
    return s;
}

inline int snappedSlope(int slopeDbOct) {
    if (slopeDbOct <= 9) return 6;
    if (slopeDbOct <= 18) return 12;
    if (slopeDbOct <= 36) return 24;
    return 48;
}

struct Sanitized {
    int shape;
    double freq, gainDb, q, dynThresholdDb, dynRangeDb;
    int slope, chanMode;
    bool enabled;
};

inline Sanitized sanitize(const BandParams& p, double sr) {
    Sanitized s;
    s.enabled = p.enabled;
    s.shape = (p.shape >= Bell && p.shape <= BandPass) ? p.shape : Bell;
    s.chanMode = (p.chanMode >= Stereo && p.chanMode <= Right) ? p.chanMode : Stereo;
    const double maxFreq = std::min(30000.0, 0.45 * sr);
    s.freq = clampFinite(p.freq, 10.0, maxFreq, 1000.0);
    s.gainDb = clampFinite(p.gainDb, -18.0, 18.0, 0.0);
    s.q = clampFinite(p.q, 0.1, 10.0, 1.0);
    s.dynThresholdDb = clampFinite(p.dynThresholdDb, -90.0, 24.0, -24.0);
    s.dynRangeDb = clampFinite(p.dynRangeDb, -18.0, 18.0, 0.0);
    s.slope = snappedSlope(p.slopeDbOct);
    return s;
}

inline bool shapeSupportsDynamic(int shape) {
    return shape == Bell || shape == LowShelf || shape == HighShelf;
}

// Build the section cascade for a band at a given effective gain.
// Returns the section count (1..4). out must hold 4 sections.
inline int makeSections(const Sanitized& s, double effectiveGainDb, double sr, Section* out) {
    const double gain = clampFinite(effectiveGainDb, -36.0, 36.0, 0.0);
    if (s.shape == LowCut || s.shape == HighCut) {
        if (s.slope == 6) {
            out[0] = makeOnePoleCut(s.shape, s.freq, sr);
            return 1;
        }
        // Butterworth pole Qs per cascade order.
        static const double q12[] = {0.70710678};
        static const double q24[] = {0.54119610, 1.30656297};
        static const double q48[] = {0.50979558, 0.60134489, 0.89997622, 2.56291545};
        const double* qs = q12;
        int n = 1;
        if (s.slope == 24) { qs = q24; n = 2; }
        if (s.slope == 48) { qs = q48; n = 4; }
        for (int i = 0; i < n; ++i)
            out[i] = makeBiquad(s.shape, s.freq, 0.0, qs[i], sr);
        return n;
    }
    out[0] = makeBiquad(s.shape, s.freq, gain, s.q, sr);
    return 1;
}

// Magnitude response (dB) of a section cascade at freqHz.
inline double sectionsResponseDb(const Section* secs, int numSecs, double freqHz, double sr) {
    const double f = clampFinite(freqHz, 0.0, 0.5 * sr, 1000.0);
    const double w = 2.0 * kPi * f / sr;
    const double c1 = std::cos(w), s1 = -std::sin(w);        // e^-jw
    const double c2 = std::cos(2.0 * w), s2 = -std::sin(2.0 * w);  // e^-2jw
    double db = 0.0;
    for (int i = 0; i < numSecs; ++i) {
        const Section& s = secs[i];
        const double nr = s.b0 + s.b1 * c1 + s.b2 * c2;
        const double ni = s.b1 * s1 + s.b2 * s2;
        const double dr = 1.0 + s.a1 * c1 + s.a2 * c2;
        const double di = s.a1 * s1 + s.a2 * s2;
        const double num = std::sqrt(nr * nr + ni * ni);
        const double den = std::sqrt(dr * dr + di * di);
        if (den <= 0.0 || num <= 0.0) return -120.0;
        db += 20.0 * std::log10(num / den);
    }
    return clampd(db, -120.0, 120.0);
}

}  // namespace detail

class DynamicEq {
public:
    static constexpr int kNumBands = 8;

    DynamicEq() {
        for (int i = 0; i < kNumBands; ++i) refreshBand(bands_[i], true);
        updateTimeConstants();
    }

    void prepare(double sampleRate) {
        sr_ = (std::isfinite(sampleRate) && sampleRate > 1000.0) ? sampleRate : 48000.0;
        updateTimeConstants();
        for (int i = 0; i < kNumBands; ++i) refreshBand(bands_[i], true);
    }

    void reset() {
        for (int i = 0; i < kNumBands; ++i) {
            clearState(bands_[i]);
            bands_[i].env = 0.0;
            bands_[i].dynDb = 0.0;
            refreshCoeffs(bands_[i], bands_[i].san.gainDb);
        }
    }

    void setBand(int index, const BandParams& p) {
        if (index < 0 || index >= kNumBands) return;
        Band& b = bands_[index];
        const detail::Sanitized prev = b.san;
        b.params = p;
        b.san = detail::sanitize(p, sr_);
        // Structural changes invalidate filter/detector state; plain
        // freq/gain/Q moves keep state to avoid clicks while dragging.
        const bool structural = prev.shape != b.san.shape ||
                                prev.chanMode != b.san.chanMode ||
                                prev.slope != b.san.slope ||
                                prev.enabled != b.san.enabled;
        if (structural) {
            clearState(b);
            b.env = 0.0;
            b.dynDb = 0.0;
        }
        if (!dynamicActive(b)) b.dynDb = 0.0;
        refreshDetector(b);
        refreshCoeffs(b, b.san.gainDb + b.dynDb);
    }

    BandParams getBand(int index) const {
        if (index < 0 || index >= kNumBands) return BandParams{};
        return bands_[index].params;
    }

    void setOutputGainDb(float db) {
        outputGainDb_ = detail::clampFinite(db, -48.0, 48.0, 0.0);
    }

    void setBypass(bool b) { bypass_ = b; }

    void process(float* left, float* right, int numSamples) {
        if (bypass_ || left == nullptr || right == nullptr || numSamples <= 0) return;
        constexpr int kSubBlock = 32;
        for (int offset = 0; offset < numSamples; offset += kSubBlock) {
            const int n = std::min(kSubBlock, numSamples - offset);
            float* L = left + offset;
            float* R = right + offset;
            for (int i = 0; i < kNumBands; ++i) {
                Band& b = bands_[i];
                if (!b.san.enabled) continue;
                if (dynamicActive(b)) updateDynamic(b, L, R, n);
                filterBand(b, L, R, n);
            }
        }
        if (outputGainDb_ != 0.0) {
            const float g = static_cast<float>(std::pow(10.0, outputGainDb_ / 20.0));
            for (int i = 0; i < numSamples; ++i) {
                left[i] *= g;
                right[i] *= g;
            }
        }
    }

    float getBandDynGainDb(int index) const {
        if (index < 0 || index >= kNumBands) return 0.f;
        const Band& b = bands_[index];
        if (!b.san.enabled || !dynamicActive(b)) return 0.f;
        return static_cast<float>(b.dynDb);
    }

    // Total static magnitude response incl. output gain, excl. dynamic.
    float responseDb(float freqHz) const {
        double db = outputGainDb_;
        for (int i = 0; i < kNumBands; ++i) {
            const Band& b = bands_[i];
            if (!b.san.enabled) continue;
            detail::Section secs[4];
            const int n = detail::makeSections(b.san, b.san.gainDb, sr_, secs);
            db += detail::sectionsResponseDb(secs, n, freqHz, sr_);
        }
        return static_cast<float>(detail::clampd(db, -120.0, 120.0));
    }

    static float bandResponseDb(const BandParams& p, float freqHz, double sampleRate) {
        const double sr = (std::isfinite(sampleRate) && sampleRate > 1000.0) ? sampleRate : 48000.0;
        const detail::Sanitized s = detail::sanitize(p, sr);
        if (!s.enabled) return 0.f;
        detail::Section secs[4];
        const int n = detail::makeSections(s, s.gainDb, sr, secs);
        return static_cast<float>(detail::sectionsResponseDb(secs, n, freqHz, sr));
    }

private:
    struct Band {
        BandParams params;
        detail::Sanitized san = detail::sanitize(BandParams{}, 48000.0);
        detail::Section secs[4];
        int numSecs = 1;
        double z1[2][4] = {};
        double z2[2][4] = {};
        // Dynamic detector
        detail::Section detSec;
        double detZ1 = 0.0, detZ2 = 0.0;
        double env = 0.0;
        double dynDb = 0.0;
        double lastEffGainDb = 0.0;
    };

    static bool dynamicActive(const Band& b) {
        return b.san.dynRangeDb != 0.0 && detail::shapeSupportsDynamic(b.san.shape);
    }

    void updateTimeConstants() {
        attackCoeff_ = 1.0 - std::exp(-1.0 / (0.005 * sr_));    // 5 ms
        releaseCoeff_ = 1.0 - std::exp(-1.0 / (0.120 * sr_));   // 120 ms
    }

    static void clearState(Band& b) {
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < 4; ++s) b.z1[c][s] = b.z2[c][s] = 0.0;
        b.detZ1 = b.detZ2 = 0.0;
    }

    void refreshDetector(Band& b) {
        const double q = std::max(b.san.q, 0.7);
        b.detSec = detail::makeBiquad(BandPass, b.san.freq, 0.0, q, sr_);
    }

    void refreshCoeffs(Band& b, double effectiveGainDb) {
        b.numSecs = detail::makeSections(b.san, effectiveGainDb, sr_, b.secs);
        b.lastEffGainDb = effectiveGainDb;
    }

    void refreshBand(Band& b, bool clear) {
        b.san = detail::sanitize(b.params, sr_);
        if (clear) {
            clearState(b);
            b.env = 0.0;
            b.dynDb = 0.0;
        }
        refreshDetector(b);
        refreshCoeffs(b, b.san.gainDb + b.dynDb);
    }

    // Run detector over this sub-block's input to the band, update the
    // envelope and smoothed dynDb per sample, then refresh coefficients
    // if the effective gain moved enough. See header comment for the law.
    void updateDynamic(Band& b, const float* L, const float* R, int n) {
        const detail::Section& d = b.detSec;
        const double range = b.san.dynRangeDb;
        const double sign = range > 0.0 ? 1.0 : -1.0;
        const double absRange = std::abs(range);
        for (int i = 0; i < n; ++i) {
            double x;
            switch (b.san.chanMode) {
                case Side:  x = 0.5 * (static_cast<double>(L[i]) - R[i]); break;
                case Left:  x = L[i]; break;
                case Right: x = R[i]; break;
                case Stereo:
                case Mid:
                default:    x = 0.5 * (static_cast<double>(L[i]) + R[i]); break;
            }
            // Detector band-pass (direct form II transposed).
            const double y = d.b0 * x + b.detZ1;
            b.detZ1 = detail::flushDenormal(d.b1 * x - d.a1 * y + b.detZ2);
            b.detZ2 = detail::flushDenormal(d.b2 * x - d.a2 * y);
            const double level = std::abs(y);
            const double envCoeff = level > b.env ? attackCoeff_ : releaseCoeff_;
            b.env = detail::flushDenormal(b.env + envCoeff * (level - b.env));

            double target = 0.0;
            if (b.env > 1.0e-12) {
                const double envDb = 20.0 * std::log10(b.env);
                const double over = envDb - b.san.dynThresholdDb;
                if (over > 0.0) target = sign * std::min(absRange, over * 0.5);
            }
            const double dynCoeff = std::abs(target) > std::abs(b.dynDb)
                                        ? attackCoeff_ : releaseCoeff_;
            b.dynDb += dynCoeff * (target - b.dynDb);
            if (std::abs(b.dynDb) < 1.0e-9) b.dynDb = 0.0;
        }
        const double effGain = b.san.gainDb + b.dynDb;
        if (std::abs(effGain - b.lastEffGainDb) > 0.02) refreshCoeffs(b, effGain);
    }

    static double runSections(Band& b, int chan, double x) {
        for (int s = 0; s < b.numSecs; ++s) {
            const detail::Section& c = b.secs[s];
            const double y = c.b0 * x + b.z1[chan][s];
            b.z1[chan][s] = detail::flushDenormal(c.b1 * x - c.a1 * y + b.z2[chan][s]);
            b.z2[chan][s] = detail::flushDenormal(c.b2 * x - c.a2 * y);
            x = y;
        }
        return x;
    }

    static void filterBand(Band& b, float* L, float* R, int n) {
        switch (b.san.chanMode) {
            case Stereo:
                for (int i = 0; i < n; ++i) {
                    L[i] = static_cast<float>(runSections(b, 0, L[i]));
                    R[i] = static_cast<float>(runSections(b, 1, R[i]));
                }
                break;
            case Mid:
                for (int i = 0; i < n; ++i) {
                    const double m = 0.5 * (static_cast<double>(L[i]) + R[i]);
                    const double s = 0.5 * (static_cast<double>(L[i]) - R[i]);
                    const double mf = runSections(b, 0, m);
                    L[i] = static_cast<float>(mf + s);
                    R[i] = static_cast<float>(mf - s);
                }
                break;
            case Side:
                for (int i = 0; i < n; ++i) {
                    const double m = 0.5 * (static_cast<double>(L[i]) + R[i]);
                    const double s = 0.5 * (static_cast<double>(L[i]) - R[i]);
                    const double sf = runSections(b, 0, s);
                    L[i] = static_cast<float>(m + sf);
                    R[i] = static_cast<float>(m - sf);
                }
                break;
            case Left:
                for (int i = 0; i < n; ++i)
                    L[i] = static_cast<float>(runSections(b, 0, L[i]));
                break;
            case Right:
            default:
                for (int i = 0; i < n; ++i)
                    R[i] = static_cast<float>(runSections(b, 0, R[i]));
                break;
        }
    }

    Band bands_[kNumBands];
    double sr_ = 48000.0;
    double outputGainDb_ = 0.0;
    bool bypass_ = false;
    double attackCoeff_ = 0.0;
    double releaseCoeff_ = 0.0;
};

// ---------------------------------------------------------------------------
// Spectrum analyser: 4096-point Hann FFT, own iterative radix-2 FFT.
// push() writes the ring buffer only (audio-thread friendly, single
// producer). getSpectrumDb() runs on the UI thread: it windows the most
// recent 4096 samples, FFTs, smooths bin magnitudes in dB (fast attack,
// slower release per call), then maps bins onto log-spaced points from
// 20 Hz to 20 kHz. Mapping is peak-preserving: each output point takes
// the highest bin inside its log-frequency interval (falling back to
// dB interpolation where the interval is narrower than one bin), so a
// narrow peak is not lost between display points.
// ---------------------------------------------------------------------------
class Analyser {
public:
    static constexpr int kFftSize = 4096;

    void prepare(double sampleRate) {
        sr_ = (std::isfinite(sampleRate) && sampleRate > 1000.0) ? sampleRate : 48000.0;
        reset();
    }

    void reset() {
        for (int i = 0; i < kFftSize; ++i) ring_[i] = 0.f;
        writePos_.store(0, std::memory_order_relaxed);
        totalWritten_.store(0, std::memory_order_relaxed);
        hasSpectrum_ = false;
        peakFreq_ = 0.f;
        for (int i = 0; i <= kFftSize / 2; ++i) smoothedDb_[i] = -120.f;
    }

    void push(const float* mono, int numSamples) {
        if (mono == nullptr || numSamples <= 0) return;
        std::size_t pos = writePos_.load(std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i) {
            ring_[pos] = mono[i];
            pos = (pos + 1) & (kFftSize - 1);
        }
        writePos_.store(pos, std::memory_order_release);
        totalWritten_.fetch_add(static_cast<std::uint64_t>(numSamples),
                                std::memory_order_release);
    }

    bool getSpectrumDb(float* outDb, int numPoints, float floorDb = -90.f) {
        if (outDb == nullptr || numPoints <= 0) return false;
        if (totalWritten_.load(std::memory_order_acquire) <
            static_cast<std::uint64_t>(kFftSize))
            return false;
        const float floor = std::isfinite(floorDb) ? floorDb : -90.f;

        // Copy the most recent frame in chronological order, Hann-windowed.
        const std::size_t start = writePos_.load(std::memory_order_acquire);
        for (int i = 0; i < kFftSize; ++i) {
            const double w = 0.5 - 0.5 * std::cos(2.0 * detail::kPi * i / (kFftSize - 1));
            re_[i] = ring_[(start + i) & (kFftSize - 1)] * w;
            im_[i] = 0.0;
        }
        fft(re_, im_, kFftSize);

        // Bin magnitudes in dB. Normalisation: a sine of amplitude A at a
        // bin centre gives |X| = A * N / 4 with a Hann window (coherent
        // gain 0.5, positive-frequency half), so scale by 4 / N to read
        // amplitude directly (full-scale sine => 0 dB).
        const double scale = 4.0 / kFftSize;
        int peakBin = 0;
        float peakDb = -1.0e30f;
        for (int bin = 0; bin <= kFftSize / 2; ++bin) {
            const double mag = std::sqrt(re_[bin] * re_[bin] + im_[bin] * im_[bin]) * scale;
            float db = mag > 1.0e-12 ? static_cast<float>(20.0 * std::log10(mag)) : -240.f;
            if (db < -240.f) db = -240.f;
            if (!hasSpectrum_) {
                smoothedDb_[bin] = db;
            } else {
                const float coeff = db > smoothedDb_[bin] ? 0.6f : 0.15f;
                smoothedDb_[bin] += coeff * (db - smoothedDb_[bin]);
            }
            if (bin >= 1 && smoothedDb_[bin] > peakDb) {
                peakDb = smoothedDb_[bin];
                peakBin = bin;
            }
        }
        hasSpectrum_ = true;
        peakFreq_ = static_cast<float>(peakBin * sr_ / kFftSize);

        // Log-frequency mapping, 20 Hz .. 20 kHz.
        const double binHz = sr_ / kFftSize;
        const double ratio = numPoints > 1
                                 ? std::pow(1000.0, 1.0 / (numPoints - 1))
                                 : 1.0;
        const double halfRatio = std::sqrt(ratio);
        for (int i = 0; i < numPoints; ++i) {
            const double f = numPoints > 1
                                 ? 20.0 * std::pow(1000.0, static_cast<double>(i) / (numPoints - 1))
                                 : 1000.0;
            float db;
            const int binLo = static_cast<int>(std::ceil((f / halfRatio) / binHz));
            const int binHi = static_cast<int>(std::floor((f * halfRatio) / binHz));
            if (binHi > binLo && binLo <= kFftSize / 2) {
                const int lo = std::max(binLo, 0);
                const int hi = std::min(binHi, kFftSize / 2);
                db = smoothedDb_[lo];
                for (int bin = lo + 1; bin <= hi; ++bin)
                    db = std::max(db, smoothedDb_[bin]);
            } else {
                const double pos = detail::clampd(f / binHz, 0.0, kFftSize / 2);
                const int b0 = static_cast<int>(pos);
                const int b1 = std::min(b0 + 1, kFftSize / 2);
                const double frac = pos - b0;
                db = static_cast<float>(smoothedDb_[b0] * (1.0 - frac) +
                                        smoothedDb_[b1] * frac);
            }
            outDb[i] = std::max(db, floor);
        }
        return true;
    }

    float peakFreqHz() const { return peakFreq_; }

private:
    // Iterative radix-2 Cooley-Tukey FFT (decimation in time), in place.
    static void fft(double* re, double* im, int n) {
        for (int i = 1, j = 0; i < n; ++i) {
            int bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) {
                std::swap(re[i], re[j]);
                std::swap(im[i], im[j]);
            }
        }
        for (int len = 2; len <= n; len <<= 1) {
            const double ang = -2.0 * detail::kPi / len;
            const double wr = std::cos(ang), wi = std::sin(ang);
            const int half = len / 2;
            for (int i = 0; i < n; i += len) {
                double cwr = 1.0, cwi = 0.0;
                for (int k = 0; k < half; ++k) {
                    const int u = i + k;
                    const int v = i + k + half;
                    const double vr = re[v] * cwr - im[v] * cwi;
                    const double vi = re[v] * cwi + im[v] * cwr;
                    re[v] = re[u] - vr;
                    im[v] = im[u] - vi;
                    re[u] += vr;
                    im[u] += vi;
                    const double nwr = cwr * wr - cwi * wi;
                    cwi = cwr * wi + cwi * wr;
                    cwr = nwr;
                }
            }
        }
    }

    double sr_ = 48000.0;
    float ring_[kFftSize] = {};
    std::atomic<std::size_t> writePos_{0};
    std::atomic<std::uint64_t> totalWritten_{0};
    float smoothedDb_[kFftSize / 2 + 1] = {};
    double re_[kFftSize] = {};
    double im_[kFftSize] = {};
    bool hasSpectrum_ = false;
    float peakFreq_ = 0.f;
};

}  // namespace tlmeq
