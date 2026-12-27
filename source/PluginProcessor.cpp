#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "PresetManager.h"
#if defined (TLM_HAS_FACTORY_NAM) && TLM_HAS_FACTORY_NAM
 #include "BinaryData.h"   // v0.17.5: embedded Factory High Gain capture (TLMImages target)
#endif

namespace
{
    // One entry per amp head (see TLMParams::ampModelNames)
    struct Voicing
    {
        float driveMul;    // preamp gain scaling
        float bias;        // asymmetry -> even harmonics
        float stage2;      // second (cascaded) gain stage, 0 = none
        float hpHz;        // low-end tightening before the preamp
        float midHz, midQ; // centre / width of the MID control
        float cabHz;       // cab-style roll-off (top end of the speaker)
        float trimDb;      // level match between heads
        float sag;         // power-supply sag amount 0..1 (dynamic drive reduction)
        float cabBodyDb;   // cab low-mid body resonance (~240 Hz)
        float cabDipDb;    // cab mid dip (~850 Hz), negative
        float cabPresDb;   // cab presence peak (below the roll-off)
    };

    constexpr Voicing voicings[TLMParams::numAmpModels] = {
        { 0.60f, 0.03f, 0.00f,  85.0f, 650.0f, 0.8f, 6800.0f,  0.0f, 0.30f, 2.0f, -2.0f, 2.5f },   // Clean Glass   (unchanged v0.1 voicing: Fender-inspired clean, bright cab)
        { 1.90f, 0.16f, 0.25f,  85.0f, 700.0f, 0.8f, 5000.0f,  0.0f, 0.60f, 3.0f, -2.5f, 1.5f },   // Warm Blend    (NEW: driven path of the clean/drive blend; Smooth-Crunch/Plexi-level
                                                                                                //  drive, warm rolled-off top, sag 0.6 for sustain/compression feel)
        { 5.00f, 0.20f, 1.00f, 140.0f, 700.0f, 1.0f, 4200.0f, -3.0f, 0.35f, 3.0f, -4.0f, 2.5f }    // Crimson Gain  (unchanged v0.1 voicing: tight, cascaded high gain)
    };

    // knob 0..10 (5 = flat) -> dB
    inline float knobToDb (float v, float dbPerStep) { return (v - 5.0f) * dbPerStep; }

    // v0.17.9 high-gain crash fix (Sam, 2026-12-23): a NaN/Inf must
    // never reach a feedback state (delay/reverb/spring) or the
    // editor meters - once in, it never leaves and the sound breaks
    // for good. sanitize() is identity for every finite sample in
    // range, so normal settings are bit-identical.
    inline float sanitizeSample (float x, float limit)
    {
        if (! std::isfinite (x))
            return 0.0f;
        return juce::jlimit (-limit, limit, x);
    }
    inline void sanitizeBlock (float* x, int n, float limit)
    {
        for (int i = 0; i < n; ++i)
            x[i] = sanitizeSample (x[i], limit);
    }

    // --- visual pedal order (v0.8; five pedals since v0.17.1) ----------
    // Current indices: 0 drive, 1 comp, 2 chorus, 3 delay, 4 reverb.
    // Older state stored six pedals (0 gate, 1 drive .. 5 reverb) or nine
    // (plus 6 doubler, 7 env filter, 8 octaver). Migration keeps the five
    // remaining pedals in their saved relative order, renumbered 0..4.
    bool isValidPedalOrder (const std::array<int, 5>& order)
    {
        std::array<bool, 5> seen {};
        for (int v : order)
        {
            if (v < 0 || v >= 5 || seen[(size_t) v])
                return false;
            seen[(size_t) v] = true;
        }
        return true;
    }

    juce::String pedalOrderToString (const std::array<int, 5>& order)
    {
        juce::StringArray parts;
        for (int v : order)
            parts.add (juce::String (v));
        return parts.joinIntoString (",");
    }

    // Returns false (leaving `out` untouched) for anything that does not
    // migrate to a permutation of 0..4, so corrupt state can never break
    // the pedal row.
    bool pedalOrderFromString (const juce::String& text, std::array<int, 5>& out)
    {
        auto parts = juce::StringArray::fromTokens (text, ",", "");
        if (parts.size() != 5 && parts.size() != 6 && parts.size() != 9)
            return false;

        std::array<int, 5> parsed { 0, 1, 2, 3, 4 };
        if (parts.size() == 5)
        {
            for (int i = 0; i < 5; ++i)
                parsed[(size_t) i] = parts[i].getIntValue();
        }
        else
        {
            // legacy numbering: keep drive..reverb (old 1..5), drop the
            // gate (0) and the FXS units (6..8), renumber to 0..4
            int w = 0;
            for (int i = 0; i < parts.size(); ++i)
            {
                const int v = parts[i].getIntValue();
                if (v >= 1 && v <= 5 && w < 5)
                    parsed[(size_t) w++] = v - 1;
            }
            if (w != 5)
                return false;
        }

        if (! isValidPedalOrder (parsed))
            return false;

        out = parsed;
        return true;
    }

    // v0.17 tone-stack knob mapping: knob 0..10 -> pot position 0..1 with
    // the electrical centre offset so knob 5 sits in the classic stack's
    // musical middle (the passive stack is scooped by nature; the offsets
    // were measured against the WDF model - see TEST-REPORT.md).
    float tonePot (float knob, float centre)
    {
        const float k = juce::jlimit (0.0f, 10.0f, knob);
        if (k <= 5.0f)
            return centre * (k / 5.0f);
        return centre + (1.0f - centre) * ((k - 5.0f) / 5.0f);
    }
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout TLMAmpAudioProcessor::createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> params;

    auto knob = [&params] (const char* id, const char* name, float def)
    {
        params.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def));
    };
    auto sw = [&params] (const char* id, const char* name, bool def)
    {
        params.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };

    // Amp head
    sw   (TLMParams::power,    "Power",    true);
    sw   (TLMParams::stereo,   "Stereo",   true);
    knob (TLMParams::input,    "Input",    5.0f);
    knob (TLMParams::gain,     "Gain",     3.0f);   // v0.17.8 signature-clean default
    knob (TLMParams::bass,     "Bass",     6.0f);
    knob (TLMParams::mid,      "Mid",      5.0f);
    knob (TLMParams::treble,   "Treble",   4.0f);
    knob (TLMParams::presence, "Presence", 4.0f);
    knob (TLMParams::output,   "Output",   4.7f);
    // v0.17.15 corner trims (dB, 0 = unity, double-click resets to 0)
    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { TLMParams::pluginInput, 1 }, "Plugin Input",
        NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { TLMParams::pluginOutput, 1 }, "Plugin Output",
        NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));
    sw   (TLMParams::bright,   "Bright",   false);   // v0.16.2: bright switch (off = bit-identical)

    // Master EQ filters (v0.11): frequency parameters with a log-style skew.
    // Defaults sit at the fully-open ends, where the filters are bypassed.
    {
        auto hpRange = NormalisableRange<float> (10.0f, 1000.0f, 0.1f);
        hpRange.setSkewForCentre (100.0f);
        params.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { TLMParams::eqHp, 1 }, "EQ High Pass", hpRange, 10.0f));

        auto lpRange = NormalisableRange<float> (1000.0f, 20000.0f, 1.0f);
        lpRange.setSkewForCentre (6000.0f);
        params.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { TLMParams::eqLp, 1 }, "EQ Low Pass", lpRange, 20000.0f));
    }

    // Parametric EQ (v0.13): four sweep bands, Mayer 3-in-1 ranges.
    sw (TLMParams::paraOn, "Parametric EQ On", false);
    {
        auto band = [&params] (const char* id, const char* name, float lo, float hi, float centre, float def)
        {
            auto r = NormalisableRange<float> (lo, hi, 0.5f);
            r.setSkewForCentre (centre);
            params.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def));
        };
        band (TLMParams::paraFreq1, "Para Lo Freq",     20.0f,   200.0f,    63.0f,   100.0f);
        band (TLMParams::paraFreq2, "Para Lo Mid Freq", 100.0f, 1000.0f,   316.0f,   400.0f);
        band (TLMParams::paraFreq3, "Para Hi Mid Freq", 500.0f, 5000.0f,  1581.0f,  1600.0f);
        band (TLMParams::paraFreq4, "Para Hi Freq",    2000.0f, 20000.0f, 6325.0f,  6300.0f);
        auto gain = [&params] (const char* id, const char* name)
        {
            params.push_back (std::make_unique<AudioParameterFloat> (
                ParameterID { id, 1 }, name, NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f));
        };
        gain (TLMParams::paraGain1, "Para Lo Gain");
        gain (TLMParams::paraGain2, "Para Lo Mid Gain");
        gain (TLMParams::paraGain3, "Para Hi Mid Gain");
        gain (TLMParams::paraGain4, "Para Hi Gain");
    }

    // Pultec-style program EQ (v0.13)
    sw   (TLMParams::pultOn,        "Program EQ On",   false);
    knob (TLMParams::pultLowBoost,  "Pult Low Boost",  0.0f);
    knob (TLMParams::pultLowAtten,  "Pult Low Atten",  0.0f);
    knob (TLMParams::pultHighBoost, "Pult High Boost", 0.0f);
    knob (TLMParams::pultBandwidth, "Pult Bandwidth",  5.0f);
    knob (TLMParams::pultHighAtten, "Pult High Atten", 0.0f);
    params.push_back (std::make_unique<AudioParameterChoice> (ParameterID { TLMParams::pultLowFreq, 1 },
                      "Pult Low Freq", StringArray { "20", "30", "60", "100" }, 2));
    params.push_back (std::make_unique<AudioParameterChoice> (ParameterID { TLMParams::pultHighFreq, 1 },
                      "Pult High Freq", StringArray { "3", "4", "5", "8", "10", "12", "16" }, 3));
    params.push_back (std::make_unique<AudioParameterChoice> (ParameterID { TLMParams::pultAttenSel, 1 },
                      "Pult Atten Sel", StringArray { "5", "10", "20" }, 1));

    // Cab mics (v0.13)
    // Parametric EQ v2 (v0.17.2): 8 dynamic bands. Defaults are flat
    // (gain 0, dynamic range 0, output 0) and eq2_on defaults OFF, so
    // existing presets sound unchanged until the user turns it on.
    sw (TLMParams::eq2On, "Parametric EQ On", false);
    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { TLMParams::eq2Out, 1 }, "EQ Output",
        NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f));
    {
        static constexpr float defFreq[8] = { 60.0f, 150.0f, 400.0f, 1000.0f,
                                              2500.0f, 5000.0f, 8000.0f, 12000.0f };
        const StringArray shapes { "Bell", "Low Shelf", "High Shelf", "Low Cut",
                                   "High Cut", "Notch", "Band Pass" };
        const StringArray slopes { "6 dB/oct", "12 dB/oct", "24 dB/oct", "48 dB/oct" };
        const StringArray modes  { "Stereo", "Mid", "Side", "Left", "Right" };
        for (int b = 0; b < 8; ++b)
        {
            const juce::String n = "EQ Band " + juce::String (b + 1) + " ";
            auto id = [b] (const char* s) { return ParameterID { TLMParams::eq2Id (b, s), 1 }; };
            params.push_back (std::make_unique<AudioParameterBool> (id ("on"), n + "On", true));
            params.push_back (std::make_unique<AudioParameterChoice> (id ("shape"), n + "Shape", shapes, 0));
            NormalisableRange<float> fr (10.0f, 30000.0f, 0.1f);
            fr.setSkewForCentre (1000.0f);
            params.push_back (std::make_unique<AudioParameterFloat> (id ("freq"), n + "Freq", fr, defFreq[b]));
            params.push_back (std::make_unique<AudioParameterFloat> (id ("gain"), n + "Gain",
                NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f));
            NormalisableRange<float> qr (0.1f, 10.0f, 0.01f);
            qr.setSkewForCentre (1.0f);
            params.push_back (std::make_unique<AudioParameterFloat> (id ("q"), n + "Q", qr, 1.0f));
            params.push_back (std::make_unique<AudioParameterChoice> (id ("slope"), n + "Slope", slopes, 1));
            params.push_back (std::make_unique<AudioParameterFloat> (id ("dyn_thr"), n + "Dyn Threshold",
                NormalisableRange<float> (-60.0f, 0.0f, 0.5f), -24.0f));
            params.push_back (std::make_unique<AudioParameterFloat> (id ("dyn_range"), n + "Dyn Range",
                NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f));
            params.push_back (std::make_unique<AudioParameterChoice> (id ("mode"), n + "Mode", modes, 0));
        }
    }

    params.push_back (std::make_unique<AudioParameterChoice> (ParameterID { TLMParams::micAType, 1 },
                      "Mic A Type", StringArray { "Dynamic 57", "Ribbon 160", "Condenser" }, 0));
    params.push_back (std::make_unique<AudioParameterChoice> (ParameterID { TLMParams::micBType, 1 },
                      "Mic B Type", StringArray { "Dynamic 57", "Ribbon 160", "Condenser" }, 1));
    knob (TLMParams::micAPos,   "Mic A Position", 2.0f);
    knob (TLMParams::micADist,  "Mic A Distance", 2.0f);
    knob (TLMParams::micALevel, "Mic A Level",    8.0f);
    knob (TLMParams::micBPos,   "Mic B Position", 5.0f);
    knob (TLMParams::micBDist,  "Mic B Distance", 3.0f);
    knob (TLMParams::micBLevel, "Mic B Level",    0.0f);
    knob (TLMParams::roomSend,  "Room Send",      0.0f);
    // v0.17.6: cabinet size selector. Default 2x12 (index 1) is the
    // exact v0.17.5 sound; presets written before v0.17.6 have no
    // cab_size and fall back to this default.
    params.push_back (std::make_unique<AudioParameterChoice> (ParameterID { TLMParams::cabSize, 1 },
                      "Cab Size", StringArray { "1x12", "2x12", "4x12" }, 1));
    // v0.17.7: default factory IR is Darwin 2x12 (index 2) - Sam's
    // ear verdict 2026-12-23 (Darwin/Emerald beat Modelled). Fresh
    // instances only: saved states/presets keep their stored choice,
    // and pre-v0.17.6 states with no cab_ir are migrated back to
    // Modelled in setStateInformation / PresetManager::loadInternal.
    params.push_back (std::make_unique<AudioParameterChoice> (ParameterID { TLMParams::cabIr, 1 },
                      "Cab IR", StringArray { "Modelled", "Darwin 1x12", "Darwin 2x12",
                                              "Darwin 4x12", "Emerald 4x12", "Brutal 4x12",
                                              // v0.17.8 appended (indices 6-14); 0-5 unchanged
                                              // so saved presets/states recall exactly.
                                              "Darwin 1x10 Open", "Darwin 2x10 Open",
                                              "Darwin 1x12 Open", "Darwin 2x12 Open",
                                              "British 2x12", "British 2x12 Air",
                                              "Emerald 4x12 e606", "Brutal 4x12 Blend",
                                              "Brutal 4x12 Classic",
                                              // v0.17.8 second wave (indices 15-19)
                                              "Darwin 1x10 Shack", "Darwin 2x12 Slide",
                                              "Emerald 4x12 Bright", "Adventure Cab",
                                              "Vintage UK Cab" }, 2));

    StringArray models;
    for (auto* n : TLMParams::ampModelNames)
        models.add (n);
    params.push_back (std::make_unique<AudioParameterChoice> (ParameterID { TLMParams::voice, 1 }, "Amp Head", models, 0));   // v0.17.8: Clean Glass signature default

    // Gate pedal
    sw   (TLMParams::gateOn,      "Gate On",      false);
    knob (TLMParams::gateThresh,  "Gate Thresh",  4.0f);
    knob (TLMParams::gateRelease, "Gate Release", 4.0f);
    knob (TLMParams::gateDepth,   "Gate Depth",   6.0f);

    // Drive pedal
    sw   (TLMParams::driveOn,    "Drive On",    false);
    knob (TLMParams::drive,      "Drive",       4.0f);
    knob (TLMParams::driveTone,  "Drive Tone",  5.0f);
    knob (TLMParams::driveLevel, "Drive Level", 5.0f);

    // Compressor pedal
    sw   (TLMParams::compOn,     "Comp On",     true);
    knob (TLMParams::comp,       "Comp",        3.5f);
    knob (TLMParams::compAttack, "Comp Attack", 3.0f);
    knob (TLMParams::compLevel,  "Comp Level",  5.0f);

    // Chorus pedal
    sw   (TLMParams::chorusOn,    "Chorus On",    true);
    knob (TLMParams::chorus,      "Chorus",       2.0f);
    knob (TLMParams::chorusRate,  "Chorus Rate",  2.0f);
    knob (TLMParams::chorusDepth, "Chorus Depth", 4.5f);

    // Delay pedal
    sw   (TLMParams::delayOn, "Delay On", true);
    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { TLMParams::dtime, 1 }, "Delay Time",
        NormalisableRange<float> (80.0f, 800.0f, 1.0f), 340.0f));
    knob (TLMParams::dmix, "Delay Mix",      1.0f);
    knob (TLMParams::dfb,  "Delay Repeats",  3.0f);

    // Reverb pedal
    sw   (TLMParams::reverbOn, "Reverb On",   true);
    knob (TLMParams::reverb,   "Reverb",      3.0f);
    knob (TLMParams::rsize,    "Reverb Size", 4.0f);
    knob (TLMParams::rdamp,    "Reverb Damp", 6.0f);

    // v0.17: amp tremolo + spring, tube/warmth polish, RTN blend.
    // All default off/neutral (old presets unchanged).
    sw   (TLMParams::tremOn,    "Tremolo On",    false);
    knob (TLMParams::tremRate,  "Tremolo Rate",  4.0f);
    knob (TLMParams::tremDepth, "Tremolo Depth", 5.0f);
    sw   (TLMParams::springOn,  "Spring On",     false);
    knob (TLMParams::springMix, "Spring Mix",    3.0f);
    // v0.17.9 (Sam): spring wet-path HP/LP. Defaults fully open
    // (40 Hz / 12 kHz) and bypassed there, so the existing spring
    // sound is bit-identical until the knobs move.
    {
        auto hpR = NormalisableRange<float> (40.0f, 400.0f, 1.0f);
        hpR.setSkewForCentre (120.0f);
        params.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { TLMParams::springHp, 1 }, "Spring HP", hpR, 40.0f));
        auto lpR = NormalisableRange<float> (2000.0f, 12000.0f, 10.0f);
        lpR.setSkewForCentre (6000.0f);
        params.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { TLMParams::springLp, 1 }, "Spring LP", lpR, 12000.0f));
    }
    knob (TLMParams::tubeAmt,   "Tube",          0.0f);
    knob (TLMParams::warmthAmt, "Warmth",        0.0f);
    knob (TLMParams::rtnBlend,  "Capture Blend", 5.0f);

    // v0.17 pedals: doubler, envelope filter, octaver (all default off)
    sw   (TLMParams::doublerOn,     "Doubler On",     false);
    knob (TLMParams::doublerMix,    "Doubler Mix",    5.0f);
    knob (TLMParams::doublerDetune, "Doubler Detune", 4.0f);
    knob (TLMParams::doublerWidth,  "Doubler Width",  5.0f);
    sw   (TLMParams::envOn,   "Env Filter On", false);
    knob (TLMParams::envSens, "Env Sens",      5.0f);
    knob (TLMParams::envFreq, "Env Freq",      4.0f);
    knob (TLMParams::envReso, "Env Reso",      6.0f);
    sw   (TLMParams::octOn,    "Octaver On",   false);
    knob (TLMParams::octMix,   "Octaver Mix",  5.0f);
    knob (TLMParams::octTone,  "Octaver Tone", 5.0f);
    knob (TLMParams::octLevel, "Octaver Level", 5.0f);

    // v0.17.10: HALL / PLATE / AUTOWAH / PHASER / FLANGER / PITCH /
    // VELVET DRIVE - all default OFF, musical knob defaults so the
    // first stomp sounds right. SAG defaults subtle (1.0; 0 = exact
    // v0.17.9 A/B). Loudness match defaults ON: it does nothing until
    // a preset is loaded after playing (no reference = no trim), so
    // it can only remove volume jumps, never create one.
    sw   (TLMParams::hallOn,   "Hall On",   false);
    knob (TLMParams::hallMix,  "Hall Mix",  3.0f);
    knob (TLMParams::hallSize, "Hall Size", 5.5f);
    knob (TLMParams::hallDamp, "Hall Damp", 4.5f);
    sw   (TLMParams::plateOn,   "Plate On",   false);
    knob (TLMParams::plateMix,  "Plate Mix",  3.0f);
    knob (TLMParams::plateSize, "Plate Size", 5.0f);
    knob (TLMParams::plateDamp, "Plate Damp", 4.0f);
    sw   (TLMParams::wahOn,    "Autowah On",   false);
    knob (TLMParams::wahSens,  "Autowah Sens", 5.5f);
    knob (TLMParams::wahRange, "Autowah Range", 6.0f);
    knob (TLMParams::wahMix,   "Autowah Mix",  7.0f);
    sw   (TLMParams::phaserOn,    "Phaser On",    false);
    knob (TLMParams::phaserRate,  "Phaser Rate",  3.5f);
    knob (TLMParams::phaserDepth, "Phaser Depth", 6.0f);
    knob (TLMParams::phaserFb,    "Phaser Feedback", 4.0f);
    sw   (TLMParams::flangerOn,    "Flanger On",    false);
    knob (TLMParams::flangerRate,  "Flanger Rate",  3.0f);
    knob (TLMParams::flangerDepth, "Flanger Depth", 5.5f);
    knob (TLMParams::flangerFb,    "Flanger Feedback", 4.5f);
    sw   (TLMParams::pitchOn,   "Pitch On",   false);
    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { TLMParams::pitchSemi, 1 }, "Pitch Semitones",
        NormalisableRange<float> (-12.0f, 12.0f, 1.0f), 12.0f));
    knob (TLMParams::pitchMix,  "Pitch Mix",  4.5f);
    knob (TLMParams::pitchTone, "Pitch Tone", 5.0f);
    sw   (TLMParams::velvetOn,    "Velvet Drive On",    false);
    knob (TLMParams::velvetGain,  "Velvet Gain",  4.0f);
    knob (TLMParams::velvetTone,  "Velvet Tone",  5.5f);
    knob (TLMParams::velvetLevel, "Velvet Level", 5.0f);
    knob (TLMParams::sagAmt,    "Sag", 1.0f);
    sw   (TLMParams::loudMatch, "Preset Loudness Match", true);

    return { params.begin(), params.end() };
}

