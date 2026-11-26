#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "PresetManager.h"

namespace
{
    struct Voicing { float driveMul, bias, cabHz; };

    // 0 = Clean Glass, 1 = Warm Velvet, 2 = Smooth Crunch
    constexpr Voicing voicings[3] = {
        { 0.60f, 0.03f, 6800.0f },
        { 1.00f, 0.10f, 5200.0f },
        { 1.80f, 0.18f, 4600.0f }
    };

    // knob 0..10 (5 = flat) -> dB
    inline float knobToDb (float v, float dbPerStep) { return (v - 5.0f) * dbPerStep; }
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
    knob (TLMParams::input,    "Input",    5.0f);
    knob (TLMParams::gain,     "Gain",     3.5f);
    knob (TLMParams::bass,     "Bass",     5.0f);
    knob (TLMParams::mid,      "Mid",      5.0f);
    knob (TLMParams::treble,   "Treble",   4.5f);
    knob (TLMParams::presence, "Presence", 4.0f);
    knob (TLMParams::output,   "Output",   5.0f);

    params.push_back (std::make_unique<AudioParameterChoice> (
        ParameterID { TLMParams::voice, 1 }, "Voicing",
        StringArray { "Clean Glass", "Warm Velvet", "Smooth Crunch" }, 1));

    // Drive pedal
    sw   (TLMParams::driveOn,    "Drive On",    false);
    knob (TLMParams::drive,      "Drive",       4.0f);
    knob (TLMParams::driveTone,  "Drive Tone",  5.0f);
    knob (TLMParams::driveLevel, "Drive Level", 5.0f);

    // Comp pedal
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

    p.power    = get (TLMParams::power);    p.input    = get (TLMParams::input);
    p.gain     = get (TLMParams::gain);     p.voice    = get (TLMParams::voice);
    p.bass     = get (TLMParams::bass);     p.mid      = get (TLMParams::mid);
    p.treble   = get (TLMParams::treble);   p.presence = get (TLMParams::presence);
    p.output   = get (TLMParams::output);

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

    const auto numCh = (juce::uint32) juce::jmax (1, getTotalNumOutputChannels());
    juce::dsp::ProcessSpec spec { sr, (juce::uint32) samplesPerBlock, numCh };

    for (auto* g : { &inputGain, &compMakeup, &outputGain, &namInGain, &driveLevelGain })
    {
        g->prepare (spec);
        g->setRampDurationSeconds (0.05);
    }

    compressor.prepare (spec);
    compressor.setRelease (180.0f);

    for (auto* f : { &driveHP, &driveLP, &inputHP, &dcBlock, &lowShelf, &midPeak, &highShelf, &presenceShelf, &cabLP })
        f->prepare (spec);

    *driveHP.state = *Coeffs::makeHighPass (sr, 400.0f, 0.707f);   // pedal: only the upper band gets clipped
    *inputHP.state = *Coeffs::makeHighPass (sr, 85.0f, 0.707f);    // tightens low end before the preamp
    *dcBlock.state = *Coeffs::makeHighPass (sr, 20.0f, 0.707f);    // removes DC from the asymmetric shaper

    ampOS.initProcessing ((size_t) samplesPerBlock);
    ampOS.reset();
    driveOS.initProcessing ((size_t) samplesPerBlock);
    driveOS.reset();
    setLatencySamples (juce::roundToInt (ampOS.getLatencyInSamples() + driveOS.getLatencyInSamples()));

    driveScratch.setSize ((int) numCh, samplesPerBlock);

    chorusFx.prepare (spec);
    chorusFx.setCentreDelay (8.0f);
    chorusFx.setFeedback (0.0f);

    delay.setMaximumDelayInSamples ((int) (sr * 2.0));
    delay.prepare (spec);
    delay.reset();

    reverbFx.prepare (spec);

    ampDriveSmooth.reset (sr * 2.0, 0.05);
    ampDriveSmooth.setCurrentAndTargetValue (1.0f);
    driveKSmooth.reset (sr * 2.0, 0.05);
    driveKSmooth.setCurrentAndTargetValue (1.0f);
    delayTimeSmooth.reset (sr, 0.15);
    delayTimeSmooth.setCurrentAndTargetValue ((float) (sr * 0.36));

