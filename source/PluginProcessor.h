#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include "NamEngine.h"
#include "ModChorus.h"

namespace TLMParams
{
    // Amp head
    inline constexpr const char* power    = "power";
    inline constexpr const char* stereo   = "stereo";     // true = stereo FX, false = mono
    inline constexpr const char* input    = "input";
    inline constexpr const char* gain     = "gain";
    inline constexpr const char* voice    = "voice";
    inline constexpr const char* bass     = "bass";
    inline constexpr const char* mid      = "mid";
    inline constexpr const char* treble   = "treble";
    inline constexpr const char* presence = "presence";
    inline constexpr const char* output   = "output";

    // Master EQ filters (v0.11, EQ view): plain Hz parameters. The defaults
    // are the fully-open ends of each range (HP 10 Hz / LP 20 kHz), where
    // processBlock skips the filters entirely - so every preset and state
    // file written before v0.11 sounds exactly as before.
    inline constexpr const char* eqHp = "eq_hp";   // high-pass, 10..1000 Hz
    inline constexpr const char* eqLp = "eq_lp";   // low-pass, 1000..20000 Hz

    // Gate pedal
    inline constexpr const char* gateOn      = "gate_on";
    inline constexpr const char* gateThresh  = "gate_thresh";
    inline constexpr const char* gateRelease = "gate_release";
    inline constexpr const char* gateDepth   = "gate_depth";

    // Drive pedal
    inline constexpr const char* driveOn    = "drive_on";
    inline constexpr const char* drive      = "drive";
    inline constexpr const char* driveTone  = "drive_tone";
    inline constexpr const char* driveLevel = "drive_level";

    // Compressor pedal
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

    // The three amp heads (v0.6 redesign: Sam's minimal line-up).
    //   0 Clean Glass - Fender-inspired clean, high headroom
    //   1 Warm Blend  - clean + overdrive parallel blend (the Gain knob sweeps the mix)
    //   2 Crimson Gain - high gain
    inline constexpr int numAmpModels = 3;
    inline constexpr const char* ampModelNames[numAmpModels] =
        { "Clean Glass", "Warm Blend", "Crimson Gain" };

    // --- v0.6 amp-layout migration -------------------------------------------------
    // State and user-preset files written by v0.5 and earlier store a SIX-head voice
    // index. Files written by v0.6+ carry the "ampLayout" state property below; any
    // file without it is legacy and its voice index is remapped on load. (Without the
    // marker, a new file's index 2 = Crimson Gain would be mistaken for the old
    // index 2 = Smooth Crunch and remapped away.)
    inline constexpr const char* ampLayoutKey = "ampLayout";
    inline constexpr int currentAmpLayout = 6;

    // old (6-head) -> new (3-head):
    //   Clean Glass 0 -> 0, Warm Velvet 1 -> 1, Smooth Crunch 2 -> 1,
    //   Pearl Clean 3 -> 0, Plexi Drive 4 -> 1, Crimson Gain 5 -> 2
    inline int remapLegacyVoiceIndex (int v)
    {
        static constexpr int map[6] = { 0, 1, 1, 0, 1, 2 };
        return (v >= 0 && v < 6) ? map[v] : (v < 0 ? 0 : numAmpModels - 1);
    }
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

    // v0.6: if the current state came from a pre-v0.6 file (no ampLayout marker),
    // remap its stored 6-head voice index to the nearest of the 3 new heads.
    void migrateLegacyVoice();
    NamEngine& getNam() { return nam; }
    juce::File getLastNamFolder() const { return lastNamFolder; }

    // Cab IR handling (message thread). A loaded IR replaces the built-in cab voicing
    // network on the built-in path and is also applied on the NAM path (amp + IR cab).
    void loadIrFile (const juce::File& file);
    void clearIr();
    void restoreIrFromState();
    bool isIrLoaded() const { return irLoaded.load(); }
    juce::String getIrDisplayText() const;
    juce::File getLastIrFolder() const { return lastIrFolder; }

    PresetManager& getPresets() { return *presets; }

    // HEAD LOCK: while on, loading a preset keeps the amp head you chose instead of switching to the preset's head.
    void setHeadLock (bool on) { headLock = on; }
    bool isHeadLocked() const { return headLock.load(); }

    // PEDAL ORDER (v0.8): the on-screen order of the six pedal units, as a
    // permutation of the pedal indices 0..5 (gate, drive, comp, chorus, delay,
    // reverb); pedalOrder[slot] = pedal shown in that slot. VISUAL ONLY - the
    // audio chain order is fixed (gate -> drive -> comp -> chorus -> delay ->
    // reverb) whatever order the pedals are displayed in. Persisted as the
    // "pedalOrder" state property. Message thread only (editor + state I/O).
    std::array<int, 6> getPedalOrder() const { return pedalOrder; }
    void setPedalOrder (const std::array<int, 6>& order);