TLMAmpAudioProcessor::TLMAmpAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "TLM_AMP_STATE", createParameterLayout())
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };

    p.power    = get (TLMParams::power);    p.stereo   = get (TLMParams::stereo);
    p.input    = get (TLMParams::input);    p.gain     = get (TLMParams::gain);
    p.voice    = get (TLMParams::voice);    p.bass     = get (TLMParams::bass);
    p.mid      = get (TLMParams::mid);      p.treble   = get (TLMParams::treble);
    p.presence = get (TLMParams::presence); p.output   = get (TLMParams::output);
    p.pluginInput = get (TLMParams::pluginInput); p.pluginOutput = get (TLMParams::pluginOutput);
    p.bright   = get (TLMParams::bright);
    p.eqHp     = get (TLMParams::eqHp);     p.eqLp     = get (TLMParams::eqLp);

    p.paraOn   = get (TLMParams::paraOn);
    p.paraFreq1 = get (TLMParams::paraFreq1); p.paraFreq2 = get (TLMParams::paraFreq2);
    p.paraFreq3 = get (TLMParams::paraFreq3); p.paraFreq4 = get (TLMParams::paraFreq4);
    p.paraGain1 = get (TLMParams::paraGain1); p.paraGain2 = get (TLMParams::paraGain2);
    p.paraGain3 = get (TLMParams::paraGain3); p.paraGain4 = get (TLMParams::paraGain4);

    p.pultOn = get (TLMParams::pultOn);
    p.pultLowBoost = get (TLMParams::pultLowBoost);   p.pultLowAtten = get (TLMParams::pultLowAtten);
    p.pultLowFreq  = get (TLMParams::pultLowFreq);    p.pultHighBoost = get (TLMParams::pultHighBoost);
    p.pultBandwidth = get (TLMParams::pultBandwidth); p.pultHighFreq = get (TLMParams::pultHighFreq);
    p.pultHighAtten = get (TLMParams::pultHighAtten); p.pultAttenSel = get (TLMParams::pultAttenSel);

    p.micAType = get (TLMParams::micAType);   p.micAPos = get (TLMParams::micAPos);
    p.micADist = get (TLMParams::micADist);   p.micALevel = get (TLMParams::micALevel);
    p.micBType = get (TLMParams::micBType);   p.micBPos = get (TLMParams::micBPos);
    p.micBDist = get (TLMParams::micBDist);   p.micBLevel = get (TLMParams::micBLevel);
    p.roomSend = get (TLMParams::roomSend);   p.cabSize = get (TLMParams::cabSize);   p.cabIr = get (TLMParams::cabIr);

    p.gateOn   = get (TLMParams::gateOn);   p.gateThresh  = get (TLMParams::gateThresh);
    p.gateRelease = get (TLMParams::gateRelease); p.gateDepth = get (TLMParams::gateDepth);

    p.driveOn  = get (TLMParams::driveOn);  p.drive    = get (TLMParams::drive);
    p.driveTone = get (TLMParams::driveTone); p.driveLevel = get (TLMParams::driveLevel);

    p.compOn   = get (TLMParams::compOn);   p.comp     = get (TLMParams::comp);
    p.compAttack = get (TLMParams::compAttack); p.compLevel = get (TLMParams::compLevel);

    p.chorusOn = get (TLMParams::chorusOn); p.chorus   = get (TLMParams::chorus);
    p.chorusRate = get (TLMParams::chorusRate); p.chorusDepth = get (TLMParams::chorusDepth);

    p.delayOn  = get (TLMParams::delayOn);  p.dtime    = get (TLMParams::dtime);
    p.dmix     = get (TLMParams::dmix);     p.dfb      = get (TLMParams::dfb);

    p.reverbOn = get (TLMParams::reverbOn); p.reverb   = get (TLMParams::reverb);
    p.rsize    = get (TLMParams::rsize);    p.rdamp    = get (TLMParams::rdamp);

    p.tremOn = get (TLMParams::tremOn);     p.tremRate = get (TLMParams::tremRate);
    p.tremDepth = get (TLMParams::tremDepth);
    p.springOn = get (TLMParams::springOn); p.springMix = get (TLMParams::springMix);
    p.springHp = get (TLMParams::springHp); p.springLp = get (TLMParams::springLp);
    p.tubeAmt = get (TLMParams::tubeAmt);   p.warmthAmt = get (TLMParams::warmthAmt);
    p.rtnBlend = get (TLMParams::rtnBlend);
    p.doublerOn = get (TLMParams::doublerOn); p.doublerMix = get (TLMParams::doublerMix);
    p.doublerDetune = get (TLMParams::doublerDetune); p.doublerWidth = get (TLMParams::doublerWidth);
    p.envOn = get (TLMParams::envOn);   p.envSens = get (TLMParams::envSens);
    p.envFreq = get (TLMParams::envFreq); p.envReso = get (TLMParams::envReso);
    p.octOn = get (TLMParams::octOn);     p.octMix = get (TLMParams::octMix);
    p.octTone = get (TLMParams::octTone); p.octLevel = get (TLMParams::octLevel);
    p.hallOn = get (TLMParams::hallOn);   p.hallMix = get (TLMParams::hallMix);
    p.hallSize = get (TLMParams::hallSize); p.hallDamp = get (TLMParams::hallDamp);
    p.plateOn = get (TLMParams::plateOn); p.plateMix = get (TLMParams::plateMix);
    p.plateSize = get (TLMParams::plateSize); p.plateDamp = get (TLMParams::plateDamp);
    p.wahOn = get (TLMParams::wahOn);     p.wahSens = get (TLMParams::wahSens);
    p.wahRange = get (TLMParams::wahRange); p.wahMix = get (TLMParams::wahMix);
    p.phaserOn = get (TLMParams::phaserOn); p.phaserRate = get (TLMParams::phaserRate);
    p.phaserDepth = get (TLMParams::phaserDepth); p.phaserFb = get (TLMParams::phaserFb);
    p.flangerOn = get (TLMParams::flangerOn); p.flangerRate = get (TLMParams::flangerRate);
    p.flangerDepth = get (TLMParams::flangerDepth); p.flangerFb = get (TLMParams::flangerFb);
    p.pitchOn = get (TLMParams::pitchOn); p.pitchSemi = get (TLMParams::pitchSemi);
    p.pitchMix = get (TLMParams::pitchMix); p.pitchTone = get (TLMParams::pitchTone);
    p.velvetOn = get (TLMParams::velvetOn); p.velvetGain = get (TLMParams::velvetGain);
    p.velvetTone = get (TLMParams::velvetTone); p.velvetLevel = get (TLMParams::velvetLevel);
    p.sagAmt = get (TLMParams::sagAmt);   p.loudMatch = get (TLMParams::loudMatch);
    p.eq2On = get (TLMParams::eq2On);     p.eq2Out = get (TLMParams::eq2Out);
    for (int b = 0; b < 8; ++b)
    {
        auto g = [this, b] (const char* s) { return apvts.getRawParameterValue (TLMParams::eq2Id (b, s)); };
        p.eq2BandOn[b] = g ("on");        p.eq2Shape[b]    = g ("shape");
        p.eq2Freq[b]   = g ("freq");      p.eq2Gain[b]     = g ("gain");
        p.eq2Q[b]      = g ("q");         p.eq2Slope[b]    = g ("slope");
        p.eq2DynThr[b] = g ("dyn_thr");   p.eq2DynRange[b] = g ("dyn_range");
        p.eq2Mode[b]   = g ("mode");
    }

    lastNamFolder = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads");
    lastIrFolder = lastNamFolder;
    lastRtnFolder = lastNamFolder;
    irFormats.registerBasicFormats();
    presets = std::make_unique<PresetManager> (*this);
}

TLMAmpAudioProcessor::~TLMAmpAudioProcessor() { stopDiRecording(); }

bool TLMAmpAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

