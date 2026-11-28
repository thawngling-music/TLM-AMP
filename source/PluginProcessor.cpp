#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "PresetManager.h"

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

    // --- v0.8 visual pedal order: serialised as "0,1,2,3,4,5" -------------------
    bool isValidPedalOrder (const std::array<int, 6>& order)
    {
        std::array<bool, 6> seen {};
        for (int v : order)
        {
            if (v < 0 || v >= 6 || seen[(size_t) v])
                return false;
            seen[(size_t) v] = true;
        }
        return true;
    }

    juce::String pedalOrderToString (const std::array<int, 6>& order)
    {
        juce::StringArray parts;
        for (int v : order)
            parts.add (juce::String (v));
        return parts.joinIntoString (",");
    }

    // Returns false (leaving `out` untouched) for anything that is not a
    // permutation of 0..5, so corrupt state can never break the pedal row.
    bool pedalOrderFromString (const juce::String& text, std::array<int, 6>& out)
    {
        auto parts = juce::StringArray::fromTokens (text, ",", "");
        if (parts.size() != 6)
            return false;

        std::array<int, 6> parsed {};
        for (int i = 0; i < 6; ++i)
            parsed[(size_t) i] = parts[i].getIntValue();

        if (! isValidPedalOrder (parsed))
            return false;

        out = parsed;
        return true;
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
    knob (TLMParams::gain,     "Gain",     3.5f);
    knob (TLMParams::bass,     "Bass",     5.0f);
    knob (TLMParams::mid,      "Mid",      5.0f);
    knob (TLMParams::treble,   "Treble",   4.5f);
    knob (TLMParams::presence, "Presence", 4.0f);
    knob (TLMParams::output,   "Output",   5.0f);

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

    StringArray models;
    for (auto* n : TLMParams::ampModelNames)
        models.add (n);
    params.push_back (std::make_unique<AudioParameterChoice> (ParameterID { TLMParams::voice, 1 }, "Amp Head", models, 1));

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
    knob (TLMParams::comp,       "Comp",        3.0f);
    knob (TLMParams::compAttack, "Comp Attack", 3.0f);
    knob (TLMParams::compLevel,  "Comp Level",  5.0f);

    // Chorus pedal
    sw   (TLMParams::chorusOn,    "Chorus On",    true);
    knob (TLMParams::chorus,      "Chorus",       2.0f);
    knob (TLMParams::chorusRate,  "Chorus Rate",  2.0f);
    knob (TLMParams::chorusDepth, "Chorus Depth", 4.7f);

    // Delay pedal
    sw   (TLMParams::delayOn, "Delay On", true);
    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { TLMParams::dtime, 1 }, "Delay Time",
        NormalisableRange<float> (80.0f, 800.0f, 1.0f), 360.0f));
    knob (TLMParams::dmix, "Delay Mix",      1.5f);
    knob (TLMParams::dfb,  "Delay Repeats",  4.5f);

    // Reverb pedal
    sw   (TLMParams::reverbOn, "Reverb On",   true);
    knob (TLMParams::reverb,   "Reverb",      3.0f);
    knob (TLMParams::rsize,    "Reverb Size", 3.4f);
    knob (TLMParams::rdamp,    "Reverb Damp", 6.0f);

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
    p.eqHp     = get (TLMParams::eqHp);     p.eqLp     = get (TLMParams::eqLp);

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

    lastNamFolder = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads");
    lastIrFolder = lastNamFolder;
    irFormats.registerBasicFormats();
    presets = std::make_unique<PresetManager> (*this);
}