    delayFbState[0] = delayFbState[1] = 0.0f;
    lastBass = lastMid = lastTreble = lastPres = lastCab = lastDriveTone = 1e9f;   // force coefficient refresh

    nam.prepare (sr, samplesPerBlock);
    restoreNamFromState();
}

void TLMAmpAudioProcessor::updateParameters()
{
    const int v = juce::jlimit (0, 2, (int) p.voice->load());
    const auto& vo = voicings[v];

    inputGain.setGainDecibels  (knobToDb (p.input->load(),  2.4f));
    outputGain.setGainDecibels (knobToDb (p.output->load(), 2.4f));
    namInGain.setGainDecibels  ((p.gain->load() - 3.5f) * 2.4f);

    // Comp pedal: one knob controls threshold / ratio / makeup
    compAmt = p.comp->load() / 10.0f;
    compressor.setThreshold (-6.0f - compAmt * 26.0f);
    compressor.setRatio (2.0f + compAmt * 3.0f);
    compressor.setAttack (2.0f + p.compAttack->load() * 6.0f);
    compMakeup.setGainDecibels (compAmt * 7.0f + knobToDb (p.compLevel->load(), 1.5f));

    // Built-in preamp drive
    ampDriveSmooth.setTargetValue (vo.driveMul * (0.6f + p.gain->load() * 0.95f));
    driveBias = vo.bias;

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

    // Tone stack
    const float bassDb = knobToDb (p.bass->load(), 2.4f);
    const float midDb  = knobToDb (p.mid->load(), 2.0f);
    const float trebDb = knobToDb (p.treble->load(), 2.2f);
    const float presDb = knobToDb (p.presence->load(), 2.0f);

    if (changed (bassDb, lastBass))
        *lowShelf.state = *Coeffs::makeLowShelf (sampleRate, 110.0f, 0.7f, Decibels::decibelsToGain (bassDb));
    if (changed (midDb, lastMid))
        *midPeak.state = *Coeffs::makePeakFilter (sampleRate, 650.0f, 0.8f, Decibels::decibelsToGain (midDb));
    if (changed (trebDb, lastTreble))
        *highShelf.state = *Coeffs::makeHighShelf (sampleRate, 3200.0f, 0.7f, Decibels::decibelsToGain (trebDb));
    if (changed (presDb, lastPres))
        *presenceShelf.state = *Coeffs::makeHighShelf (sampleRate, 6000.0f, 0.7f, Decibels::decibelsToGain (presDb));
    if (changed (vo.cabHz, lastCab))
        *cabLP.state = *Coeffs::makeLowPass (sampleRate, vo.cabHz, 0.65f);   // simple cab-style roll-off

    // Chorus pedal
    chorusAmt = p.chorus->load() / 10.0f;
    chorusFx.setMix (chorusAmt * 0.6f);
    chorusFx.setRate (0.2f + p.chorusRate->load() * 0.3f);
    chorusFx.setDepth (juce::jlimit (0.0f, 1.0f, p.chorusDepth->load() / 10.0f * 0.6f));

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

void TLMAmpAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    if (numCh == 0 || numSamples == 0)
        return;

    if (p.power->load() < 0.5f)   // amp switched off: pass the signal straight through
    {
        outLevel.store (buffer.getMagnitude (0, numSamples));
        return;
    }

    updateParameters();

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> ctx (block);

    // 1) Input gain
    inputGain.process (ctx);

    // 2) Drive pedal (tube-screamer style: bass stays clean, upper band is clipped at 2x oversampling)
    if (p.driveOn->load() > 0.5f && numSamples <= driveScratch.getNumSamples() && numCh <= driveScratch.getNumChannels())
    {
        for (int ch = 0; ch < numCh; ++ch)
            driveScratch.copyFrom (ch, 0, buffer, ch, 0, numSamples);

        juce::dsp::AudioBlock<float> sb (driveScratch.getArrayOfWritePointers(), (size_t) numCh, (size_t) numSamples);
        juce::dsp::ProcessContextReplacing<float> sctx (sb);
        driveHP.process (sctx);

        auto up = driveOS.processSamplesUp (sb);
        const auto upSamples = up.getNumSamples();
        const auto upChannels = up.getNumChannels();
        for (size_t i = 0; i < upSamples; ++i)
        {
            const float k = driveKSmooth.getNextValue();
            const float makeup = 0.75f / std::sqrt (k);
            for (size_t ch = 0; ch < upChannels; ++ch)
            {
                auto* d = up.getChannelPointer (ch);
                d[i] = std::tanh (d[i] * k) * makeup;
            }
        }
        driveOS.processSamplesDown (sb);

        for (int ch = 0; ch < numCh; ++ch)
        {
            auto* o = buffer.getWritePointer (ch);
            const auto* c = driveScratch.getReadPointer (ch);
            for (int i = 0; i < numSamples; ++i)
                o[i] = c[i] + 0.35f * o[i];   // keep some unclipped low end
        }
        driveLP.process (ctx);
        driveLevelGain.process (ctx);
    }
    else
    {
        driveKSmooth.skip (numSamples * 2);
    }

    // 3) Comp pedal (optical-style)
    if (p.compOn->load() > 0.5f && compAmt > 0.001f)
    {
        compressor.process (ctx);
        compMakeup.process (ctx);
    }

    // 4) Amp: NAM model if one is loaded, otherwise the built-in tube-style preamp
    const bool useNam = nam.isLoaded();
    if (useNam)
    {
        auto* l = buffer.getWritePointer (0);
        if (numCh > 1)
        {
            const auto* r = buffer.getReadPointer (1);
            for (int i = 0; i < numSamples; ++i)
                l[i] = 0.5f * (l[i] + r[i]);
        }

        auto mono = block.getSingleChannelBlock (0);
        juce::dsp::ProcessContextReplacing<float> mctx (mono);
        namInGain.process (mctx);
        nam.process (l, numSamples);

        for (int ch = 1; ch < numCh; ++ch)
            buffer.copyFrom (ch, 0, buffer, 0, 0, numSamples);
    }
    else
    {
        inputHP.process (ctx);

        auto up = ampOS.processSamplesUp (block);
        const float tanhBias = std::tanh (driveBias);
        const auto upSamples = up.getNumSamples();
        const auto upChannels = up.getNumChannels();

        for (size_t i = 0; i < upSamples; ++i)
        {
            const float k = ampDriveSmooth.getNextValue();
            const float makeup = 0.9f / std::sqrt (k + 1e-4f);

            for (size_t ch = 0; ch < upChannels; ++ch)
            {
                auto* d = up.getChannelPointer (ch);
                d[i] = (std::tanh (d[i] * k + driveBias) - tanhBias) * makeup;   // asymmetric = even harmonics, warmth
            }
        }
        ampOS.processSamplesDown (block);
    }

    // 5) Tone stack (+ cab-style filter for the built-in amp only; NAM captures bring their own)
    dcBlock.process (ctx);
    lowShelf.process (ctx);
    midPeak.process (ctx);
    highShelf.process (ctx);
    presenceShelf.process (ctx);
    if (! useNam)
        cabLP.process (ctx);

    // 6) Chorus pedal
    if (p.chorusOn->load() > 0.5f && chorusAmt > 0.001f)
        chorusFx.process (ctx);

    // 7) Delay pedal
    if (p.delayOn->load() > 0.5f && delayMix > 0.001f)
    {
        const int chs = juce::jmin (numCh, 2);
        for (int i = 0; i < numSamples; ++i)
        {
            const float dTime = delayTimeSmooth.getNextValue();
            for (int ch = 0; ch < chs; ++ch)
            {
                auto* d = buffer.getWritePointer (ch);
                const float in = d[i];
                const float delayed = delay.popSample (ch, dTime, true);
                delayFbState[ch] += 0.35f * (delayed - delayFbState[ch]);   // darker repeats
                delay.pushSample (ch, in + delayFbState[ch] * delayFeedback);
                d[i] = in + delayed * delayMix * 0.8f;
            }
        }
    }
    else
    {
        delayTimeSmooth.skip (numSamples);
    }

    // 8) Reverb pedal
    if (p.reverbOn->load() > 0.5f && reverbAmt > 0.001f)
        reverbFx.process (ctx);

    // 9) Output
    outputGain.process (ctx);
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

juce::AudioProcessorEditor* TLMAmpAudioProcessor::createEditor()
{
    return new TLMAmpAudioProcessorEditor (*this);
}

void TLMAmpAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void TLMAmpAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            restoreNamFromState();
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TLMAmpAudioProcessor();
}