//==============================================================================
void TLMAmpAudioProcessor::prepareToPlay (double sr, int samplesPerBlock)
{
    sampleRate = sr;
    currentSR = sr;

    const auto numCh = (juce::uint32) juce::jmax (1, getTotalNumOutputChannels());
    juce::dsp::ProcessSpec spec { sr, (juce::uint32) samplesPerBlock, numCh };

    for (auto* g : { &inputGain, &compMakeup, &outputGain, &namInGain, &driveLevelGain, &pluginOutputGain })
    {
        g->prepare (spec);
        g->setRampDurationSeconds (0.05);
    }

    compressor.prepare (spec);
    compressor.setRelease (180.0f);

    for (auto* f : { &driveHP, &driveLP, &inputHP, &dcBlock, &lowShelf, &midPeak, &highShelf, &presenceShelf,
                     &brightShelf,
                     &cabHP, &cabBody, &cabNotch, &cabPres, &cabLP, &cabLP2,
                     &pultLowBoostF, &pultLowAttenF, &pultLowDipF, &pultHighBoostF, &pultHighAttenF })
        f->prepare (spec);

    // v0.16.2: the bright switch is one fixed shelf - set it once here;
    // processBlock only runs it while the switch is on.
    *brightShelf.state = *Coeffs::makeHighShelf (sr, 3800.0f, 0.7f, juce::Decibels::decibelsToGain (4.0f));

    // v0.13: EQ units + cab mics
    for (auto& f : micAFilters)  f.prepare (spec);
    for (auto& f : micBFilters)  f.prepare (spec);
    roomFx.prepare (spec);
    roomFx.reset();
    // v0.17.5: distance room blend + Crimson extras + calibration.
    // Smoothed values start AT the current knob values so loading a
    // preset/project does not ramp the distance or the trim.
    distRoomFx.prepare (spec);
    distRoomFx.reset();
    distRoomLP.prepare (spec);
    *distRoomLP.state = *Coeffs::makeLowPass (sr, 3800.0f, 0.707f);
    micScratchA.setSize ((int) numCh, samplesPerBlock);
    micScratchB.setSize ((int) numCh, samplesPerBlock);
    micRoomScratch.setSize ((int) numCh, samplesPerBlock);
    for (auto& f : cabSizeFilters) f.prepare (spec);
    cabSizeScratch.setSize ((int) numCh, samplesPerBlock);
    cabSizeMorph = p.cabSize->load();   // start AT the saved size, no ramp on load
    // v0.17.6: a selected factory IR is (re)loaded at the host rate.
    if ((int) p.cabIr->load() > 0
        && ((int) p.cabIr->load() != factoryIrIndex || factoryIrLoadedAtRate != sr))
        applyCabIrSelection ((int) p.cabIr->load());
    lastCabSizeCoeff = 1e9f;            // force coefficient refresh
    crimsonHP.prepare (spec);
    crimsonDepth.prepare (spec);
    *crimsonHP.state    = *Coeffs::makeHighPass (sr, 120.0f, 0.707f);
    *crimsonDepth.state = *Coeffs::makePeakFilter (sr, 95.0f, 0.9f, juce::Decibels::decibelsToGain (3.2f));
    micDistSmoothA = p.micADist->load();
    micDistSmoothB = p.micBDist->load();
    lastMicDistCoeffA = lastMicDistCoeffB = 1e9f;   // force distance coefficient refresh
    lastMicA[0] = lastMicA[1] = lastMicB[0] = lastMicB[1] = 1e9f;
    lastToneStackMode = -1;
    for (auto* sm : { &micDirectGainA, &micDirectGainB, &micRoomGainA, &micRoomGainB, &calibGainSmooth })
        sm->reset (sr, 0.08);   // 80 ms ramps: no zipper, still feels immediate
    calibGainSmooth.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (
        p.pluginInput->load() + inputCalibDb.load()));   // v0.17.15 corner INPUT (+ legacy calib, normally 0)
    {
        // Start the distance gains AT the current knob positions.
        auto initDist = [] (float dist, float neutral,
                            juce::SmoothedValue<float>& direct, juce::SmoothedValue<float>& room)
        {
            const float dev = dist - neutral;
            direct.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (
                juce::jlimit (-4.4f, 1.8f, -dev * 0.55f)));
            room.setCurrentAndTargetValue (dev > 0.0f ? juce::jmin (dev / 7.0f, 1.0f) * 0.38f : 0.0f);
        };
        initDist (micDistSmoothA, 2.0f, micDirectGainA, micRoomGainA);
        initDist (micDistSmoothB, 3.0f, micDirectGainB, micRoomGainB);
    }
    distRoomTailSamples = 0;


    *driveHP.state = *Coeffs::makeHighPass (sr, 400.0f, 0.707f);   // pedal: only the upper band gets clipped
    *dcBlock.state = *Coeffs::makeHighPass (sr, 20.0f, 0.707f);    // removes DC from the asymmetric shaper
    *cabHP.state   = *Coeffs::makeHighPass (sr, 75.0f, 0.707f);    // speaker low-end cut-off (built-in cab only)

    // v0.17: Signalsmith FIR oversampling. Sized for at least 8192-sample
    // blocks so a host block-size change mid-session cannot overrun them.
    preparedMaxBlock = juce::jmax (samplesPerBlock, 8192);
    ampOS.prepare (2, preparedMaxBlock);     // 4x cascade around the preamp
    driveOS.prepare (1, preparedMaxBlock);   // 2x around the drive pedal
    baseLatency = ampOS.latencySamples() + driveOS.latencySamples();
    updateLatency();

    // v0.17 DSP sections
    toneStack.prepare (sr);
    lastToneBass = lastToneMid = lastToneTreble = 1e9f;
    airWarm.prepare (sr);
    tremFx.prepare (sr);
    springFx.prepare (sr);
    springFx.setParams (0.45f, 0.55f, 0.35f, 1.0f);   // D=1: core returns wet only
    doublerFx.prepare (sr);
    // v0.17.9 spring wet EQ filters + log-frequency smoothing
    {
        juce::dsp::ProcessSpec spec { sr, (juce::uint32) samplesPerBlock, 1 };
        for (auto* f : { &springHpL, &springHpR, &springLpL, &springLpR })
        {
            f->prepare (spec);
            f->reset();
        }
        springHpSmooth.reset (sr, 0.05);
        springLpSmooth.reset (sr, 0.05);
        springHpSmooth.setCurrentAndTargetValue (std::log (juce::jlimit (40.0f, 400.0f, p.springHp->load())));
        springLpSmooth.setCurrentAndTargetValue (std::log (juce::jlimit (2000.0f, 12000.0f, p.springLp->load())));
        lastSpringHp = lastSpringLp = 1e9f;
    }
    adaaStage1.reset(); adaaStage2.reset(); adaaStage3.reset(); adaaDrive.reset();
    rtnScratch.setSize (1, preparedMaxBlock);
    springScratchL.setSize (1, preparedMaxBlock);
    springScratchR.setSize (1, preparedMaxBlock);
    monoScratchR.setSize (1, preparedMaxBlock);
    rtnA.prepare (sr, samplesPerBlock);
    rtnB.prepare (sr, samplesPerBlock);

    driveScratch.setSize (1, samplesPerBlock);

    chorusFx.prepare (sr);

    // v0.17.2 parametric EQ v2 + display analysers
    eq2.prepare (sr);
    eqAnalyserPre.prepare (sr);
    eqAnalyserPost.prepare (sr);
    eqMonoScratch.setSize (1, samplesPerBlock);
    for (auto& d : eqDynGainDb) d.store (0.0f);

    delay.setMaximumDelayInSamples ((int) (sr * 2.0));
    delay.prepare (spec);
    delay.reset();

    reverbFx.prepare (spec);
    reverbFx.reset();

    ampDriveSmooth.reset (sr * 4.0, 0.05);             // stepped once per sample of the 4x oversampled amp loop
    ampDriveSmooth.setCurrentAndTargetValue (1.0f);
    driveKSmooth.reset (sr * 2.0, 0.05);
    driveKSmooth.setCurrentAndTargetValue (1.0f);
    delayTimeSmooth.reset (sr, 0.15);
    delayTimeSmooth.setCurrentAndTargetValue ((float) (sr * 0.36));

    // 3-stage preamp: one-pole inter-stage filters + sag follower, all at the oversampled rate (sr * 4)
    {
        const double osRate = sr * 4.0;
        osRateHz = osRate;
        const auto onePole = [osRate] (double fc) { return (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * fc / osRate)); };
        stage12HpCoef = onePole (80.0);      // stage 1 -> 2: high-pass 80 Hz, low-pass 8 kHz
        stage12LpCoef = onePole (8000.0);
        stage23HpCoef = onePole (130.0);     // stage 2 -> 3: high-pass 130 Hz, low-pass 7 kHz
        stage23LpCoef = onePole (7000.0);
        sagAttackCoef  = (float) (1.0 - std::exp (-1.0 / (0.008 * osRate)));    // ~8 ms
        sagReleaseCoef = (float) (1.0 - std::exp (-1.0 / (0.180 * osRate)));    // ~180 ms
        stage12HpState = stage12LpState = stage23HpState = stage23LpState = 0.0f;
        sagEnv = 0.0f;
        // v0.17.5 Crimson interstage treble peaker low-pass (the
        // peaker adds back y - lp(y), a gentle high shelf into the
        // cold-clipper stage; see the amp loop).
        crimPeakLpCoef = onePole (1400.0);
        crimPeakLpState = 0.0f;
    }

    delayFbState[0] = delayFbState[1] = 0.0f;
    gateEnv = 0.0f; gateGain = 1.0f; gateHold = 0; gateOpen = true;
    lastBass = lastMid = lastTreble = lastPres = lastCab = lastDriveTone = lastHp = lastMidHz = 1e9f;   // force coefficient refresh
    lastCabBody = lastCabDip = lastCabPres = 1e9f;

    // v0.17.10 units
    hallFx.prepare (sr);
    plateFx.prepare (sr);
    wahFx.prepare (sr);
    phaserFx.prepare (sr);
    flangerFx.prepare (sr);
    pitchFx.prepare (sr);
    velvetFx.prepare (sr);
    powerStage.prepare (sr);
    loudMeter.prepare (sr);
    fxScratchL.setSize (1, preparedMaxBlock);
    fxScratchR.setSize (1, preparedMaxBlock);
    loudTrimSmooth = loudTrimDb.load();
    lastNamLatency = -1;

    nam.prepare (sr, samplesPerBlock);
    restoreNamFromState();
    restoreIrFromState();
    restoreRtnFromState();
}

void TLMAmpAudioProcessor::updateLatency()
{
    // v0.17: the FFTConvolver cab adds zero latency; the oversamplers'
    // FIR latency is the whole reported figure. v0.17.10: + NAM
    // resampler latency when host rate != model rate (0 at 48k/48k).
    lastNamLatency = nam.getLatencySamples();
    setLatencySamples (baseLatency + (irLoaded.load() ? cabConv.latencySamples() : 0)
                       + lastNamLatency);
}

bool TLMAmpAudioProcessor::isLoudMatchOn() const
{
    return p.loudMatch != nullptr && p.loudMatch->load() > 0.5f;
}

void TLMAmpAudioProcessor::captureLoudnessReference()
{
    // Called by PresetManager just before a preset load. Only a real
    // playing reference counts; otherwise adaptation stays off and
    // the trim is left exactly where it is (0 on a fresh instance).
    if (isLoudMatchOn() && loudMeter.hasReference())
    {
        loudRefDb = loudMeter.slowDb();
        loudRefValid = true;
        loudAdapting = true;
    }
    else
    {
        loudRefValid = false;
        loudAdapting = false;
    }
}