    // Tuner: while on, the output is muted and the raw input is tapped into a ring buffer for the editor.
    static constexpr int tunerBufSize = 8192;
    void setTunerOn (bool on) { tunerOn = on; }
    bool isTunerOn() const { return tunerOn.load(); }
    double getCurrentSampleRate() const { return currentSR.load(); }
    void copyTunerSamples (float* dest, int n) const;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> outLevel { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void updateParameters();
    void updateLatency();
    void captureTuner (const juce::AudioBuffer<float>& buffer);
    void processGate (float* x, int numSamples);

    using Coeffs     = juce::dsp::IIR::Coefficients<float>;
    using Filter     = juce::dsp::IIR::Filter<float>;
    using Duplicator = juce::dsp::ProcessorDuplicator<Filter, Coeffs>;
    using Atom       = std::atomic<float>*;

    struct Ptrs
    {
        Atom power, stereo, input, gain, voice, bass, mid, treble, presence, output, eqHp, eqLp,
             gateOn, gateThresh, gateRelease, gateDepth,
             driveOn, drive, driveTone, driveLevel,
             compOn, comp, compAttack, compLevel,
             chorusOn, chorus, chorusRate, chorusDepth,
             delayOn, dtime, dmix, dfb,
             reverbOn, reverb, rsize, rdamp;
    } p {};

    double sampleRate = 44100.0;
    std::atomic<double> currentSR { 44100.0 };

    NamEngine nam;
    std::unique_ptr<PresetManager> presets;
    juce::File lastNamFolder, lastIrFolder;

    // Cab IR (v0.5): stereo convolution, fed from the mono amp signal duplicated to
    // both channels (see processBlock step 6). irStatus mirrors the NAM status text.
    juce::dsp::Convolution cabIR;
    juce::AudioFormatManager irFormats;
    std::atomic<bool> irLoaded { false };
    juce::String irName, irPath, irStatus;
    int baseLatency = 0;   // oversampler latency; IR latency is added on top

    // Tuner tap
    std::atomic<bool> headLock { false };
    std::array<int, 6> pedalOrder { 0, 1, 2, 3, 4, 5 };   // v0.8 visual pedal order (see getPedalOrder)
    std::atomic<bool> tunerOn { false };
    std::array<std::atomic<float>, tunerBufSize> tunerBuf {};
    std::atomic<int> tunerWrite { 0 };

    // Signal chain
    juce::dsp::Gain<float> inputGain, compMakeup, outputGain, namInGain, driveLevelGain;
    juce::dsp::Compressor<float> compressor;
    Duplicator driveHP, driveLP, inputHP, dcBlock, lowShelf, midPeak, highShelf, presenceShelf;
    // built-in cab voicing network: HP -> body peak -> mid-dip -> presence peak -> 2 x LP (~24 dB/oct)
    Duplicator cabHP, cabBody, cabNotch, cabPres, cabLP, cabLP2;
    // master EQ filters (v0.11): run on the stereo FX block, after reverb, before the output gain
    Duplicator eqHpFilter, eqLpFilter;
    juce::dsp::Oversampling<float> ampOS   { 2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR };   // 4x (amp only)
    juce::dsp::Oversampling<float> driveOS { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR };
    ModChorus chorusFx;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delay { 4 };
    juce::dsp::Reverb reverbFx;
    juce::AudioBuffer<float> driveScratch;

    juce::SmoothedValue<float> ampDriveSmooth, driveKSmooth, delayTimeSmooth;
    float delayFbState[2] { 0.f, 0.f };

    // per-block values derived from the knobs
    float driveBias = 0.f, ampStage2 = 0.f, ampSag = 0.f, voiceTrimDb = 0.f;

    // Warm Blend (amp 1): blendMix is the driven path's share of the parallel
    // clean/drive mix (0..1), derived per block from the Gain knob in updateParameters().
    bool blendActive = false;
    float blendMix = 0.0f;

    // 3-stage preamp state. All of it runs at the oversampled rate (4x host rate) inside the amp loop.
    float stage12HpState = 0.f, stage12LpState = 0.f, stage23HpState = 0.f, stage23LpState = 0.f;
    float stage12HpCoef = 0.f, stage12LpCoef = 0.f, stage23HpCoef = 0.f, stage23LpCoef = 0.f;
    float sagEnv = 0.f, sagAttackCoef = 0.f, sagReleaseCoef = 0.f;
    float chorusAmt = 0.f, delayMix = 0.f, delayFeedback = 0.38f, compAmt = 0.f, reverbAmt = 0.f;

    // noise gate
    float gateEnv = 0.f, gateGain = 1.f;
    int gateHold = 0, gateHoldSamples = 0;
    bool gateOpen = true;
    float gateOpenThr = 0.001f, gateCloseThr = 0.0006f, gateFloor = 0.001f;
    float gateAtkCoef = 0.1f, gateRelCoef = 0.001f, gateEnvDecay = 0.999f;

    // Last-applied values so filter coefficients only update when something changes
    float lastEqHp = 1e9f, lastEqLp = 1e9f;
    float lastBass = 1e9f, lastMid = 1e9f, lastTreble = 1e9f, lastPres = 1e9f, lastCab = 1e9f,
          lastDriveTone = 1e9f, lastHp = 1e9f, lastMidHz = 1e9f,
          lastCabBody = 1e9f, lastCabDip = 1e9f, lastCabPres = 1e9f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TLMAmpAudioProcessor)
};
