#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "NamEngine.h"

namespace TLMParams
{
    // Amp head
    inline constexpr const char* power    = "power";
    inline constexpr const char* input    = "input";
    inline constexpr const char* gain     = "gain";
    inline constexpr const char* voice    = "voice";
    inline constexpr const char* bass     = "bass";
    inline constexpr const char* mid      = "mid";
    inline constexpr const char* treble   = "treble";
    inline constexpr const char* presence = "presence";
    inline constexpr const char* output   = "output";

    // Drive pedal
    inline constexpr const char* driveOn    = "drive_on";
    inline constexpr const char* drive      = "drive";
    inline constexpr const char* driveTone  = "drive_tone";
    inline constexpr const char* driveLevel = "drive_level";

    // Comp pedal
    inline constexpr const char* compOn     = "comp_on";
    inline constexpr const char* comp       = "comp";
    inline constexpr const char* compAttack = "comp_attack";
    inline constexpr const char* compLevel  = "comp_level";

    // Chorus pedal
    inline constexpr const char* chorusOn    = "chorus_on";
    inline constexpr const char* chorus      = "chorus";
    inline constexpr const char* chorusRate  = "chorus_rate";
    inline constexpr const char* chorusDepth = "chorus_depth";

    // Delay pedal
    inline constexpr const char* delayOn = "delay_on";
    inline constexpr const char* dtime   = "dtime";
    inline constexpr const char* dmix    = "dmix";
    inline constexpr const char* dfb     = "dfb";

    // Reverb pedal
    inline constexpr const char* reverbOn = "reverb_on";
    inline constexpr const char* reverb   = "reverb";
    inline constexpr const char* rsize    = "rsize";
    inline constexpr const char* rdamp    = "rdamp";
}

class PresetManager;

class TLMAmpAudioProcessor : public juce::AudioProcessor
{
public:
    TLMAmpAudioProcessor();
    ~TLMAmpAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "TLM AMP"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // NAM model handling (message thread)
    void loadNamFile (const juce::File& file);
    void clearNam();
    void restoreNamFromState();
    NamEngine& getNam() { return nam; }
    juce::File getLastNamFolder() const { return lastNamFolder; }

    PresetManager& getPresets() { return *presets; }

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> outLevel { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void updateParameters();

    using Coeffs     = juce::dsp::IIR::Coefficients<float>;
    using Filter     = juce::dsp::IIR::Filter<float>;
    using Duplicator = juce::dsp::ProcessorDuplicator<Filter, Coeffs>;
    using Atom       = std::atomic<float>*;

    struct Ptrs
    {
        Atom power, input, gain, voice, bass, mid, treble, presence, output,
             driveOn, drive, driveTone, driveLevel,
             compOn, comp, compAttack, compLevel,
             chorusOn, chorus, chorusRate, chorusDepth,
             delayOn, dtime, dmix, dfb,
             reverbOn, reverb, rsize, rdamp;
    } p {};

    double sampleRate = 44100.0;

    NamEngine nam;
    std::unique_ptr<PresetManager> presets;
    juce::File lastNamFolder;

    // Signal chain
    juce::dsp::Gain<float> inputGain, compMakeup, outputGain, namInGain, driveLevelGain;
    juce::dsp::Compressor<float> compressor;
    Duplicator driveHP, driveLP, inputHP, dcBlock, lowShelf, midPeak, highShelf, presenceShelf, cabLP;
    juce::dsp::Oversampling<float> ampOS   { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR };
    juce::dsp::Oversampling<float> driveOS { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR };
    juce::dsp::Chorus<float> chorusFx;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delay { 4 };
    juce::dsp::Reverb reverbFx;
    juce::AudioBuffer<float> driveScratch;

    juce::SmoothedValue<float> ampDriveSmooth, driveKSmooth, delayTimeSmooth;
    float delayFbState[2] { 0.f, 0.f };

    float driveBias = 0.f;
    float chorusAmt = 0.f, delayMix = 0.f, delayFeedback = 0.38f, compAmt = 0.f, reverbAmt = 0.f;

    // Last-applied values so filter coefficients only update when something changes
    float lastBass = 1e9f, lastMid = 1e9f, lastTreble = 1e9f, lastPres = 1e9f, lastCab = 1e9f, lastDriveTone = 1e9f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TLMAmpAudioProcessor)
};