void TLMAmpAudioProcessor::updateParameters (int numSamples)
{
    const int v = juce::jlimit (0, TLMParams::numAmpModels - 1, (int) p.voice->load());
    const auto& vo = voicings[v];

    inputGain.setGainDecibels  (knobToDb (p.input->load(),  2.4f));
    outputGain.setGainDecibels (knobToDb (p.output->load(), 2.4f) + (nam.isLoaded() ? 0.0f : vo.trimDb));
    namInGain.setGainDecibels  ((p.gain->load() - 3.5f) * 2.4f);

    // Compressor pedal: one knob controls threshold / ratio / makeup
    compAmt = p.comp->load() / 10.0f;
    compressor.setThreshold (-6.0f - compAmt * 26.0f);
    compressor.setRatio (2.0f + compAmt * 3.0f);
    compressor.setAttack (2.0f + p.compAttack->load() * 6.0f);
    compMakeup.setGainDecibels (compAmt * 7.0f + knobToDb (p.compLevel->load(), 1.5f));

    // Built-in preamp. v0.12 gain staging (Sam's ear-test: "Gain mostly
    // raises volume"): the drive target is tapered - unchanged at gain 0,
    // about x1.19 at the 3.5 default, about x1.59 at gain 10 - and the
    // makeup below compensates with a gentler exponent, so turning Gain up
    // adds saturation much faster than loudness.
    const float gainKnob = p.gain->load();
    ampDriveSmooth.setTargetValue (vo.driveMul * (0.6f + gainKnob * 0.95f + gainKnob * gainKnob * 0.06f));
    driveBias = vo.bias;
    ampStage2 = vo.stage2;
    ampSag = vo.sag;

    // v0.17.5 Crimson Gain re-voice (own DSP only; see DSP-NOTES.md).
    // crimsonNewActive gates EVERY change below and in processBlock,
    // so Clean Glass / Warm Blend - and Crimson with the legacy
    // switch on - run the exact v0.17.4 code path and coefficients.
    crimsonNewActive = (v == 2 && ! crimsonLegacy.load());
    if (crimsonNewActive)
    {
        ampSag = 0.04f;   // stiff supply: modern high gain is immediate, not spongy (was 0.35)
        // Tighter lows BEFORE distortion: steeper interstage high-passes
        // (the input HP also rises and gains a second stage - below).
        const auto onePoleOs = [this] (double fc)
        { return (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * fc / osRateHz)); };
        stage12HpCoef = onePoleOs (150.0);   // was 80 Hz
        stage23HpCoef = onePoleOs (190.0);   // was 130 Hz
    }
    else
    {
        const auto onePoleOs = [this] (double fc)
        { return (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * fc / osRateHz)); };
        stage12HpCoef = onePoleOs (80.0);
        stage23HpCoef = onePoleOs (130.0);
    }

    // Warm Blend (amp 1): the Gain knob also sweeps the clean/drive mix. blendMix is
    // the DRIVEN path's share: 0.25 at gain 0 (mostly clean) up to 0.90 at gain 10
    // (mostly drive) - at least 10% clean always survives for pick articulation.
    blendActive = (v == 1);
    blendMix = 0.25f + 0.65f * juce::jlimit (0.0f, 1.0f, p.gain->load() / 10.0f);

    auto changed = [] (float a, float& b) { if (std::abs (a - b) > 1e-4f) { b = a; return true; } return false; };
    using juce::Decibels;

    // Drive pedal
    const float dr = p.drive->load() / 10.0f;
    driveKSmooth.setTargetValue (1.0f + 35.0f * std::pow (dr, 1.6f));
    driveLevelGain.setGainDecibels (knobToDb (p.driveLevel->load(), 2.4f));
    const float tone = p.driveTone->load();
    if (changed (tone, lastDriveTone))
    {
        const float fc = juce::jmin (700.0f * std::pow (2.0f, tone * 0.32f), (float) (sampleRate * 0.45));
        *driveLP.state = *Coeffs::makeLowPass (sampleRate, fc, 0.707f);
    }

    // Noise gate
    {
        const float thrDb = -75.0f + p.gateThresh->load() * 5.0f;                 // knob 0..10 -> -75..-25 dB (peak level)
        gateOpenThr  = Decibels::decibelsToGain (thrDb);
        gateCloseThr = gateOpenThr * 0.63f;                                       // ~4 dB hysteresis
        gateFloor    = Decibels::decibelsToGain (-(6.0f + p.gateDepth->load() * 7.4f));
        const float relMs = 20.0f + p.gateRelease->load() * p.gateRelease->load() * 4.0f;   // 20..420 ms
        const float sr = (float) sampleRate;
        gateAtkCoef  = 1.0f - std::exp (-1.0f / (0.001f * sr));
        gateRelCoef  = 1.0f - std::exp (-1.0f / (relMs * 0.001f * sr));
        gateEnvDecay = std::exp (-1.0f / (0.010f * sr));
        gateHoldSamples = (int) (0.04f * sr);
    }

    // Tone stack (v0.17): the classic passive circuit as a WDF model
    // (chowdsp_wdf) replaces the v0.16 biquad approximation. Knobs map to
    // pot positions with measured centre offsets (see tonePot). Presence
    // stays a shelf after the stack, and BRIGHT is unchanged.
    // v0.17.5: Crimson presence sits a little lower and moves a
    // little more (power-amp presence/resonance feel); the fixed
    // depth peak is crimsonDepth, run after the stack in processBlock.
    const float presDb = knobToDb (p.presence->load(), crimsonNewActive ? 2.3f : 2.0f);

    const float hpHz = crimsonNewActive ? 175.0f : vo.hpHz;   // tighter pre-distortion low cut
    if (changed (hpHz, lastHp))
        *inputHP.state = *Coeffs::makeHighPass (sampleRate, hpHz, 0.707f);
    {
        // Per-head tone-stack component values (v0.17.5): Crimson gets
        // a high-gain-style network + knob centres; every other mode
        // restores the classic values exactly.
        const int stackMode = crimsonNewActive ? 1 : 0;
        const bool modeChanged = (stackMode != lastToneStackMode);
        if (modeChanged)
        {
            lastToneStackMode = stackMode;
            if (crimsonNewActive)
                toneStack.setComponentValues (470e-12, 22e-9, 22e-9, 39e3, 250e3, 1e6, 50e3);
            else
                toneStack.setClassicValues();
        }
        const float b = p.bass->load(), m = p.mid->load(), t = p.treble->load();
        if (modeChanged | changed (b, lastToneBass) | changed (m, lastToneMid) | changed (t, lastToneTreble))
        {
            if (crimsonNewActive)
                toneStack.setParams (tonePot (t, 0.38f), tonePot (b, 0.82f), tonePot (m, 0.55f));
            else
                toneStack.setParams (tonePot (t, 0.35f), tonePot (b, 0.90f), tonePot (m, 0.85f));
        }
    }
    // lastPres also encodes the mode (offset by 100 in Crimson) so a
    // head switch refreshes the shelf frequency even at the same knob.
    if (changed (presDb + (crimsonNewActive ? 100.0f : 0.0f), lastPres))
        *presenceShelf.state = *Coeffs::makeHighShelf (sampleRate, crimsonNewActive ? 5000.0f : 6000.0f, 0.7f,
                                                       Decibels::decibelsToGain (presDb));

    // v0.17 amp FX + polish amounts (all default off/neutral)
    tremFx.rateHz = 0.5f + (p.tremRate->load() / 10.0f) * 11.5f;
    tremFx.depth  = juce::jlimit (0.0f, 1.0f, p.tremDepth->load() / 10.0f) * 0.85f;
    airTube.amount = juce::jlimit (0.0f, 1.0f, p.tubeAmt->load() / 10.0f);
    airWarm.amount = juce::jlimit (0.0f, 1.0f, p.warmthAmt->load() / 10.0f);
    doublerFx.mix    = juce::jlimit (0.0f, 1.0f, p.doublerMix->load() / 10.0f);
    doublerFx.detune = juce::jlimit (0.0f, 1.0f, p.doublerDetune->load() / 10.0f);
    doublerFx.width  = juce::jlimit (0.0f, 1.0f, p.doublerWidth->load() / 10.0f);
    // v0.17.9 spring wet EQ targets (log-Hz, smoothed per block below)
    springHpSmooth.setTargetValue (std::log (juce::jlimit (40.0f, 400.0f, p.springHp->load())));
    springLpSmooth.setTargetValue (std::log (juce::jlimit (2000.0f, 12000.0f, p.springLp->load())));
    // (env/oct parameters remain for old-state compatibility only)

    // Cab voicing network (built-in amp only). cabHP is fixed (set in prepareToPlay).
    {
        const bool bodyChanged  = changed (vo.cabBodyDb, lastCabBody);
        const bool dipChanged   = changed (vo.cabDipDb, lastCabDip);
        const bool presChanged  = changed (vo.cabPresDb, lastCabPres);
        const bool cabHzChanged = changed (vo.cabHz, lastCab);

        if (bodyChanged)
            *cabBody.state = *Coeffs::makePeakFilter (sampleRate, 240.0f, 0.9f, Decibels::decibelsToGain (vo.cabBodyDb));
        if (dipChanged)
            *cabNotch.state = *Coeffs::makePeakFilter (sampleRate, 850.0f, 1.1f, Decibels::decibelsToGain (vo.cabDipDb));
        if (presChanged || cabHzChanged)
        {
            const float presHz = juce::jmin (vo.cabHz * 0.58f, (float) (sampleRate * 0.40));
            *cabPres.state = *Coeffs::makePeakFilter (sampleRate, presHz, 1.0f, Decibels::decibelsToGain (vo.cabPresDb));
        }
        if (cabHzChanged)
        {
            const auto lp = Coeffs::makeLowPass (sampleRate, vo.cabHz, 0.707f);
            *cabLP.state  = *lp;     // two cascaded low-passes = ~24 dB/oct top-end roll-off
            *cabLP2.state = *lp;
        }
    }

    // Parametric EQ v2 (v0.17.2): sync the 8 dynamic bands. Cheap enough
    // per block; the engine only recomputes coefficients on change.
    {
        static constexpr int slopes[4] = { 6, 12, 24, 48 };
        for (int b = 0; b < 8; ++b)
        {
            tlmeq::BandParams bp;
            bp.enabled        = p.eq2BandOn[b]->load() > 0.5f;
            bp.shape          = juce::jlimit (0, 6, (int) p.eq2Shape[b]->load());
            bp.freq           = p.eq2Freq[b]->load();
            bp.gainDb         = p.eq2Gain[b]->load();
            bp.q              = p.eq2Q[b]->load();
            bp.slopeDbOct     = slopes[juce::jlimit (0, 3, (int) p.eq2Slope[b]->load())];
            bp.dynThresholdDb = p.eq2DynThr[b]->load();
            bp.dynRangeDb     = p.eq2DynRange[b]->load();
            bp.chanMode       = juce::jlimit (0, 4, (int) p.eq2Mode[b]->load());
            eq2.setBand (b, bp);
        }
        eq2.setOutputGainDb (p.eq2Out->load());
        eq2.setBypass (p.eq2On->load() <= 0.5f);
    }

    // Pultec-style EQ (v0.13). Knob 0..10 maps: low boost up to +13.5 dB,
    // low atten up to -15 dB shelf PLUS a dip peak just above the shelf
    // (that interaction is the low-end trick), high boost up to +16 dB
    // peak whose Q narrows/widens with BANDWIDTH, high atten shelf -14 dB.
    {
        static constexpr float lowHz[4]   = { 20.0f, 30.0f, 60.0f, 100.0f };
        static constexpr float highHz[7]  = { 3000.0f, 4000.0f, 5000.0f, 8000.0f, 10000.0f, 12000.0f, 16000.0f };
        static constexpr float attenHz[3] = { 5000.0f, 10000.0f, 20000.0f };
        const float vals[8] = { p.pultLowBoost->load(), p.pultLowAtten->load(), p.pultLowFreq->load(),
                                p.pultHighBoost->load(), p.pultBandwidth->load(), p.pultHighFreq->load(),
                                p.pultHighAtten->load(), p.pultAttenSel->load() };
        bool any = false;
        for (int i = 0; i < 8; ++i) any |= changed (vals[i], lastPult[i]);
        if (any)
        {
            const float lf = lowHz[juce::jlimit (0, 3, (int) vals[2])];
            const float hf = highHz[juce::jlimit (0, 6, (int) vals[5])];
            const float af = attenHz[juce::jlimit (0, 2, (int) vals[7])];
            // v0.17.2 refinement: broader, gentler shelves (Q 0.55), the
            // atten dip moved a little higher and deeper so the boost+atten
            // trick scoops more clearly, BANDWIDTH sweeps Q exponentially
            // (2.8 sharp .. 0.45 broad) like the hardware control feel.
            *pultLowBoostF.state  = *Coeffs::makeLowShelf  (sampleRate, lf, 0.55f, Decibels::decibelsToGain (vals[0] * 1.25f));
            *pultLowAttenF.state  = *Coeffs::makeLowShelf  (sampleRate, lf, 0.55f, Decibels::decibelsToGain (-vals[1] * 1.35f));
            *pultLowDipF.state    = *Coeffs::makePeakFilter (sampleRate, juce::jmin (lf * 2.6f, (float) (sampleRate * 0.40)), 0.9f,
                                                             Decibels::decibelsToGain (-vals[1] * 0.70f));
            *pultHighBoostF.state = *Coeffs::makePeakFilter (sampleRate, juce::jmin (hf, (float) (sampleRate * 0.45)),
                                                             2.8f * std::pow (0.16f, vals[4] / 10.0f), Decibels::decibelsToGain (vals[3] * 1.5f));
            *pultHighAttenF.state = *Coeffs::makeHighShelf (sampleRate, juce::jmin (af, (float) (sampleRate * 0.45)), 0.6f,
                                                            Decibels::decibelsToGain (-vals[6] * 1.3f));
        }
    }

    // Cab mics (v0.13 + v0.17.5 distance detail): per mic - a
    // presence peak (type + position), a low shelf (proximity + type
    // warmth), a high shelf (type air/darkness) and a distance
    // low-pass. Position 0 = cone centre (bright, full bass),
    // 10 = cone edge (soft, lean). Distance 0 = on the grille,
    // 10 = back.
    //
    // v0.17.5 DISTANCE now also moves level, proximity and room
    // blend, all relative to each mic's DEFAULT distance (A=2, B=3):
    //   near  -> a little louder/direct, proximity bass up, HF clearer
    //   far   -> direct level down, HF gently reduced (existing LP +
    //            shelf), proximity thins, room blend fades in
    // At the default distance every added term is exactly neutral
    // (direct gain 1, room gain 0, shelves bypassed, LP coefficient
    // from the unchanged v0.13 formula), so default presets are
    // bit-identical to v0.17.4. The distance value itself is
    // one-pole smoothed per block (~60 ms) and the gains are
    // SmoothedValues, so knob moves never zipper.
    {
        auto smoothDist = [this, numSamples] (float target, float& state)
        {
            // ~60 ms one-pole, stepped once per block. Snaps the last
            // fraction so the default distance is reached exactly.
            const float blockSec = (float) juce::jmax (1, numSamples) / (float) juce::jmax (8000.0, sampleRate);
            const float coef = 1.0f - std::exp (-blockSec / 0.060f);
            state += coef * (target - state);
            if (std::abs (target - state) < 0.0005f)
                state = target;
            return state;
        };
        const float distA = smoothDist (p.micADist->load(), micDistSmoothA);
        const float distB = smoothDist (p.micBDist->load(), micDistSmoothB);

        auto updateMic = [this, &changed] (Atom typeA, Atom posA, float dist,
                                           Duplicator* filters, float* last, float& lastDistCoeff,
                                           float neutralDist,
                                           juce::SmoothedValue<float>& directGain,
                                           juce::SmoothedValue<float>& roomGain)
        {
            const float type = typeA->load(), pos = posA->load();
            if (changed (type, last[0]) | changed (pos, last[1]))
            {
                const int t = juce::jlimit (0, 2, (int) type);
                const float centre = 1.0f - pos / 10.0f;                    // 1 at the cone centre
                static constexpr float peakHz[3]  = { 4800.0f, 3000.0f, 3200.0f };
                static constexpr float peakDb[3]  = { 3.2f, 0.8f, 1.6f };
                static constexpr float lowDb[3]   = { -0.8f, 1.5f, 0.3f };
                static constexpr float highDb[3]  = { 0.0f, -4.0f, 2.8f };
                static constexpr float highHzT[3] = { 9000.0f, 7500.0f, 10500.0f };
                *filters[0].state = *Coeffs::makePeakFilter (sampleRate, peakHz[t], 0.9f,
                                                             Decibels::decibelsToGain (peakDb[t] + centre * 2.2f));
                *filters[1].state = *Coeffs::makeLowShelf (sampleRate, 160.0f, 0.7f,
                                                           Decibels::decibelsToGain (lowDb[t] + centre * 2.4f));
                *filters[2].state = *Coeffs::makeHighShelf (sampleRate, highHzT[t], 0.7f,
                                                            Decibels::decibelsToGain (highDb[t]));
            }
            if (changed (dist, lastDistCoeff))
            {
                // Unchanged v0.13 distance low-pass.
                *filters[3].state = *Coeffs::makeLowPass (sampleRate, juce::jmin (17000.0f - dist * 1050.0f, (float) (sampleRate * 0.45)), 0.707f);
                const float dev = dist - neutralDist;   // 0 at the default distance
                // Proximity: near = fuller lows, far = thinner.
                *filters[4].state = *Coeffs::makeLowShelf (sampleRate, 180.0f, 0.7f,
                    Decibels::decibelsToGain (juce::jlimit (-3.5f, 1.8f, -dev * 0.55f)));
                // Air: near = clearer, far = gently darker (on top of the LP).
                *filters[5].state = *Coeffs::makeHighShelf (sampleRate, 5000.0f, 0.7f,
                    Decibels::decibelsToGain (juce::jlimit (-4.4f, 1.1f, -dev * 0.55f)));
            }
            const float dev = dist - neutralDist;
            // Direct level: -0.55 dB per knob step away, +0.55 near.
            directGain.setTargetValue (Decibels::decibelsToGain (juce::jlimit (-4.4f, 1.8f, -dev * 0.55f)));
            // Room blend only opens up beyond the default distance.
            roomGain.setTargetValue (dev > 0.0f ? juce::jmin (dev / 7.0f, 1.0f) * 0.38f : 0.0f);
        };
        updateMic (p.micAType, p.micAPos, distA, micAFilters, lastMicA, lastMicDistCoeffA, 2.0f,
                   micDirectGainA, micRoomGainA);
        updateMic (p.micBType, p.micBPos, distB, micBFilters, lastMicB, lastMicDistCoeffB, 3.0f,
                   micDirectGainB, micRoomGainB);
    }

    // Cabinet size (v0.17.6): modelled cabinet-body voicing, morphed
    // smoothly between sizes (~80 ms one-pole, snapped at the ends so
    // 2x12 is reached exactly). Voicings (low shelf / peak / high
    // shelf, dB):
    //   1x12: tighter, leaner lows, focused mids, a touch more top
    //   2x12: all zero - bypassed in processBlock, v0.17.5 exactly
    //   4x12: low resonance + weight, slightly darker top
    {
        const float target = juce::jlimit (0.0f, 2.0f, p.cabSize->load());
        const float blockSec = (float) juce::jmax (1, numSamples) / (float) juce::jmax (8000.0, sampleRate);
        const float coef = 1.0f - std::exp (-blockSec / 0.080f);
        cabSizeMorph += coef * (target - cabSizeMorph);
        if (std::abs (target - cabSizeMorph) < 0.001f)
            cabSizeMorph = target;
        if (changed (cabSizeMorph, lastCabSizeCoeff))
        {
            static constexpr float lowDb[3]  = { -3.2f, 0.0f,  2.4f };
            static constexpr float peakDb[3] = {  1.3f, 0.0f,  2.0f };
            static constexpr float highDb[3] = {  0.9f, 0.0f, -2.1f };
            static constexpr float peakHz[3] = { 650.0f, 300.0f, 105.0f };
            const int i0 = juce::jlimit (0, 1, (int) cabSizeMorph);
            const float fr = juce::jlimit (0.0f, 1.0f, cabSizeMorph - (float) i0);
            auto lerpDb = [&] (const float* v) { return v[i0] + fr * (v[i0 + 1] - v[i0]); };
            const float pkHz = std::exp (std::log (peakHz[i0])
                                         + fr * (std::log (peakHz[i0 + 1]) - std::log (peakHz[i0])));
            *cabSizeFilters[0].state = *Coeffs::makeLowShelf  (sampleRate, 110.0f, 0.7f,
                Decibels::decibelsToGain (lerpDb (lowDb)));
            *cabSizeFilters[1].state = *Coeffs::makePeakFilter (sampleRate, pkHz, i0 == 0 ? 0.8f : 1.0f,
                Decibels::decibelsToGain (lerpDb (peakDb)));
            *cabSizeFilters[2].state = *Coeffs::makeHighShelf (sampleRate, 5000.0f, 0.7f,
                Decibels::decibelsToGain (lerpDb (highDb)));
        }
    }

    // Chorus pedal
    chorusAmt = p.chorus->load() / 10.0f;
    chorusFx.setParams (0.2f + p.chorusRate->load() * 0.3f, juce::jlimit (0.0f, 1.0f, p.chorusDepth->load() / 10.0f), chorusAmt * 0.6f);

    // Delay pedal
    delayMix = p.dmix->load() / 10.0f;
    delayFeedback = p.dfb->load() * 0.085f;
    delayTimeSmooth.setTargetValue ((float) (p.dtime->load() * 0.001 * sampleRate));

    // Reverb pedal
    reverbAmt = p.reverb->load() / 10.0f;
    juce::dsp::Reverb::Parameters rp;
    rp.roomSize = juce::jlimit (0.0f, 0.95f, 0.2f + p.rsize->load() * 0.075f);
    rp.damping  = juce::jlimit (0.0f, 1.0f, p.rdamp->load() / 10.0f);
    rp.wetLevel = reverbAmt * 0.33f;
    rp.dryLevel = 1.0f - reverbAmt * 0.12f;
    rp.width    = 1.0f;
    rp.freezeMode = 0.0f;
    reverbFx.setParameters (rp);
}

//==============================================================================
void TLMAmpAudioProcessor::captureTuner (const juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const float* l = buffer.getReadPointer (0);
    const float* r = buffer.getNumChannels() > 1 ? buffer.getReadPointer (1) : nullptr;

    int w = tunerWrite.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        const float v = r != nullptr ? 0.7071f * (l[i] + r[i]) : l[i];
        tunerBuf[(size_t) w].store (v, std::memory_order_relaxed);
        w = (w + 1) & (tunerBufSize - 1);
    }
    tunerWrite.store (w, std::memory_order_release);
}

void TLMAmpAudioProcessor::copyTunerSamples (float* dest, int n) const
{
    n = juce::jmin (n, tunerBufSize);
    const int w = tunerWrite.load (std::memory_order_acquire);
    for (int i = 0; i < n; ++i)
        dest[i] = tunerBuf[(size_t) ((w - n + i + tunerBufSize) & (tunerBufSize - 1))].load (std::memory_order_relaxed);
}

void TLMAmpAudioProcessor::processGate (float* x, int numSamples)
{
    for (int i = 0; i < numSamples; ++i)
    {
        const float a = std::abs (x[i]);
        gateEnv = a > gateEnv ? a : gateEnv * gateEnvDecay;          // fast-attack peak follower

        if (gateEnv > gateOpenThr)
        {
            gateOpen = true;
            gateHold = gateHoldSamples;
        }
        else if (gateEnv < gateCloseThr)
        {
            if (gateHold > 0) --gateHold;
            else              gateOpen = false;
        }

        const float target = gateOpen ? 1.0f : gateFloor;
        gateGain += (target - gateGain) * (target > gateGain ? gateAtkCoef : gateRelCoef);
        x[i] *= gateGain;
    }
}