TLMAmpAudioProcessor::~TLMAmpAudioProcessor() = default;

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

    for (auto* g : { &inputGain, &compMakeup, &outputGain, &namInGain, &driveLevelGain })
    {
        g->prepare (spec);
        g->setRampDurationSeconds (0.05);
    }

    compressor.prepare (spec);
    compressor.setRelease (180.0f);

    for (auto* f : { &driveHP, &driveLP, &inputHP, &dcBlock, &lowShelf, &midPeak, &highShelf, &presenceShelf,
                     &cabHP, &cabBody, &cabNotch, &cabPres, &cabLP, &cabLP2, &eqHpFilter, &eqLpFilter })
        f->prepare (spec);

    *eqHpFilter.state = *Coeffs::makeHighPass (sr, 10.0f, 0.707f);      // v0.11 master EQ (defaults = open)
    *eqLpFilter.state = *Coeffs::makeLowPass  (sr, 20000.0f, 0.707f);

    *driveHP.state = *Coeffs::makeHighPass (sr, 400.0f, 0.707f);   // pedal: only the upper band gets clipped
    *dcBlock.state = *Coeffs::makeHighPass (sr, 20.0f, 0.707f);    // removes DC from the asymmetric shaper
    *cabHP.state   = *Coeffs::makeHighPass (sr, 75.0f, 0.707f);    // speaker low-end cut-off (built-in cab only)

    cabIR.prepare (spec);

    ampOS.initProcessing ((size_t) samplesPerBlock);
    ampOS.reset();
    driveOS.initProcessing ((size_t) samplesPerBlock);
    driveOS.reset();
    baseLatency = juce::roundToInt (ampOS.getLatencyInSamples() + driveOS.getLatencyInSamples());
    updateLatency();

    driveScratch.setSize (1, samplesPerBlock);

    chorusFx.prepare (sr);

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
        const auto onePole = [osRate] (double fc) { return (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * fc / osRate)); };
        stage12HpCoef = onePole (80.0);      // stage 1 -> 2: high-pass 80 Hz, low-pass 8 kHz
        stage12LpCoef = onePole (8000.0);
        stage23HpCoef = onePole (130.0);     // stage 2 -> 3: high-pass 130 Hz, low-pass 7 kHz
        stage23LpCoef = onePole (7000.0);
        sagAttackCoef  = (float) (1.0 - std::exp (-1.0 / (0.008 * osRate)));    // ~8 ms
        sagReleaseCoef = (float) (1.0 - std::exp (-1.0 / (0.180 * osRate)));    // ~180 ms
        stage12HpState = stage12LpState = stage23HpState = stage23LpState = 0.0f;
        sagEnv = 0.0f;
    }

    delayFbState[0] = delayFbState[1] = 0.0f;
    gateEnv = 0.0f; gateGain = 1.0f; gateHold = 0; gateOpen = true;
    lastBass = lastMid = lastTreble = lastPres = lastCab = lastDriveTone = lastHp = lastMidHz = 1e9f;   // force coefficient refresh
    lastCabBody = lastCabDip = lastCabPres = 1e9f;

    nam.prepare (sr, samplesPerBlock);
    restoreNamFromState();
    restoreIrFromState();
}

void TLMAmpAudioProcessor::updateLatency()
{
    setLatencySamples (baseLatency + (irLoaded.load() ? cabIR.getLatency() : 0));
}