//==============================================================================
void TLMAmpAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    if (numCh == 0 || numSamples == 0)
        return;

    // v0.17 MIDI Learn: apply mapped CCs; if a learn target is armed, the
    // next CC binds to it (persisted via the state property on save).
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (! msg.isController())
            continue;
        const int cc = msg.getControllerNumber();
        const float norm = msg.getControllerValue() / 127.0f;
        juce::String paramId;
        {
            const juce::SpinLock::ScopedTryLockType sl (midiLock);
            if (sl.isLocked())
            {
                if (midiLearnTarget.isNotEmpty())
                {
                    for (auto& m : midiCcMap)
                        if (m == midiLearnTarget)
                            m.clear();
                    midiCcMap[(size_t) cc] = midiLearnTarget;
                    paramId = midiLearnTarget;
                    midiLearnTarget.clear();
                    apvts.state.setProperty ("midiLearnDirty", true, nullptr);
                }
                else
                {
                    paramId = midiCcMap[(size_t) cc];
                }
            }
        }
        if (paramId.isNotEmpty())
            if (auto* prm = apvts.getParameter (paramId))
                prm->setValueNotifyingHost (norm);
    }

    // v0.17: input meter + standalone DI recorder tap the raw input,
    // before the tuner mute / power bypass / mono sum.
    // v0.17.15: IN meter and calibration peak both read AFTER the
    // corner INPUT trim (what the amp actually receives); the DI
    // recorder below still taps the raw interface signal. At the
    // default 0 dB trim this is exactly as before.
    float loudInputPeak = 0.0f;   // v0.17.10 loudness playing gate
    {
        const float rawPeak = buffer.getMagnitude (0, numSamples);
        loudInputPeak = rawPeak;
        const float postTrimPeak = rawPeak * juce::Decibels::decibelsToGain (
            p.pluginInput->load() + inputCalibDb.load());
        float prevPeak = calibPeakLinear.load (std::memory_order_relaxed);
        while (postTrimPeak > prevPeak
               && ! calibPeakLinear.compare_exchange_weak (prevPeak, postTrimPeak,
                                                           std::memory_order_relaxed)) {}
        inLevel.store (postTrimPeak);
    }
    if (diRecording.load() && diWriter != nullptr)
    {
        const float* chans[2] = { buffer.getReadPointer (0),
                                  numCh > 1 ? buffer.getReadPointer (1) : buffer.getReadPointer (0) };
        diWriter->write (chans, numSamples);
    }

    // v0.17.15: corner INPUT trim applied here, at the very start,
    // so the tuner tap, gate, pedals, head and NAM all see the
    // trimmed interface level. Smoothed (no zipper), unity at 0 dB.
    // (DI recorder above deliberately tapped the raw signal.)
    calibGainSmooth.setTargetValue (juce::Decibels::decibelsToGain (
        p.pluginInput->load() + inputCalibDb.load()));
    if (calibGainSmooth.isSmoothing()
        || std::abs (calibGainSmooth.getCurrentValue() - 1.0f) > 1.0e-7f)
    {
        for (int ch = 0; ch < numCh; ++ch)
        {
            float* d = buffer.getWritePointer (ch);
            juce::SmoothedValue<float> sm = calibGainSmooth;
            for (int i = 0; i < numSamples; ++i)
                d[i] *= sm.getNextValue();
        }
        calibGainSmooth.skip (numSamples);
    }
    else
        calibGainSmooth.skip (numSamples);

    if (tunerOn.load())                       // tuner: tap after corner INPUT
    {
        captureTuner (buffer);
        // v0.17.9: mute only while the card is open with speaker + live
        // both off (editor drives tunerMuted); Live Tuner / speaker on
        // lets the sound pass while tuning.
        if (tunerMuted.load())
        {
            buffer.clear();
            outLevel.store (0.0f);
            return;
        }
    }

    if (p.power->load() < 0.5f)               // amp off: bypass head/FX, corner trims still apply
    {
        pluginOutputGain.setGainDecibels (p.pluginOutput->load());
        juce::dsp::AudioBlock<float> outBlock (buffer);
        juce::dsp::ProcessContextReplacing<float> octx (outBlock);
        pluginOutputGain.process (octx);
        outLevel.store (buffer.getMagnitude (0, numSamples));
        return;
    }

    updateParameters (numSamples);
    if (nam.getLatencySamples() != lastNamLatency)
        updateLatency();   // v0.17.10: model loaded/cleared since last block

    // The guitar is a mono source: everything up to the effects runs on ONE channel (half the CPU).
    // Both channels summed at -3 dB, so a guitar plugged into input 1 only still comes out centred.
    float* mono = buffer.getWritePointer (0);
    if (numCh > 1)
    {
        const float* r = buffer.getReadPointer (1);
        for (int i = 0; i < numSamples; ++i)
            mono[i] = 0.7071f * (mono[i] + r[i]);
    }

    juce::dsp::AudioBlock<float> monoBlock (buffer.getArrayOfWritePointers(), 1, (size_t) numSamples);
    juce::dsp::ProcessContextReplacing<float> mctx (monoBlock);

    // 1) Head INPUT LVL gain, then noise gate (corner INPUT trim
    // was already applied at the top of processBlock, v0.17.15)
    inputGain.process (mctx);

    if (p.gateOn->load() > 0.5f)
        processGate (mono, numSamples);
    else
    {
        gateGain = 1.0f; gateOpen = true; gateEnv = 0.0f;
    }

    // 1.5) v0.17.10 AUTOWAH (mono, before drive/amp like a real wah)
    if (p.wahOn->load() > 0.5f)
    {
        wahFx.setParams (p.wahSens->load() / 10.0f, p.wahRange->load() / 10.0f,
                         p.wahMix->load() / 10.0f);
        wahFx.process (mono, numSamples);
        sanitizeBlock (mono, numSamples, 8.0f);
    }

    // 2) Drive pedal (tube-screamer style: bass stays clean, upper band is
    // clipped; v0.17: Signalsmith 2x FIR oversampling + ADAA waveshaper)
    if (p.driveOn->load() > 0.5f && numSamples <= driveScratch.getNumSamples())
    {
        driveScratch.copyFrom (0, 0, buffer, 0, 0, numSamples);

        juce::dsp::AudioBlock<float> sb (driveScratch.getArrayOfWritePointers(), 1, (size_t) numSamples);
        juce::dsp::ProcessContextReplacing<float> sctx (sb);
        driveHP.process (sctx);

        float* d = driveOS.up (driveScratch.getWritePointer (0), numSamples);
        for (int i = 0; i < numSamples * 2; ++i)
        {
            const float k = driveKSmooth.getNextValue();
            d[i] = adaaDrive.process (d[i] * k) * (0.75f / std::sqrt (k));
        }
        driveOS.down (driveScratch.getWritePointer (0), numSamples);

        const float* c = driveScratch.getReadPointer (0);
        for (int i = 0; i < numSamples; ++i)
            mono[i] = c[i] + 0.35f * mono[i];     // keep some unclipped low end

        driveLP.process (mctx);
        driveLevelGain.process (mctx);
    }
    else
    {
        driveKSmooth.skip (numSamples * 2);
    }

    // 3) Compressor pedal (optical-style). v0.13: the gain reduction is
    // measured around the compressor (peak in vs peak out) and published
    // for the pedal's LED meter row. v0.14: the INPUT level at the
    // compressor is published too - Sam wants the comp pedal's main LED
    // row to show the input signal.
    {
        auto peakOf = [] (juce::dsp::AudioBlock<float>& b)
        {
            const float* d = b.getChannelPointer (0);
            float peak = 0.0f;
            for (size_t i = 0; i < b.getNumSamples(); ++i)
                peak = juce::jmax (peak, std::abs (d[i]));
            return peak;
        };
        const float inPeak = peakOf (monoBlock);
        const float inDb = juce::Decibels::gainToDecibels (inPeak, -60.0f);
        compInSmoothDb = juce::jmax (inDb, compInSmoothDb - 0.3f);
        compInDb.store (compInSmoothDb);

        if (p.compOn->load() > 0.5f && compAmt > 0.001f)
        {
        compressor.process (mctx);
        compMakeup.process (mctx);
        const float outPeak = peakOf (monoBlock);
        float gr = 0.0f;
        if (inPeak > 1.0e-5f && outPeak > 1.0e-5f)
            gr = juce::jmax (0.0f, juce::Decibels::gainToDecibels (inPeak) - juce::Decibels::gainToDecibels (outPeak));
        compGrSmooth = juce::jmax (gr, compGrSmooth * 0.92f);
        compGrDb.store (compGrSmooth);
        }
        else
        {
            compGrSmooth *= 0.92f;
            compGrDb.store (compGrSmooth);
        }
    }

    // 3.5) v0.17.10 VELVET DRIVE transparent boost (mono, pushes the
    // amp head / capture like a boost pedal in front of the amp)
    if (p.velvetOn->load() > 0.5f)
    {
        velvetFx.process (mono, numSamples, p.velvetGain->load() / 10.0f,
                          p.velvetTone->load() / 10.0f, p.velvetLevel->load() / 10.0f);
        sanitizeBlock (mono, numSamples, 8.0f);
    }

    // 4) Amp head: NAM model if one is loaded, else RTNeural capture(s)
    // if loaded (v0.17, A/B blend), otherwise the built-in preamp.
    const bool useNam = nam.isLoaded();
    const bool useRtn = ! useNam && (rtnA.isLoaded() || rtnB.isLoaded());
    if (useNam)
    {
        namInGain.process (mctx);
        nam.process (mono, numSamples);
    }
    else if (useRtn)
    {
        namInGain.process (mctx);
        const float param01 = juce::jlimit (0.0f, 1.0f, p.gain->load() / 10.0f);
        const bool aOn = rtnA.isLoaded(), bOn = rtnB.isLoaded();
        if (aOn && bOn && numSamples <= rtnScratch.getNumSamples())
        {
            rtnScratch.copyFrom (0, 0, buffer, 0, 0, numSamples);
            rtnA.process (mono, numSamples, param01);
            rtnB.process (rtnScratch.getWritePointer (0), numSamples, param01);
            const float blend = juce::jlimit (0.0f, 1.0f, p.rtnBlend->load() / 10.0f);
            const float* b = rtnScratch.getReadPointer (0);
            for (int i = 0; i < numSamples; ++i)
                mono[i] = mono[i] * (1.0f - blend) + b[i] * blend;
        }
        else if (aOn)
        {
            rtnA.process (mono, numSamples, param01);
        }
        else
        {
            rtnB.process (mono, numSamples, param01);
        }
    }
    else
    {
        inputHP.process (mctx);
        if (crimsonNewActive)
            crimsonHP.process (mctx);   // v0.17.5: second HP = steeper pre-distortion low cut (tight palm mutes)

        float* d = ampOS.up (mono, numSamples);   // v0.17: Signalsmith 4x FIR cascade
        const float w2 = 0.85f + 0.60f * ampStage2;          // stage 2 weight (stage2 keeps its v0.3 meaning)
        const bool  useBlend = blendActive;                  // Warm Blend: parallel clean path (see loop tail)
        const float blend = blendMix;

        for (int i = 0; i < numSamples * 4; ++i)
        {
            if (crimsonNewActive)
            {
                // ---- v0.17.5 Crimson Gain re-voice (own DSP) ----
                // Design (research report 2026-12-22): the old head was
                // three similar soft tanh stages - smooth but fuzzy.
                // Real high-gain preamps differ in stage design:
                //   * gain redistributed: stage 1 gentler, stages 2-3
                //     do the work (less front-end mush);
                //   * interstage treble peaker into stage 2 (bite that
                //     the later LP then tames - aggression, not fizz);
                //   * stage 2 is a COLD CLIPPER: strongly asymmetric
                //     ADAA tanh (bias 0.85) - one side clips hard and
                //     early, the other stays open. That asymmetry is
                //     the tight, aggressive core; the DC it creates is
                //     stripped by the 190 Hz interstage HP after it;
                //   * tighter interstage HPs (150/190 Hz, set in
                //     updateParameters) + steeper input HP keep palm
                //     mutes tight; lows come back AFTER distortion via
                //     the depth peak, not before it;
                //   * sag ~0 (stiff supply) for immediate attack.
                // The exact v0.17.4 loop is preserved verbatim in the
                // else-branch below (legacy switch / other heads).
                const float k = ampDriveSmooth.getNextValue();
                const float g = std::cbrt (k);
                const float makeup = 0.9f / std::pow (k + 1e-4f, 0.60f);

                // stage 1: gentler, mild asymmetry
                adaaStage1.setBias (0.12f);
                float y = adaaStage1.process (d[i] * g * 0.72f);

                // sag follower still runs (ampSag is 0.04 here) so the
                // state stays warm if the user flips heads/legacy.
                const float level = std::abs (y);
                sagEnv += (level > sagEnv ? sagAttackCoef : sagReleaseCoef) * (level - sagEnv);
                const float sagAmt = ampSag * juce::jmin (sagEnv, 1.0f);
                const float gSag = g * (1.0f - 0.35f * sagAmt);

                // between stage 1 and 2: HP 150 Hz, LP 8 kHz, then peaker
                stage12HpState += stage12HpCoef * (y - stage12HpState);
                y -= stage12HpState;
                stage12LpState += stage12LpCoef * (y - stage12LpState);
                y = stage12LpState;
                crimPeakLpState += crimPeakLpCoef * (y - crimPeakLpState);
                y += 0.55f * (y - crimPeakLpState);   // treble peaker (~+3.8 dB shelf above ~1.4 kHz into the clipper)

                // stage 2: cold clipper. Bias 0.85 makes the positive
                // side saturate at 1-tanh(0.85) ~= 0.31 while the
                // negative side swings to ~= -1.69; the 0.82 scale
                // keeps the following stage's drive in range.
                adaaStage2.setBias (0.85f);
                y = adaaStage2.process (y * gSag * w2 * 1.30f) * 0.82f;

                // between stage 2 and 3: HP 190 Hz (strips cold-clipper
                // DC + tightens), LP 7 kHz
                stage23HpState += stage23HpCoef * (y - stage23HpState);
                y -= stage23HpState;
                stage23LpState += stage23LpCoef * (y - stage23LpState);
                y = stage23LpState;

                // stage 3: firmer than the old power-amp stage
                adaaStage3.setBias (0.06f);
                y = adaaStage3.process (0.85f * gSag * y);

                d[i] = y * makeup;
                continue;
            }
            // ---- v0.17.4 loop, verbatim (Clean/Warm/legacy Crimson) ----
            const float k = ampDriveSmooth.getNextValue();
            const float g = std::cbrt (k);                    // total drive split geometrically over 3 stages
            const float makeup = 0.9f / std::pow (k + 1e-4f, 0.60f);   // v0.12: gentler than sqrt, so drive outgrows loudness

            // stage 1: asymmetric tanh (even harmonics, warmth), ADAA in v0.17
            adaaStage1.setBias (driveBias);
            float y = adaaStage1.process (d[i] * g);

            // power-supply sag: level follower after stage 1 (8 ms attack / 180 ms release)
            const float level = std::abs (y);
            sagEnv += (level > sagEnv ? sagAttackCoef : sagReleaseCoef) * (level - sagEnv);
            const float sagAmt = ampSag * juce::jmin (sagEnv, 1.0f);
            const float gSag = g * (1.0f - 0.35f * sagAmt);   // harder playing -> up to 35% less drive in stages 2-3

            // between stage 1 and 2: high-pass 80 Hz, low-pass 8 kHz
            stage12HpState += stage12HpCoef * (y - stage12HpState);
            y -= stage12HpState;
            stage12LpState += stage12LpCoef * (y - stage12LpState);
            y = stage12LpState;

            // stage 2 (with a small dynamic bias shift under sag), ADAA
            adaaStage2.setBias (driveBias * sagAmt * 0.6f);
            y = adaaStage2.process (y * gSag * w2) + std::tanh (driveBias * sagAmt * 0.6f);

            // between stage 2 and 3: high-pass 130 Hz, low-pass 7 kHz (also strips the DC left by the bias shift)
            stage23HpState += stage23HpCoef * (y - stage23HpState);
            y -= stage23HpState;
            stage23LpState += stage23LpCoef * (y - stage23LpState);
            y = stage23LpState;

            // stage 3: gentler power-amp style, ADAA
            y = adaaStage3.process (0.7f * gSag * y);

            float outSample = y * makeup;

            if (useBlend)
            {
                // Warm Blend: a clean path runs in parallel with the driven path
                // above and the two are mixed here. `blend` is the driven share,
                // derived from the Gain knob in updateParameters():
                //     blend = 0.25 + 0.65 x (gain / 10)
                // Low gain is mostly clean, high gain is mostly drive, and at
                // least 10% clean always survives for pick articulation. The
                // clean path is the untouched oversampled input (d[i] still
                // holds it) at the same 0.9 reference level the driven path
                // has at unity drive, so the two paths sum evenly. The sag
                // follower in the driven path still gives the blend its
                // sustain/compression feel.
                const float clean = d[i] * 0.9f;
                outSample = clean * (1.0f - blend) + outSample * blend;
            }

            d[i] = outSample;
        }
        ampOS.down (mono, numSamples);
    }

    // Guard the amp/NAM/RTN output before it can poison filter or
    // feedback state downstream (identity at normal levels).
    sanitizeBlock (mono, numSamples, 16.0f);

    // 5) Tone stack (+ cab-style filter for the built-in amp only; NAM/RTN
    // captures bring their own cab voicing). v0.17: WDF passive stack.
    dcBlock.process (mctx);
    for (int i = 0; i < numSamples; ++i)
        mono[i] = toneStack.processSample (mono[i]) * tlm17::ToneStack::makeupGain;
    if (crimsonNewActive && ! useNam && ! useRtn)
        crimsonDepth.process (mctx);   // v0.17.5: fixed depth/resonance peak - lows return AFTER distortion
    presenceShelf.process (mctx);
    if (p.tubeAmt->load() > 0.05f)   // v0.17 Airwindows Tube stage (bypassed at 0)
        for (int i = 0; i < numSamples; ++i)
            mono[i] = airTube.processSample (mono[i]);
    if (p.bright->load() > 0.5f)   // v0.16.2: bright switch - skipped entirely while off
        brightShelf.process (mctx);
    // v0.17.10 power-amp sag/bias/speaker-load (own DSP, built-in
    // heads only - captures already contain their power amp).
    // Per-head scaling keeps Clean Glass cleanest and Crimson stiff;
    // SAG knob 0 bypasses entirely = exact v0.17.9 (A/B recoverable).
    if (! useNam && ! useRtn && p.sagAmt->load() > 0.01f)
    {
        static constexpr float headScale[3] = { 0.55f, 1.0f, 0.35f };
        const int v = juce::jlimit (0, TLMParams::numAmpModels - 1, (int) p.voice->load());
        powerStage.process (mono, numSamples,
                            (p.sagAmt->load() / 10.0f) * headScale[v]);
        sanitizeBlock (mono, numSamples, 16.0f);
    }
    if (! useNam && ! useRtn && ! irLoaded.load())   // a loaded IR replaces the built-in cab voicing
    {
        cabHP.process (mctx);
        cabBody.process (mctx);
        cabNotch.process (mctx);
        cabPres.process (mctx);
        cabLP.process (mctx);
        cabLP2.process (mctx);
    }

    // 6) Effects. Stereo: effects create the width. Mono: one channel all the way, copied to both outputs.
    const bool stereoOut = p.stereo->load() > 0.5f && numCh > 1;
    if (stereoOut)
        buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);

    float* left = buffer.getWritePointer (0);
    float* right = stereoOut ? buffer.getWritePointer (1) : nullptr;

    juce::dsp::AudioBlock<float> fxBlock (buffer.getArrayOfWritePointers(), stereoOut ? 2u : 1u, (size_t) numSamples);
    juce::dsp::ProcessContextReplacing<float> fctx (fxBlock);

    // Cab IR: runs on the (duplicated) stereo amp signal, before chorus/delay/reverb,
    // on both the built-in and the NAM path. In mono mode only channel 0 is processed
    // here; it is copied to the other outputs at the end as before.
    if (irLoaded.load())
        cabConv.process (left, right, numSamples);   // v0.17 FFTConvolver

    // 6.2) Cab mics (v0.13, CAB view + v0.17.5 distance detail):
    // each mic re-voices the cab signal through its own EQ chain
    // (see updateParameters), the two are blended by their LEVEL
    // knobs, and the room send adds a small-room ambience. With
    // both levels at 0 and no room, the section passes the cab
    // signal through untouched. At the default distances (A=2, B=3)
    // the v0.17.5 terms are exactly neutral - bit-identical to
    // v0.17.4 (see updateParameters).
    {
        auto micGain = [] (float knob) { const float n = knob / 10.0f; return std::pow (n, 1.5f) * 1.15f; };
        const float gA = micGain (p.micALevel->load());
        const float gB = micGain (p.micBLevel->load());
        const float room = p.roomSend->load() / 10.0f;

        // Advance the distance gain smoothers every block (even when
        // the mics are down) and ramp linearly across the block -
        // SmoothedValue steps are linear, so start/end + lerp is the
        // same trajectory with no per-channel double-stepping.
        auto trajectory = [numSamples] (juce::SmoothedValue<float>& sm, float& start, float& end)
        {
            start = sm.getCurrentValue();
            if (numSamples > 1)
                sm.skip (numSamples - 1);
            end = sm.getNextValue();
        };
        float dA0, dA1, dB0, dB1, rA0, rA1, rB0, rB1;
        trajectory (micDirectGainA, dA0, dA1);
        trajectory (micDirectGainB, dB0, dB1);
        trajectory (micRoomGainA,   rA0, rA1);
        trajectory (micRoomGainB,   rB0, rB1);
        auto rampAt = [numSamples] (float a, float b, int i)
        { return numSamples > 1 ? a + (b - a) * ((float) i / (float) (numSamples - 1)) : b; };

        const bool distRoomActive = (gA > 0.001f && (rA0 > 0.0005f || rA1 > 0.0005f))
                                 || (gB > 0.001f && (rB0 > 0.0005f || rB1 > 0.0005f));

        if (gA > 0.001f || gB > 0.001f || room > 0.001f || distRoomTailSamples > 0)
        {
            const int nCh = stereoOut ? juce::jmin (2, numCh) : 1;
            const bool useB = gB > 0.001f && numSamples <= micScratchB.getNumSamples();
            const bool useRoomScratch = (distRoomActive || distRoomTailSamples > 0)
                                     && numSamples <= micRoomScratch.getNumSamples();
            if (useRoomScratch)
                for (int ch = 0; ch < nCh; ++ch)
                    micRoomScratch.clear (ch, 0, numSamples);

            // Distance shelves (filters 4/5) run only away from the
            // default distance; at default they are bypassed so the
            // chain is bit-identical to v0.17.4.
            const int nFiltA = std::abs (micDistSmoothA - 2.0f) > 0.002f ? 6 : 4;
            const int nFiltB = std::abs (micDistSmoothB - 3.0f) > 0.002f ? 6 : 4;

            if (useB)
            {
                for (int ch = 0; ch < nCh; ++ch)
                    micScratchB.copyFrom (ch, 0, buffer, ch, 0, numSamples);
                juce::dsp::AudioBlock<float> bBlock (micScratchB.getArrayOfWritePointers(), (size_t) nCh, (size_t) numSamples);
                juce::dsp::ProcessContextReplacing<float> bctx (bBlock);
                for (int f = 0; f < nFiltB; ++f)
                    micBFilters[f].process (bctx);
                if (useRoomScratch && (rB0 > 0.0005f || rB1 > 0.0005f))
                    for (int ch = 0; ch < nCh; ++ch)
                    {
                        const float* b = micScratchB.getReadPointer (ch);
                        float* rs = micRoomScratch.getWritePointer (ch);
                        for (int i = 0; i < numSamples; ++i)
                            rs[i] += b[i] * gB * rampAt (rB0, rB1, i);
                    }
            }

            if (gA > 0.001f)
            {
                for (int f = 0; f < nFiltA; ++f)
                    micAFilters[f].process (fctx);
                if (useRoomScratch && (rA0 > 0.0005f || rA1 > 0.0005f))
                    for (int ch = 0; ch < nCh; ++ch)
                    {
                        const float* d = buffer.getReadPointer (ch);
                        float* rs = micRoomScratch.getWritePointer (ch);
                        for (int i = 0; i < numSamples; ++i)
                            rs[i] += d[i] * gA * rampAt (rA0, rA1, i);
                    }
                for (int ch = 0; ch < nCh; ++ch)
                {
                    float* d = buffer.getWritePointer (ch);
                    const float* b = micScratchB.getReadPointer (ch);
                    if (useB)
                        for (int i = 0; i < numSamples; ++i)
                            d[i] = d[i] * gA * rampAt (dA0, dA1, i) + b[i] * gB * rampAt (dB0, dB1, i);
                    else
                        for (int i = 0; i < numSamples; ++i)
                            d[i] *= gA * rampAt (dA0, dA1, i);
                }
            }
            else if (useB)
            {
                for (int ch = 0; ch < nCh; ++ch)
                {
                    float* d = buffer.getWritePointer (ch);
                    const float* b = micScratchB.getReadPointer (ch);
                    for (int i = 0; i < numSamples; ++i)
                        d[i] = b[i] * gB * rampAt (dB0, dB1, i);
                }
            }

            if (useRoomScratch)
            {
                if (distRoomActive)
                    distRoomTailSamples = (int) (sampleRate * 1.5);
                juce::dsp::Reverb::Parameters rp;
                rp.roomSize = 0.38f;
                rp.damping = 0.72f;
                rp.wetLevel = 0.9f;    // send level already applied per mic above
                rp.dryLevel = 0.0f;    // wet only; direct path stays in the buffer
                rp.width = 1.0f;
                rp.freezeMode = 0.0f;
                distRoomFx.setParameters (rp);
                juce::dsp::AudioBlock<float> rBlock (micRoomScratch.getArrayOfWritePointers(), (size_t) nCh, (size_t) numSamples);
                juce::dsp::ProcessContextReplacing<float> rctx (rBlock);
                distRoomLP.process (rctx);   // room reflections arrive darker than the direct cab
                distRoomFx.process (rctx);
                for (int ch = 0; ch < nCh; ++ch)
                    buffer.addFrom (ch, 0, micRoomScratch, ch, 0, numSamples);
                distRoomTailSamples = juce::jmax (0, distRoomTailSamples - numSamples);
            }

            if (room > 0.001f)
            {
                juce::dsp::Reverb::Parameters rp;
                rp.roomSize = 0.32f;
                rp.damping = 0.55f;
                rp.wetLevel = room * 0.55f;
                rp.dryLevel = 1.0f;          // send-style: dry stays, room is added
                rp.width = 1.0f;
                rp.freezeMode = 0.0f;
                roomFx.setParameters (rp);
                roomFx.process (fctx);
            }
        }
    }

    // 6.25) Cabinet size voicing (v0.17.6): the cabinet body itself,
    // after the mics/room so it shapes whatever the mics picked up
    // (and the Factory High Gain capture too). The filters always run
    // on a scratch copy to keep their state warm; the wet amount is
    // |morph - 1|, so at 2x12 (morph exactly 1) the output is the dry
    // signal bit-for-bit - identical to v0.17.5 - and switching sizes
    // crossfades over ~80 ms with no clicks.
    if (numSamples <= cabSizeScratch.getNumSamples())
    {
        const int nCh = stereoOut ? juce::jmin (2, numCh) : 1;
        for (int ch = 0; ch < nCh; ++ch)
            cabSizeScratch.copyFrom (ch, 0, buffer, ch, 0, numSamples);
        juce::dsp::AudioBlock<float> sBlock (cabSizeScratch.getArrayOfWritePointers(),
                                             (size_t) nCh, (size_t) numSamples);
        juce::dsp::ProcessContextReplacing<float> sctx (sBlock);
        for (auto& f : cabSizeFilters)
            f.process (sctx);
        const float wet = juce::jlimit (0.0f, 1.0f, std::abs (cabSizeMorph - 1.0f));
        if (wet > 0.0f)
            for (int ch = 0; ch < nCh; ++ch)
            {
                float* d = buffer.getWritePointer (ch);
                const float* w = cabSizeScratch.getReadPointer (ch);
                for (int i = 0; i < numSamples; ++i)
                    d[i] += wet * (w[i] - d[i]);
            }
    }

    // 6.3) v0.17 amp tremolo + spring reverb. Both default off.
    if (p.tremOn->load() > 0.5f)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = tremFx.nextGain();
            left[i] *= g;
            if (right != nullptr)
                right[i] *= g;
        }
    }
    if (p.springOn->load() > 0.5f && numSamples <= springScratchL.getNumSamples())
    {
        // Airwindows Verbity2 core at D=1 returns wet only (dry gain 0 in
        // the core); mix it send-style by the SPRING MIX knob.
        float* sL = springScratchL.getWritePointer (0);
        float* sR = springScratchR.getWritePointer (0);
        // v0.17.9 crash fix: the Verbity2 Householder network gains
        // the common-mode signal ~3125x into its feedback term
        // fb*regen*(1-|fb*regen|), which flips sign and grows
        // quadratically once |fb*regen| > 1 - i.e. a sustained
        // high-gain lead hotter than ~1.1 at the spring send blew
        // the spring up to Inf/NaN (sound breaks, then the NaN
        // reaches meters/analyser and the standalone dies). The
        // core is designed for nominal <=1.0 input, so soft-limit
        // ONLY the send above 0.7 (asymptote 0.85): identity below
        // 0.7, so normal spring sound is bit-identical.
        auto springSend = [] (float x)
        {
            x = sanitizeSample (x, 16.0f);
            const float a = std::abs (x);
            if (a <= 0.7f)
                return x;
            return std::copysign (0.7f + 0.15f * std::tanh ((a - 0.7f) / 0.15f), x);
        };
        for (int i = 0; i < numSamples; ++i)
        {
            sL[i] = springSend (left[i]);
            sR[i] = springSend (right != nullptr ? right[i] : left[i]);
        }
        springFx.process (sL, sR, sL, sR, numSamples);
        // Belt and braces: if the wet ever comes back non-finite or
        // absurd, reset the core and drop this block's wet instead
        // of letting NaN into delay/reverb feedback downstream.
        {
            bool bad = false;
            for (int i = 0; i < numSamples; ++i)
                if (! std::isfinite (sL[i]) || ! std::isfinite (sR[i])
                    || std::abs (sL[i]) > 8.0f || std::abs (sR[i]) > 8.0f)
                    bad = true;
            if (bad)
            {
                springFx.reset();
                springFx.setParams (0.45f, 0.55f, 0.35f, 1.0f);
                for (int i = 0; i < numSamples; ++i)
                    sL[i] = sR[i] = 0.0f;
            }
        }
        // v0.17.9 wet-path HP/LP (Sam). Each filter is bypassed at its
        // fully-open default, so default spring is bit-identical.
        {
            springHpSmooth.skip (numSamples);
            springLpSmooth.skip (numSamples);
            const float hpHz = std::exp (springHpSmooth.getCurrentValue());
            const float lpHz = std::exp (springLpSmooth.getCurrentValue());
            if (std::abs (hpHz - lastSpringHp) > 0.5f)
            {
                lastSpringHp = hpHz;
                auto c = Coeffs::makeHighPass (sampleRate, hpHz, 0.707f);
                *springHpL.coefficients = *c;
                *springHpR.coefficients = *c;
            }
            if (std::abs (lpHz - lastSpringLp) > 5.0f)
            {
                lastSpringLp = lpHz;
                auto c = Coeffs::makeLowPass (sampleRate, juce::jmin (lpHz, (float) (sampleRate * 0.45)), 0.707f);
                *springLpL.coefficients = *c;
                *springLpR.coefficients = *c;
            }
            if (hpHz > 40.5f)
                for (int i = 0; i < numSamples; ++i)
                {
                    sL[i] = springHpL.processSample (sL[i]);
                    sR[i] = springHpR.processSample (sR[i]);
                }
            if (lpHz < 11950.0f)
                for (int i = 0; i < numSamples; ++i)
                {
                    sL[i] = springLpL.processSample (sL[i]);
                    sR[i] = springLpR.processSample (sR[i]);
                }
        }
        const float mix = (p.springMix->load() / 10.0f) * 0.9f;
        for (int i = 0; i < numSamples; ++i)
        {
            left[i] += sL[i] * mix;
            if (right != nullptr)
                right[i] += sR[i] * mix;
        }
    }
    // 6.35) v0.17.10 HALL + PLATE (send-style wet, like SPRING).
    // Both default off; wet sends are soft-limited like the spring
    // send so a hot high-gain signal cannot blow up either tank.
    if ((p.hallOn->load() > 0.5f || p.plateOn->load() > 0.5f)
        && numSamples <= fxScratchL.getNumSamples())
    {
        auto sendLimit = [] (float x)
        {
            x = sanitizeSample (x, 16.0f);
            const float a = std::abs (x);
            return a <= 0.8f ? x
                 : std::copysign (0.8f + 0.18f * std::tanh ((a - 0.8f) / 0.18f), x);
        };
        float* wL = fxScratchL.getWritePointer (0);
        float* wR = fxScratchR.getWritePointer (0);
        if (p.hallOn->load() > 0.5f)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                wL[i] = sendLimit (left[i]);
                wR[i] = sendLimit (right != nullptr ? right[i] : left[i]);
            }
            hallFx.setSizeDamp (p.hallSize->load() / 10.0f, p.hallDamp->load() / 10.0f);
            hallFx.process (wL, wR, numSamples);
            const float mix = (p.hallMix->load() / 10.0f) * 0.85f;
            for (int i = 0; i < numSamples; ++i)
            {
                left[i] += wL[i] * mix;
                if (right != nullptr) right[i] += wR[i] * mix;
            }
        }
        if (p.plateOn->load() > 0.5f)
        {
            for (int i = 0; i < numSamples; ++i)
                wL[i] = sendLimit (right != nullptr ? 0.5f * (left[i] + right[i]) : left[i]);
            plateFx.size01 = p.plateSize->load() / 10.0f;
            plateFx.damp01 = p.plateDamp->load() / 10.0f;
            plateFx.process (wL, wL, wR, numSamples);   // in-place L is safe: read before write per sample
            const float mix = (p.plateMix->load() / 10.0f) * 0.8f;
            for (int i = 0; i < numSamples; ++i)
            {
                left[i] += wL[i] * mix;
                if (right != nullptr) right[i] += wR[i] * mix;
            }
        }
        sanitizeBlock (left, numSamples, 32.0f);
        if (right != nullptr) sanitizeBlock (right, numSamples, 32.0f);
    }
    // Chorus
    if (p.chorusOn->load() > 0.5f && chorusAmt > 0.001f)
        chorusFx.process (left, right, numSamples);

    // Keep NaN out of the delay/reverb feedback states (identity
    // for finite in-range samples).
    sanitizeBlock (left, numSamples, 32.0f);
    if (right != nullptr)
        sanitizeBlock (right, numSamples, 32.0f);

    // Delay (mono: single line. stereo: left = T, right = 3/4 T with a little cross-feed)
    if (p.delayOn->load() > 0.5f && delayMix > 0.001f)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float dTime = delayTimeSmooth.getNextValue();
            const float in = left[i];

            if (right == nullptr)
            {
                const float delayed = delay.popSample (0, dTime, true);
                delayFbState[0] += 0.35f * (delayed - delayFbState[0]);   // darker repeats
                delay.pushSample (0, in + delayFbState[0] * delayFeedback);
                left[i] = in + delayed * delayMix * 0.8f;
            }
            else
            {
                const float dL = delay.popSample (0, dTime, true);
                const float dR = delay.popSample (1, dTime * 0.75f, true);
                delayFbState[0] += 0.35f * (dL - delayFbState[0]);
                delayFbState[1] += 0.35f * (dR - delayFbState[1]);
                delay.pushSample (0, in + (0.75f * delayFbState[0] + 0.25f * delayFbState[1]) * delayFeedback);
                delay.pushSample (1, in + (0.75f * delayFbState[1] + 0.25f * delayFbState[0]) * delayFeedback);
                left[i]  = in + dL * delayMix * 0.8f;
                right[i] = in + dR * delayMix * 0.8f;
            }
        }
    }
    else
    {
        delayTimeSmooth.skip (numSamples);
    }

    // Reverb
    if (p.reverbOn->load() > 0.5f && reverbAmt > 0.001f)
        reverbFx.process (fctx);

    // 6.5) Parametric EQ v2 (v0.17.2, EQ view PARAMETRIC unit): 8 dynamic
    // bands replacing the v0.13 four-band unit + master HP/LP (old states
    // are mapped onto it by migrateLegacyEq). Default OFF = bit-identical
    // for older presets. The display analysers tap mono mix pre/post.
    {
        const int tapN = juce::jmin (numSamples, eqMonoScratch.getNumSamples());
        float* tap = eqMonoScratch.getWritePointer (0);
        for (int i = 0; i < tapN; ++i)
            tap[i] = right != nullptr ? 0.5f * (left[i] + right[i]) : left[i];
        eqAnalyserPre.push (tap, tapN);

        if (p.eq2On->load() > 0.5f)
        {
            if (right != nullptr)
            {
                eq2.process (left, right, numSamples);
            }
            else if (numSamples <= monoScratchR.getNumSamples())
            {
                float* rScratch = monoScratchR.getWritePointer (0);
                juce::FloatVectorOperations::copy (rScratch, left, numSamples);
                eq2.process (left, rScratch, numSamples);
            }
            for (int b = 0; b < 8; ++b)
                eqDynGainDb[(size_t) b].store (eq2.getBandDynGainDb (b));
        }

        for (int i = 0; i < tapN; ++i)
            tap[i] = right != nullptr ? 0.5f * (left[i] + right[i]) : left[i];
        eqAnalyserPost.push (tap, tapN);
    }

    // 6.6) Pultec-style program EQ (EQ view PROGRAM unit). Runs after the
    // parametric - precise correction before program colour. Both units
    // have their own ON switch and can run together, as before.

    if (p.pultOn->load() > 0.5f)
    {
        pultLowBoostF.process (fctx);
        pultLowAttenF.process (fctx);
        pultLowDipF.process (fctx);
        pultHighBoostF.process (fctx);
        pultHighAttenF.process (fctx);

        // the program EQ's tube stage: a whisper of even-order warmth
        // (v0.17.2: gentler drive than v0.13)
        const float bias = 0.015f, biasComp = std::tanh (bias);
        for (int ch = 0; ch < (stereoOut ? juce::jmin (2, numCh) : 1); ++ch)
        {
            float* d = buffer.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
                d[i] = (std::tanh (d[i] * 1.08f + bias) - biasComp) * 0.97f;
        }
    }

    // 6.7) FXS section: DOUBLER after the EQ, before warmth/output
    // (ENV FILTER + OCTAVER removed in v0.17.9, Sam; their parameters
    // stay hidden for old preset/project compatibility).
    if (p.doublerOn->load() > 0.5f)
    {
        if (right != nullptr)
        {
            doublerFx.process (left, right, numSamples);
        }
        else if (numSamples <= monoScratchR.getNumSamples())
        {
            float* rScratch = monoScratchR.getWritePointer (0);
            for (int i = 0; i < numSamples; ++i)
                rScratch[i] = left[i];
            doublerFx.process (left, rScratch, numSamples);
            for (int i = 0; i < numSamples; ++i)
                left[i] = 0.5f * (left[i] + rScratch[i]);
        }
    }

    // 6.75) v0.17.10 PHASER / FLANGER / PITCH (FXS, after doubler).
    // Fixed musical order: pitch -> phaser -> flanger. All default off.
    if (p.pitchOn->load() > 0.5f)
    {
        pitchFx.setSemitones (std::round (p.pitchSemi->load()));
        pitchFx.process (left, right, numSamples,
                         p.pitchMix->load() / 10.0f, p.pitchTone->load() / 10.0f);
    }
    if (p.phaserOn->load() > 0.5f)
    {
        phaserFx.setParams (p.phaserRate->load() / 10.0f, p.phaserDepth->load() / 10.0f,
                            p.phaserFb->load() / 10.0f);
        phaserFx.process (left, right, numSamples, 0.75f);
    }
    if (p.flangerOn->load() > 0.5f)
    {
        flangerFx.setParams (p.flangerRate->load() / 10.0f, p.flangerDepth->load() / 10.0f,
                             p.flangerFb->load() / 10.0f);
        flangerFx.process (left, right, numSamples, 0.7f);
    }
    sanitizeBlock (left, numSamples, 32.0f);
    if (right != nullptr) sanitizeBlock (right, numSamples, 32.0f);

    // v0.17 Airwindows warmth on the stereo bus (bypassed at 0)
    if (p.warmthAmt->load() > 0.05f)
    {
        for (int i = 0; i < numSamples; ++i)
            left[i] = airWarm.processSample (left[i], 0);
        if (right != nullptr)
            for (int i = 0; i < numSamples; ++i)
                right[i] = airWarm.processSample (right[i], 1);
    }

    // 7) Output
    outputGain.process (fctx);

    // v0.17.4 (Sam): +2.00 dB clean overall trim at the very end of
    // the chain - a plain constant gain (10^(2/20) = 1.258925...),
    // no saturation or waveshaping, so the waveform shape is
    // unchanged, just 2 dB louder. Applied before the mono copy and
    // the outLevel store below, so the OUT meter shows the true
    // output. (Power-off passthrough and the tuner mute return
    // earlier and are deliberately not trimmed.)
    buffer.applyGain (0, numSamples, 1.2589254f);   // all channels

    // v0.17.10 preset loudness match: post-output trim (separate from
    // the preset's own OUTPUT knob, which is never touched). The trim
    // slews at <= 2.5 dB/s and only adapts while playing, so preset
    // switches never jump or pump; switching match off ramps it to 0.
    {
        const double blockSec = (double) numSamples / juce::jmax (8000.0, sampleRate);
        const bool playing = loudInputPeak > 0.004f;   // ~-48 dBFS input gate
        if (! isLoudMatchOn())
        {
            loudAdapting = false;
            const float step = (float) (6.0 * blockSec);
            loudTrimSmooth += juce::jlimit (-step, step, -loudTrimSmooth);
            if (std::abs (loudTrimSmooth) < 0.001f) loudTrimSmooth = 0.0f;
        }
        else if (loudAdapting && loudRefValid && playing && loudMeter.slowDb() > -48.0)
        {
            const double err = loudRefDb - loudMeter.slowDb();
            const double delta = juce::jlimit (-2.5, 2.5, err * 0.8) * blockSec;
            loudTrimSmooth = juce::jlimit (-8.0f, 8.0f, loudTrimSmooth + (float) delta);
            // deadband only: keep adapting slowly while playing so
            // the slow estimate and trim converge together (harness
            // showed a permanent stop overshoots by ~2 dB)
        }
        loudTrimDb.store (loudTrimSmooth);
        if (std::abs (loudTrimSmooth) > 0.001f)
            buffer.applyGain (0, numSamples,
                              juce::Decibels::decibelsToGain (loudTrimSmooth));
        // Measure AFTER the trim: the adaptation error is then the
        // true remaining difference (closed loop, converges).
        loudMeter.process (buffer.getReadPointer (0),
                           numCh > 1 ? buffer.getReadPointer (1) : nullptr,
                           numSamples, playing);
        loudSlowDb.store (loudMeter.slowDb());
    }

    // v0.17.15 corner OUTPUT: final trim, after everything
    // (cab/FX/EQ, head OUTPUT, loudness-match trim + measurement),
    // so loudness matching is driven by the head OUTPUT only and
    // never fights the corner knob. Ramped, unity at 0 dB. The
    // OUT meter below reads after it (true output).
    pluginOutputGain.setGainDecibels (p.pluginOutput->load());
    {
        juce::dsp::AudioBlock<float> outBlock (buffer);
        juce::dsp::ProcessContextReplacing<float> octx (outBlock);
        pluginOutputGain.process (octx);
    }

    // Final guard: never hand NaN/Inf to the host or the meters.
    for (int ch = 0; ch < numCh; ++ch)
        sanitizeBlock (buffer.getWritePointer (ch), numSamples, 64.0f);

    if (! stereoOut)
        for (int ch = 1; ch < numCh; ++ch)
            buffer.copyFrom (ch, 0, buffer, 0, 0, numSamples);

    outLevel.store (buffer.getMagnitude (0, numSamples));
}

//==============================================================================
// v0.17.5 input calibration (see header). Message-thread setters,
// audio-thread reads via atomics + the smoothed gain in processBlock.
void TLMAmpAudioProcessor::setInputCalibDb (float db)
{
    inputCalibDb.store (juce::jlimit (-24.0f, 24.0f, db));
}

float TLMAmpAudioProcessor::getPluginInputDb() const
{
    return p.pluginInput != nullptr ? p.pluginInput->load() : 0.0f;
}

float TLMAmpAudioProcessor::getPluginOutputDb() const
{
    return p.pluginOutput != nullptr ? p.pluginOutput->load() : 0.0f;
}

void TLMAmpAudioProcessor::setPluginInputDb (float db)
{
    if (auto* prm = apvts.getParameter (TLMParams::pluginInput))
        prm->setValueNotifyingHost (prm->convertTo0to1 (juce::jlimit (-24.0f, 24.0f, db)));
}

float TLMAmpAudioProcessor::getCalibPeakDb() const
{
    return juce::Decibels::gainToDecibels (calibPeakLinear.load(), -120.0f);
}

float TLMAmpAudioProcessor::getSuggestedCalibDb (float targetPeakDb) const
{
    if (calibPeakLinear.load() <= 1.0e-6f)
        return getPluginInputDb();   // nothing measured yet: no suggestion
    // v0.17.15: peak is post-corner-trim, so suggest current + delta
    return juce::jlimit (-24.0f, 24.0f,
                         getPluginInputDb() + (targetPeakDb - getCalibPeakDb()));
}