void TLMAmpAudioProcessor::updateParameters()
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

    // Built-in preamp
    ampDriveSmooth.setTargetValue (vo.driveMul * (0.6f + p.gain->load() * 0.95f));
    driveBias = vo.bias;
    ampStage2 = vo.stage2;
    ampSag = vo.sag;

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

    // Tone stack (MID centre and the pre-amp high-pass follow the selected head)
    const float bassDb = knobToDb (p.bass->load(), 2.4f);
    const float midDb  = knobToDb (p.mid->load(), 2.0f);
    const float trebDb = knobToDb (p.treble->load(), 2.2f);
    const float presDb = knobToDb (p.presence->load(), 2.0f);

    if (changed (vo.hpHz, lastHp))
        *inputHP.state = *Coeffs::makeHighPass (sampleRate, vo.hpHz, 0.707f);
    if (changed (bassDb, lastBass))
        *lowShelf.state = *Coeffs::makeLowShelf (sampleRate, 110.0f, 0.7f, Decibels::decibelsToGain (bassDb));
    {
        const bool a = changed (midDb, lastMid);
        const bool b = changed (vo.midHz, lastMidHz);
        if (a || b)
            *midPeak.state = *Coeffs::makePeakFilter (sampleRate, vo.midHz, vo.midQ, Decibels::decibelsToGain (midDb));
    }
    if (changed (trebDb, lastTreble))
        *highShelf.state = *Coeffs::makeHighShelf (sampleRate, 3200.0f, 0.7f, Decibels::decibelsToGain (trebDb));
    if (changed (presDb, lastPres))
        *presenceShelf.state = *Coeffs::makeHighShelf (sampleRate, 6000.0f, 0.7f, Decibels::decibelsToGain (presDb));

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

    // Master EQ filters (v0.11): coefficient refresh only when a fader moved
    {
        const float hpHz = p.eqHp->load();
        if (changed (hpHz, lastEqHp))
            *eqHpFilter.state = *Coeffs::makeHighPass (sampleRate, hpHz, 0.707f);
        const float lpHz = p.eqLp->load();
        if (changed (lpHz, lastEqLp))
            *eqLpFilter.state = *Coeffs::makeLowPass (sampleRate, juce::jmin (lpHz, (float) (sampleRate * 0.49)), 0.707f);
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
void TLMAmpAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    if (numCh == 0 || numSamples == 0)
        return;

    if (tunerOn.load())                       // tuner: tap the raw input, mute the output
    {
        captureTuner (buffer);
        buffer.clear();
        outLevel.store (0.0f);
        return;
    }

    if (p.power->load() < 0.5f)               // amp switched off: pass the signal straight through
    {
        outLevel.store (buffer.getMagnitude (0, numSamples));
        return;
    }

    updateParameters();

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

    // 1) Input gain, then noise gate
    inputGain.process (mctx);

    if (p.gateOn->load() > 0.5f)
        processGate (mono, numSamples);
    else
    {
        gateGain = 1.0f; gateOpen = true; gateEnv = 0.0f;
    }

    // 2) Drive pedal (tube-screamer style: bass stays clean, upper band is clipped at 2x oversampling)
    if (p.driveOn->load() > 0.5f && numSamples <= driveScratch.getNumSamples())
    {
        driveScratch.copyFrom (0, 0, buffer, 0, 0, numSamples);

        juce::dsp::AudioBlock<float> sb (driveScratch.getArrayOfWritePointers(), 1, (size_t) numSamples);
        juce::dsp::ProcessContextReplacing<float> sctx (sb);
        driveHP.process (sctx);

        auto up = driveOS.processSamplesUp (sb);
        auto* d = up.getChannelPointer (0);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            const float k = driveKSmooth.getNextValue();
            d[i] = std::tanh (d[i] * k) * (0.75f / std::sqrt (k));
        }
        driveOS.processSamplesDown (sb);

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

    // 3) Compressor pedal (optical-style)
    if (p.compOn->load() > 0.5f && compAmt > 0.001f)
    {
        compressor.process (mctx);
        compMakeup.process (mctx);
    }

    // 4) Amp head: NAM model if one is loaded, otherwise the built-in tube-style preamp
    const bool useNam = nam.isLoaded();
    if (useNam)
    {
        namInGain.process (mctx);
        nam.process (mono, numSamples);
    }
    else
    {
        inputHP.process (mctx);

        auto up = ampOS.processSamplesUp (monoBlock);
        auto* d = up.getChannelPointer (0);
        const float tanhBias = std::tanh (driveBias);
        const float w2 = 0.85f + 0.60f * ampStage2;          // stage 2 weight (stage2 keeps its v0.3 meaning)
        const bool  useBlend = blendActive;                  // Warm Blend: parallel clean path (see loop tail)
        const float blend = blendMix;

        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            const float k = ampDriveSmooth.getNextValue();
            const float g = std::cbrt (k);                    // total drive split geometrically over 3 stages
            const float makeup = 0.9f / std::sqrt (k + 1e-4f);

            // stage 1: asymmetric tanh (even harmonics, warmth)
            float y = std::tanh (d[i] * g + driveBias) - tanhBias;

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

            // stage 2 (with a small dynamic bias shift under sag)
            y = std::tanh (y * gSag * w2 + driveBias * sagAmt * 0.6f);

            // between stage 2 and 3: high-pass 130 Hz, low-pass 7 kHz (also strips the DC left by the bias shift)
            stage23HpState += stage23HpCoef * (y - stage23HpState);
            y -= stage23HpState;
            stage23LpState += stage23LpCoef * (y - stage23LpState);
            y = stage23LpState;

            // stage 3: gentler power-amp style
            y = std::tanh (0.7f * gSag * y);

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
        ampOS.processSamplesDown (monoBlock);
    }

    // 5) Tone stack (+ cab-style filter for the built-in amp only; NAM captures bring their own)
    dcBlock.process (mctx);
    lowShelf.process (mctx);
    midPeak.process (mctx);
    highShelf.process (mctx);
    presenceShelf.process (mctx);
    if (! useNam && ! irLoaded.load())   // a loaded IR replaces the built-in cab voicing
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
        cabIR.process (fctx);

    // Chorus
    if (p.chorusOn->load() > 0.5f && chorusAmt > 0.001f)
        chorusFx.process (left, right, numSamples);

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

    // 6.5) Master EQ filters (v0.11, EQ view): at the fully-open ends of
    // their ranges they are skipped entirely, so older presets and states
    // pass through bit-identical.
    if (p.eqHp->load() > 10.5f)
        eqHpFilter.process (fctx);
    if (p.eqLp->load() < 19990.0f)
        eqLpFilter.process (fctx);

    // 7) Output
    outputGain.process (fctx);

    if (! stereoOut)
        for (int ch = 1; ch < numCh; ++ch)
            buffer.copyFrom (ch, 0, buffer, 0, 0, numSamples);

    outLevel.store (buffer.getMagnitude (0, numSamples));
}