//==============================================================================
void TLMAmpAudioProcessor::loadNamFile (const juce::File& file)
{
    lastNamFolder = file.getParentDirectory();
    factoryNamActive = false;
    apvts.state.removeProperty ("factoryNam", nullptr);
    apvts.state.setProperty ("namPath", file.getFullPathName(), nullptr);
    nam.loadAsync (file);
}

// v0.17.5: bundled factory high-gain capture. The model bytes are
// embedded by the parent build (juce_add_binary_data on
// source/factory-high-gain.nam -> BinaryData::factoryhighgain_nam,
// TLM_HAS_FACTORY_NAM=1; see DSP-NOTES.md). UI name is the neutral
// "Factory High Gain" - no amp-brand name anywhere.
bool TLMAmpAudioProcessor::loadFactoryHighGain()
{
   #if defined (TLM_HAS_FACTORY_NAM) && TLM_HAS_FACTORY_NAM
    factoryNamActive = true;
    apvts.state.removeProperty ("namPath", nullptr);
    apvts.state.setProperty ("factoryNam", true, nullptr);
    nam.loadFromMemoryAsync (BinaryData::factoryhighgain_nam,
                             BinaryData::factoryhighgain_namSize,
                             "Factory High Gain");
    return true;
   #else
    // Resource not embedded in this build yet: fail gracefully and
    // leave the current amp/capture untouched.
    return false;
   #endif
}

void TLMAmpAudioProcessor::clearNam()
{
    factoryNamActive = false;
    apvts.state.removeProperty ("factoryNam", nullptr);
    apvts.state.removeProperty ("namPath", nullptr);
    nam.clear();
}

void TLMAmpAudioProcessor::restoreNamFromState()
{
    if ((bool) apvts.state.getProperty ("factoryNam", false))
    {
        if (! factoryNamActive.load() || ! nam.isLoaded())
            loadFactoryHighGain();
        return;
    }
    factoryNamActive = false;
    const auto path = apvts.state.getProperty ("namPath").toString();
    if (path.isEmpty())
    {
        nam.clear();
        return;
    }

    const juce::File f (path);
    if (f.existsAsFile())
    {
        if (path != nam.getLoadedPath())
            nam.loadAsync (f);
    }
    else
    {
        nam.setMissing (f.getFileNameWithoutExtension());
    }
}

//==============================================================================
// Cab IR (v0.5)
void TLMAmpAudioProcessor::loadIrFile (const juce::File& file)
{
    lastIrFolder = file.getParentDirectory();

    std::unique_ptr<juce::AudioFormatReader> reader (irFormats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples == 0)
    {
        irStatus = "LOAD FAILED: not a readable audio file";
        return;
    }

    // Cap the length (5 s is far longer than any cab IR) to bound memory and CPU.
    const auto len = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 5.0));
    juce::AudioBuffer<float> irBuf ((int) reader->numChannels, len);
    reader->read (&irBuf, 0, len, 0, true, reader->numChannels > 1);
    const double irSampleRate = reader->sampleRate;
    reader.reset();

    factoryIrIndex = 0;   // a user IR replaces any factory selection
    if (auto* prm = apvts.getParameter (TLMParams::cabIr))
        prm->setValueNotifyingHost (prm->convertTo0to1 (0.0f));
    if (loadIrBuffer (irBuf, irSampleRate, file.getFileNameWithoutExtension()))
    {
        irPath = file.getFullPathName();
        apvts.state.setProperty ("irPath", irPath, nullptr);
    }
}

bool TLMAmpAudioProcessor::loadIrBuffer (juce::AudioBuffer<float>& irBuf, double irSampleRate,
                                         const juce::String& name, float trimDb)
{
    const int len = irBuf.getNumSamples();

    // v0.17: FFTConvolver partitioned convolution. The IR is resampled to
    // the host rate here (message thread) with a windowed-sinc interpolator,
    // trimmed of leading/trailing silence, and energy-normalised with a
    // bounded gain so quiet and loud IRs sit at a similar level.
    const double hostRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    const double ratio = irSampleRate / hostRate;
    const int outLen = juce::jmax (1, (int) std::round (len / ratio));
    std::vector<float> irL ((size_t) outLen), irR ((size_t) outLen);
    for (int ch = 0; ch < 2; ++ch)
    {
        const int srcCh = juce::jmin (ch, irBuf.getNumChannels() - 1);
        auto& dest = ch == 0 ? irL : irR;
        if (std::abs (ratio - 1.0) < 1.0e-6)
        {
            const float* src = irBuf.getReadPointer (srcCh);
            for (int i = 0; i < outLen && i < len; ++i)
                dest[(size_t) i] = src[i];
        }
        else
        {
            juce::WindowedSincInterpolator interp;
            interp.process (ratio, irBuf.getReadPointer (srcCh), dest.data(), outLen);
        }
    }

    // Trim silence (below -80 dB) from both ends, keeping a small guard.
    auto peakOf = [] (const std::vector<float>& v)
    {
        float pk = 0.0f;
        for (float x : v) pk = juce::jmax (pk, std::abs (x));
        return pk;
    };
    const float thresh = juce::jmax (peakOf (irL), peakOf (irR)) * 1.0e-4f;
    int first = 0, last = outLen - 1;
    while (first < last && std::abs (irL[(size_t) first]) < thresh && std::abs (irR[(size_t) first]) < thresh) ++first;
    while (last > first && std::abs (irL[(size_t) last]) < thresh && std::abs (irR[(size_t) last]) < thresh) --last;
    const int trimLen = juce::jmax (1, last - first + 1);
    std::vector<float> trimL (irL.begin() + first, irL.begin() + first + trimLen);
    std::vector<float> trimR (irR.begin() + first, irR.begin() + first + trimLen);

    double energy = 0.0;
    for (float x : trimL) energy += (double) x * x;
    const float normGain = energy > 0.0
        ? juce::jlimit (0.1f, 4.0f, (float) (1.0 / std::sqrt (energy)))
        : 1.0f;
    // v0.17.8: per-IR level trim AFTER energy normalisation (a pre-gain
    // would be cancelled by the normaliser), so appended factory IRs
    // sit at a similar level. Original five IRs trim 0 - unchanged.
    const float totalGain = normGain * std::pow (10.0f, trimDb / 20.0f);
    for (auto& x : trimL) x *= totalGain;
    for (auto& x : trimR) x *= totalGain;

    if (! cabConv.loadIr (trimL.data(), trimR.data(), trimLen, preparedMaxBlock))
    {
        irStatus = "LOAD FAILED: convolution init failed";
        irLoaded = false;
        return false;
    }

    irName = name;
    irStatus = {};
    irLoaded = true;
    updateLatency();
    return true;
}

// v0.17.6 factory cab IRs, embedded via BinaryData. Index 0 is
// Modelled (built-in cab); since v0.17.7 the fresh-instance default
// is index 2 (Darwin 2x12), Sam's ear-test choice.
// 1-3: Darwin's Cat modelled size set (CC BY 4.0, credit in
// NOTICES.md + About). 4-5: Jester Dyne real 4x12 captures (CC0).
void TLMAmpAudioProcessor::applyCabIrSelection (int index)
{
    index = juce::jlimit (0, 19, index);
    if (index == 0)
    {
        if (factoryIrIndex > 0)
            clearIr();
        factoryIrIndex = 0;
        return;
    }
    struct FactoryIr { const char* data; int size; const char* name; float gainDb = 0.0f; };
    static const FactoryIr factoryIrs[19] = {
        { BinaryData::cabirdarwin1x12_wav,        BinaryData::cabirdarwin1x12_wavSize,        "Darwin 1x12" },
        { BinaryData::cabirdarwin2x12_wav,        BinaryData::cabirdarwin2x12_wavSize,        "Darwin 2x12" },
        { BinaryData::cabirdarwin4x12_wav,        BinaryData::cabirdarwin4x12_wavSize,        "Darwin 4x12" },
        { BinaryData::cabirjesteremerald4x12_wav, BinaryData::cabirjesteremerald4x12_wavSize, "Emerald 4x12" },
        { BinaryData::cabirjesterbrutal4x12_wav,  BinaryData::cabirjesterbrutal4x12_wavSize,  "Brutal 4x12" },
        // v0.17.8 appended IRs (Sam approved 2026-12-23). Darwin open-back
        // size set + British 2x12 real capture mixes: Darwin's Cat CC BY 4.0.
        // Emerald e606 / Brutal blend+classic: Jester Dyne CC0.
        { BinaryData::cabirdarwin1x10open_wav,    BinaryData::cabirdarwin1x10open_wavSize,    "Darwin 1x10 Open", 2.0f },
        { BinaryData::cabirdarwin2x10open_wav,    BinaryData::cabirdarwin2x10open_wavSize,    "Darwin 2x10 Open", 2.5f },
        { BinaryData::cabirdarwin1x12open_wav,    BinaryData::cabirdarwin1x12open_wavSize,    "Darwin 1x12 Open", 1.5f },
        { BinaryData::cabirdarwin2x12open_wav,    BinaryData::cabirdarwin2x12open_wavSize,    "Darwin 2x12 Open", 5.0f },
        { BinaryData::cabirbritish2x12_wav,       BinaryData::cabirbritish2x12_wavSize,       "British 2x12" },
        { BinaryData::cabirbritish2x12air_wav,    BinaryData::cabirbritish2x12air_wavSize,    "British 2x12 Air", 0.5f },
        { BinaryData::cabirjesteremerald4x12e606_wav,    BinaryData::cabirjesteremerald4x12e606_wavSize,    "Emerald 4x12 e606", 1.0f },
        { BinaryData::cabirjesterbrutal4x12blend_wav,    BinaryData::cabirjesterbrutal4x12blend_wavSize,    "Brutal 4x12 Blend" },
        { BinaryData::cabirjesterbrutal4x12classic_wav,  BinaryData::cabirjesterbrutal4x12classic_wavSize,  "Brutal 4x12 Classic", 2.0f },
        // Second wave: Darwin blues variants (CC BY), Emerald bright
        // (Jester CC0), Adventure Kid recorded cabs (CC BY 4.0, 44.1k -
        // loadIrBuffer resamples to host rate).
        { BinaryData::cabirdarwin1x10shack_wav,   BinaryData::cabirdarwin1x10shack_wavSize,   "Darwin 1x10 Shack", 1.0f },
        { BinaryData::cabirdarwin2x12slide_wav,   BinaryData::cabirdarwin2x12slide_wavSize,   "Darwin 2x12 Slide", 1.0f },
        { BinaryData::cabirjesteremerald4x12bright_wav, BinaryData::cabirjesteremerald4x12bright_wavSize, "Emerald 4x12 Bright", 1.0f },
        { BinaryData::cabiradventurecab_wav,      BinaryData::cabiradventurecab_wavSize,      "Adventure Cab", 0.0f },
        { BinaryData::cabirvintageukcab_wav,      BinaryData::cabirvintageukcab_wavSize,      "Vintage UK Cab", -4.0f },
    };
    const auto& fir = factoryIrs[index - 1];
    auto stream = std::make_unique<juce::MemoryInputStream> (fir.data, (size_t) fir.size, false);
    std::unique_ptr<juce::AudioFormatReader> reader (irFormats.createReaderFor (std::move (stream)));
    if (reader == nullptr || reader->lengthInSamples == 0)
    {
        irStatus = "LOAD FAILED: factory IR unreadable";
        return;
    }
    const auto len = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 5.0));
    juce::AudioBuffer<float> irBuf ((int) reader->numChannels, len);
    reader->read (&irBuf, 0, len, 0, true, reader->numChannels > 1);
    const double irSampleRate = reader->sampleRate;
    reader.reset();

    apvts.state.removeProperty ("irPath", nullptr);   // factory IRs recall via cab_ir
    irPath.clear();
    if (loadIrBuffer (irBuf, irSampleRate, fir.name, fir.gainDb))
    {
        factoryIrIndex = index;
        factoryIrLoadedAtRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    }
}