//==============================================================================
void TLMAmpAudioProcessor::loadNamFile (const juce::File& file)
{
    lastNamFolder = file.getParentDirectory();
    apvts.state.setProperty ("namPath", file.getFullPathName(), nullptr);
    nam.loadAsync (file);
}

void TLMAmpAudioProcessor::clearNam()
{
    apvts.state.removeProperty ("namPath", nullptr);
    nam.clear();
}

void TLMAmpAudioProcessor::restoreNamFromState()
{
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

    // JUCE resamples the IR to the host sample rate; loading is message-thread only.
    cabIR.loadImpulseResponse (std::move (irBuf), irSampleRate,
                               juce::dsp::Convolution::Stereo::yes,
                               juce::dsp::Convolution::Trim::yes,
                               juce::dsp::Convolution::Normalise::yes);

    irName = file.getFileNameWithoutExtension();
    irPath = file.getFullPathName();
    irStatus = {};
    irLoaded = true;
    apvts.state.setProperty ("irPath", irPath, nullptr);
    updateLatency();
}

void TLMAmpAudioProcessor::clearIr()
{
    apvts.state.removeProperty ("irPath", nullptr);
    irLoaded = false;
    irName.clear();
    irPath.clear();
    irStatus.clear();
    updateLatency();   // the convolution itself is left loaded but bypassed (no realloc)
}

void TLMAmpAudioProcessor::restoreIrFromState()
{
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

void TLMAmpAudioProcessor::setPedalOrder (const std::array<int, 6>& order)
{
    // Ignore anything that is not a permutation of 0..5 (identity stays the fallback).
    if (isValidPedalOrder (order))
        pedalOrder = order;
}

void TLMAmpAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    apvts.state.setProperty ("headLock", headLock.load(), nullptr);
    apvts.state.setProperty ("pedalOrder", pedalOrderToString (pedalOrder), nullptr);          // v0.8: visual pedal order
    apvts.state.setProperty (TLMParams::ampLayoutKey, TLMParams::currentAmpLayout, nullptr);   // v0.6: mark the 3-head layout

    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void TLMAmpAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            headLock = (bool) apvts.state.getProperty ("headLock", false);
            if (apvts.state.hasProperty ("pedalOrder"))                                        // v0.8: visual pedal order
                pedalOrderFromString (apvts.state.getProperty ("pedalOrder").toString(), pedalOrder);
            migrateLegacyVoice();
            restoreNamFromState();
            restoreIrFromState();
        }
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

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TLMAmpAudioProcessor();
}