void TLMAmpAudioProcessor::clearIr()
{
    factoryIrIndex = 0;
    if (auto* prm = apvts.getParameter (TLMParams::cabIr))
        if (prm->getValue() > 0.0f)
            prm->setValueNotifyingHost (prm->convertTo0to1 (0.0f));
    apvts.state.removeProperty ("irPath", nullptr);
    irLoaded = false;
    irName.clear();
    irPath.clear();
    irStatus.clear();
    updateLatency();   // the convolver itself is left loaded but bypassed
}

void TLMAmpAudioProcessor::restoreIrFromState()
{
    const int sel = (int) apvts.getRawParameterValue (TLMParams::cabIr)->load();
    if (sel > 0)
    {
        if (sel != factoryIrIndex || ! irLoaded.load())
            applyCabIrSelection (sel);
        return;
    }
    if (factoryIrIndex > 0)
        clearIr();
    const auto path = apvts.state.getProperty ("irPath").toString();
    if (path.isEmpty())
        return;

    const juce::File f (path);
    if (f.existsAsFile())
    {
        if (path != irPath || ! irLoaded.load())
            loadIrFile (f);
    }
    else
    {
        irLoaded = false;
        irStatus = "MISSING: " + f.getFileNameWithoutExtension().toUpperCase();
    }
}

juce::String TLMAmpAudioProcessor::getIrDisplayText() const
{
    if (irStatus.isNotEmpty()) return irStatus;
    if (irLoaded.load())        return irName.toUpperCase();
    return "BUILT-IN CAB  (NO IR LOADED)";
}

juce::AudioProcessorEditor* TLMAmpAudioProcessor::createEditor()
{
    return new TLMAmpAudioProcessorEditor (*this);
}

void TLMAmpAudioProcessor::setPedalOrder (const std::array<int, 5>& order)
{
    // Ignore anything that is not a permutation of 0..4 (identity stays the fallback).
    if (isValidPedalOrder (order))
        pedalOrder = order;
}

void TLMAmpAudioProcessor::setWindowScale (double scale)
{
    double best = windowScales[2];   // 70% fallback (v0.17.4 default)
    for (double s : windowScales)
        if (std::abs (s - scale) < std::abs (best - scale))
            best = s;
    windowScale = best;
}

void TLMAmpAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    {
        const juce::SpinLock::ScopedLockType sl (midiLock);
        juce::StringArray pairs;
        for (int cc = 0; cc < 128; ++cc)
            if (midiCcMap[(size_t) cc].isNotEmpty())
                pairs.add (juce::String (cc) + ":" + midiCcMap[(size_t) cc]);
        apvts.state.setProperty ("midiLearn", pairs.joinIntoString (";"), nullptr);
        apvts.state.removeProperty ("midiLearnDirty", nullptr);
    }
    apvts.state.setProperty ("headLock", headLock.load(), nullptr);
    apvts.state.setProperty ("windowScale", windowScale, nullptr);   // v0.17.3 editor size step
    apvts.state.setProperty ("inputCalibDb", (double) inputCalibDb.load(), nullptr);   // v0.17.5 calibration (presets strip it)
    apvts.state.setProperty ("crimsonLegacy", crimsonLegacy.load(), nullptr);          // v0.17.5 Crimson A/B (presets strip it)
    apvts.state.setProperty ("tunerLive", tunerLive.load(), nullptr);                  // v0.17.9 tuner session prefs (presets strip)
    apvts.state.setProperty ("tunerSpeaker", tunerSpeaker.load(), nullptr);
    apvts.state.setProperty ("tunerRef", (double) tunerRef.load(), nullptr);
    apvts.state.setProperty ("tunerShowHz", tunerShowHz.load(), nullptr);
    apvts.state.setProperty ("loudTrimDb", (double) loudTrimDb.load(), nullptr);   // v0.17.10 (presets strip it)
    if (factoryNamActive.load())
        apvts.state.setProperty ("factoryNam", true, nullptr);                        // v0.17.5 bundled capture selection
    apvts.state.setProperty ("pedalOrder", pedalOrderToString (pedalOrder), nullptr);          // v0.8: visual pedal order
    apvts.state.setProperty (TLMParams::ampLayoutKey, TLMParams::currentAmpLayout, nullptr);   // v0.6: mark the 3-head layout
    apvts.state.setProperty ("eqLayout", 2, nullptr);   // v0.17.2: 8-band EQ layout

    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void TLMAmpAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            // v0.17.7: a state saved before cab_ir existed (pre-v0.17.6)
            // was heard through the Modelled cab - keep it that way
            // instead of inheriting the new Darwin 2x12 default.
            bool stateHasCabIr = false;
            bool stateHasPluginInput = false;
            for (auto* child : xml->getChildIterator())
            {
                if (child->getStringAttribute ("id") == TLMParams::cabIr)
                    stateHasCabIr = true;
                if (child->getStringAttribute ("id") == TLMParams::pluginInput)
                    stateHasPluginInput = true;
            }
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            if (! stateHasCabIr)
                if (auto* prm = apvts.getParameter (TLMParams::cabIr))
                    prm->setValueNotifyingHost (prm->convertTo0to1 (0.0f));
            headLock = (bool) apvts.state.getProperty ("headLock", false);
            // v0.17.3: saved editor size; absent (old state) keeps the
            // 70% default (v0.17.4). Snapped to a step, so junk values
            // are safe; a saved choice is always respected.
            if (apvts.state.hasProperty ("windowScale"))
                setWindowScale ((double) apvts.state.getProperty ("windowScale", 0.7));
            // v0.17.5: absent in old states -> 0 dB trim (identical
            // sound) and the new Crimson voicing.
            setInputCalibDb ((float) (double) apvts.state.getProperty ("inputCalibDb", 0.0));
            // v0.17.15 migration: a pre-v0.17.15 state has no
            // plugin_input; fold the legacy calibration trim into
            // the corner INPUT (same stage, same total gain) and
            // zero the legacy value so they never stack. Head
            // INPUT LVL / OUTPUT values are untouched, and a fresh
            // instance defaults both corner trims to 0 dB.
            if (! stateHasPluginInput && std::abs (inputCalibDb.load()) > 1.0e-6f)
            {
                setPluginInputDb (inputCalibDb.load());
                setInputCalibDb (0.0f);
            }
            crimsonLegacy = (bool) apvts.state.getProperty ("crimsonLegacy", false);
            tunerLive = (bool) apvts.state.getProperty ("tunerLive", false);
            tunerSpeaker = (bool) apvts.state.getProperty ("tunerSpeaker", false);
            setTunerRef ((float) (double) apvts.state.getProperty ("tunerRef", 440.0));
            loudTrimDb = juce::jlimit (-8.0f, 8.0f,
                (float) (double) apvts.state.getProperty ("loudTrimDb", 0.0));
            loudTrimSmooth = loudTrimDb.load();
            tunerShowHz = (bool) apvts.state.getProperty ("tunerShowHz", false);
            if (apvts.state.hasProperty ("pedalOrder"))                                        // v0.8: visual pedal order
                pedalOrderFromString (apvts.state.getProperty ("pedalOrder").toString(), pedalOrder);
            migrateLegacyVoice();
            migrateLegacyEq();
            {
                const juce::SpinLock::ScopedLockType sl (midiLock);
                for (auto& m : midiCcMap) m.clear();
                midiLearnTarget.clear();
                for (auto& pair : juce::StringArray::fromTokens (
                         apvts.state.getProperty ("midiLearn").toString(), ";", ""))
                {
                    const int cc = pair.upToFirstOccurrenceOf (":", false, false).getIntValue();
                    const auto id = pair.fromFirstOccurrenceOf (":", false, false);
                    if (cc >= 0 && cc < 128 && id.isNotEmpty())
                        midiCcMap[(size_t) cc] = id;
                }
            }
            restoreNamFromState();
            restoreIrFromState();
            restoreRtnFromState();
        }
}

void TLMAmpAudioProcessor::migrateLegacyEq()
{
    // Already a v0.17.2+ file? Its eq2_* parameters are authoritative.
    if ((int) apvts.state.getProperty ("eqLayout", 0) >= 2)
        return;

    auto setParam = [this] (const juce::String& id, float plainValue)
    {
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (plainValue));
    };

    // Old four peaking bands -> new bands 1-4 (same freq/gain, old broad Q).
    static constexpr float bandQ[4] = { 0.85f, 0.9f, 0.9f, 0.85f };
    Atom freqs[4] = { p.paraFreq1, p.paraFreq2, p.paraFreq3, p.paraFreq4 };
    Atom gains[4] = { p.paraGain1, p.paraGain2, p.paraGain3, p.paraGain4 };
    for (int i = 0; i < 4; ++i)
    {
        setParam (TLMParams::eq2Id (i, "on"), 1.0f);
        setParam (TLMParams::eq2Id (i, "shape"), (float) tlmeq::Bell);
        setParam (TLMParams::eq2Id (i, "freq"), freqs[i]->load());
        setParam (TLMParams::eq2Id (i, "gain"), gains[i]->load());
        setParam (TLMParams::eq2Id (i, "q"), bandQ[i]);
        setParam (TLMParams::eq2Id (i, "dyn_range"), 0.0f);
        setParam (TLMParams::eq2Id (i, "mode"), (float) tlmeq::Stereo);
    }

    // Old master HP/LP (which always ran when away from their open ends)
    // -> bands 5/6 as 12 dB/oct cuts.
    const float hpHz = p.eqHp->load(), lpHz = p.eqLp->load();
    const bool hpActive = hpHz > 10.5f, lpActive = lpHz < 19990.0f;
    setParam (TLMParams::eq2Id (4, "on"), hpActive ? 1.0f : 0.0f);
    setParam (TLMParams::eq2Id (4, "shape"), (float) tlmeq::LowCut);
    setParam (TLMParams::eq2Id (4, "freq"), juce::jmax (10.0f, hpHz));
    setParam (TLMParams::eq2Id (4, "slope"), 1.0f);   // 12 dB/oct
    setParam (TLMParams::eq2Id (5, "on"), lpActive ? 1.0f : 0.0f);
    setParam (TLMParams::eq2Id (5, "shape"), (float) tlmeq::HighCut);
    setParam (TLMParams::eq2Id (5, "freq"), juce::jmin (30000.0f, lpHz));
    setParam (TLMParams::eq2Id (5, "slope"), 1.0f);
    setParam (TLMParams::eq2Id (6, "on"), 0.0f);
    setParam (TLMParams::eq2Id (7, "on"), 0.0f);
    setParam (TLMParams::eq2Out, 0.0f);

    const bool wasOn = p.paraOn->load() > 0.5f || hpActive || lpActive;
    setParam (TLMParams::eq2On, wasOn ? 1.0f : 0.0f);
    apvts.state.setProperty ("eqLayout", 2, nullptr);
}

void TLMAmpAudioProcessor::migrateLegacyVoice()
{
    // Already a v0.6+ file? Its voice index means one of the 3 new heads - keep it.
    if ((int) apvts.state.getProperty (TLMParams::ampLayoutKey, 0) >= TLMParams::currentAmpLayout)
        return;

    // Legacy file: the stored index names one of the old 6 heads. Move to the
    // nearest new head and stamp the layout so the remap never runs twice.
    const int oldVoice = juce::roundToInt (p.voice->load());
    if (auto* prm = apvts.getParameter (TLMParams::voice))
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) TLMParams::remapLegacyVoiceIndex (oldVoice)));

    apvts.state.setProperty (TLMParams::ampLayoutKey, TLMParams::currentAmpLayout, nullptr);
}

//==============================================================================
// v0.17 RTNeural capture models A/B
void TLMAmpAudioProcessor::loadRtnFile (int slot, const juce::File& file)
{
    lastRtnFolder = file.getParentDirectory();
    apvts.state.setProperty (slot == 0 ? "rtnPathA" : "rtnPathB", file.getFullPathName(), nullptr);
    getRtn (slot).loadAsync (file);
}

void TLMAmpAudioProcessor::clearRtn (int slot)
{
    apvts.state.removeProperty (slot == 0 ? "rtnPathA" : "rtnPathB", nullptr);
    getRtn (slot).clear();
}

void TLMAmpAudioProcessor::restoreRtnFromState()
{
    for (int slot = 0; slot < 2; ++slot)
    {
        const auto path = apvts.state.getProperty (slot == 0 ? "rtnPathA" : "rtnPathB").toString();
        if (path.isEmpty())
        {
            getRtn (slot).clear();
            continue;
        }
        const juce::File f (path);
        if (f.existsAsFile())
        {
            if (path != getRtn (slot).getLoadedPath())
                getRtn (slot).loadAsync (f);
        }
        else
        {
            getRtn (slot).setMissing (f.getFileNameWithoutExtension());
        }
    }
}

//==============================================================================
// v0.17 MIDI Learn
void TLMAmpAudioProcessor::setMidiLearnTarget (const juce::String& paramId)
{
    const juce::SpinLock::ScopedLockType sl (midiLock);
    midiLearnTarget = paramId;
}

void TLMAmpAudioProcessor::clearMidiLearn (const juce::String& paramId)
{
    const juce::SpinLock::ScopedLockType sl (midiLock);
    for (auto& m : midiCcMap)
        if (m == paramId)
            m.clear();
    if (midiLearnTarget == paramId)
        midiLearnTarget.clear();
}

int TLMAmpAudioProcessor::getMidiCcFor (const juce::String& paramId) const
{
    const juce::SpinLock::ScopedLockType sl (midiLock);
    for (int cc = 0; cc < 128; ++cc)
        if (midiCcMap[(size_t) cc] == paramId)
            return cc;
    return -1;
}

//==============================================================================
// v0.17 standalone DI recorder: clean input to a timestamped WAV under
// ~/Music/TLM AMP DI (created on first use). Standalone only - in a DAW
// the host records DI better, and the editor explains instead.
bool TLMAmpAudioProcessor::startDiRecording()
{
    if (! isStandalone() || diRecording.load())
        return false;

    auto folder = juce::File::getSpecialLocation (juce::File::userMusicDirectory)
                      .getChildFile ("TLM AMP DI");
    folder.createDirectory();
    const auto stamp = juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S");
    auto file = folder.getChildFile ("TLM-DI-" + stamp + ".wav");
    file.deleteFile();

    auto stream = file.createOutputStream();
    if (stream == nullptr)
    {
        diStatus = "DI: could not create file";
        return false;
    }

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (
        wav.createWriterFor (stream.get(), sampleRate > 0.0 ? sampleRate : 48000.0, 2, 24, {}, 0));
    if (writer == nullptr)
    {
        diStatus = "DI: could not create WAV writer";
        return false;
    }
    stream.release();

    if (! diThread.isThreadRunning())
        diThread.startThread();
    diWriter = std::make_unique<juce::AudioFormatWriter::ThreadedWriter> (writer.release(), diThread, 65536);
    diRecording = true;
    diStatus = "DI REC: " + file.getFileName();
    return true;
}

void TLMAmpAudioProcessor::stopDiRecording()
{
    diRecording = false;
    diWriter.reset();   // flushes and closes the file on the writer thread
    if (diStatus.startsWith ("DI REC"))
        diStatus = "DI saved to ~/Music/TLM AMP DI";
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TLMAmpAudioProcessor();
}
