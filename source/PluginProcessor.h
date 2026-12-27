#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include "NamEngine.h"
#include "ModChorus.h"
#include "TlmDsp17.h"
#include "RtNeuralEngine.h"
#include "TlmEq.h"   // v0.17.2: 8-band dynamic parametric EQ + analyser (own DSP)
#include "TlmFx10.h"   // v0.17.10: plate / velvet drive / power stage / loudness (own DSP)
#include "HallVerb.h"  // v0.17.10: HALL (vendored MIT core)
#include "DaisyFx.h"   // v0.17.10: autowah/phaser/flanger/pitch (vendored MIT core)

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

    // v0.17.15 (Sam, Neural-style): corner INPUT/OUTPUT are the
    // PLUGIN's own trims, fully separate from the amp head's
    // INPUT LVL / OUTPUT above. plugin_input (dB, -24..+24) trims
    // the interface signal at the very start of the chain, before
    // tuner tap / gate / pedals / head / NAM. plugin_output (dB,
    // -12..+12) is the final trim after cab/FX/EQ and after the
    // loudness-match measurement. Both default 0 dB, live in
    // plugin/project state, and are stripped from presets (they
    // belong to the setup, not the tone); head input/output stay
    // preset-owned exactly as before.
    inline constexpr const char* pluginInput  = "plugin_input";
    inline constexpr const char* pluginOutput = "plugin_output";

    // Bright switch (v0.16.2, the Fender-style UI update): a fixed
    // high-shelf sparkle on the tone-stack path, like the bright switch
    // on a silverface amp. Defaults OFF, and processBlock skips the
    // filter entirely while off - so every preset and state file written
    // before v0.16.2 sounds exactly as before.
    inline constexpr const char* bright   = "bright";

    // Master EQ filters (v0.11, EQ view): plain Hz parameters. The defaults
    // are the fully-open ends of each range (HP 10 Hz / LP 20 kHz), where
    // processBlock skips the filters entirely - so every preset and state
    // file written before v0.11 sounds exactly as before.
    inline constexpr const char* eqHp = "eq_hp";   // high-pass, 10..1000 Hz
    inline constexpr const char* eqLp = "eq_lp";   // low-pass, 1000..20000 Hz

    // Parametric EQ (v0.13, EQ view PARAMETRIC unit): four peaking bands in
    // the layout Sam approved from the John Mayer 3-in-1 - each band sweeps
    // a frequency and boosts/cuts +/-12 dB. The unit's side knobs are the
    // v0.11 eq_hp / eq_lp filters above. paraOn defaults OFF, so states and
    // presets written before v0.13 sound exactly as before.
    inline constexpr const char* paraOn    = "para_on";
    inline constexpr const char* paraFreq1 = "para_freq1";   // 20..200 Hz
    inline constexpr const char* paraFreq2 = "para_freq2";   // 100..1000 Hz
    inline constexpr const char* paraFreq3 = "para_freq3";   // 500..5000 Hz
    inline constexpr const char* paraFreq4 = "para_freq4";   // 2000..20000 Hz
    inline constexpr const char* paraGain1 = "para_gain1";   // -12..+12 dB
    inline constexpr const char* paraGain2 = "para_gain2";
    inline constexpr const char* paraGain3 = "para_gain3";
    inline constexpr const char* paraGain4 = "para_gain4";

    // Parametric EQ v2 (v0.17.2): 8-band dynamic EQ replacing the v0.13
    // four-band unit. The old para_*/eq_hp/eq_lp parameters stay in the
    // layout so old states/presets load; migrateLegacyEq() maps them onto
    // these bands once (state property "eqLayout" >= 2 marks done).
    inline constexpr const char* eq2On  = "eq2_on";
    inline constexpr const char* eq2Out = "eq2_out";   // output gain -18..+18 dB
    inline juce::String eq2Id (int band, const char* suffix)   // band 0..7
    {
        return "eq2_b" + juce::String (band + 1) + "_" + suffix;
    }

    // Pultec-style program EQ (v0.13, EQ view PULTEC unit): TLM's own
    // "Signature Program Equalizer" - low BOOST + ATTEN at one selected
    // frequency (the famous boost-and-cut low-end trick), high BOOST with a
    // BANDWIDTH control, high ATTEN on a selected shelf. pultOn defaults OFF.
    inline constexpr const char* pultOn        = "pult_on";
    inline constexpr const char* pultLowBoost  = "pult_low_boost";   // knob 0..10
    inline constexpr const char* pultLowAtten  = "pult_low_atten";   // knob 0..10
    inline constexpr const char* pultLowFreq   = "pult_low_freq";    // choice 20/30/60/100 CPS
    inline constexpr const char* pultHighBoost = "pult_high_boost";  // knob 0..10
    inline constexpr const char* pultBandwidth = "pult_bandwidth";   // knob 0..10 (sharp..broad)
    inline constexpr const char* pultHighFreq  = "pult_high_freq";   // choice 3/4/5/8/10/12/16 KCS
    inline constexpr const char* pultHighAtten = "pult_high_atten";  // knob 0..10
    inline constexpr const char* pultAttenSel  = "pult_atten_sel";   // choice 5/10/20 KCS

    // Cab mics (v0.13, CAB view): two EQ-modelled microphones in front of
    // the cab (one per speaker) plus a room send. Each mic has a type
    // (Dynamic 57 / Ribbon 160 / Condenser), a POSITION (centre..edge), a
    // DISTANCE and a LEVEL. Defaults: mic A up (level 8), mic B off, room
    // off - and with B and room at 0 the section still re-voices the cab
    // through mic A, which is the point of the view; presets written before
    // v0.13 get mic A at its defaults.
    inline constexpr const char* micAType  = "mic_a_type";
    inline constexpr const char* micAPos   = "mic_a_pos";
    inline constexpr const char* micADist  = "mic_a_dist";
    inline constexpr const char* micALevel = "mic_a_level";
    inline constexpr const char* micBType  = "mic_b_type";
    inline constexpr const char* micBPos   = "mic_b_pos";
    inline constexpr const char* micBDist  = "mic_b_dist";
    inline constexpr const char* micBLevel = "mic_b_level";
    inline constexpr const char* roomSend  = "room_send";
    // v0.17.6: cabinet size (0 = 1x12, 1 = 2x12 default, 2 = 4x12).
    // Modelled cabinet-body voicing; 2x12 is exactly the v0.17.5 sound.
    inline constexpr const char* cabSize   = "cab_size";
    // v0.17.6: factory cab IR choice (0 = Modelled; 1-3 Darwin's
    // Cat CC BY size set, 2 = Darwin 2x12 is the v0.17.7 default,
    // 4-5 Jester Dyne CC0 4x12 captures). Opt-in only.
    inline constexpr const char* cabIr     = "cab_ir";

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

    // --- v0.17 additions. Every new feature defaults OFF / neutral, so
    // presets and projects written before v0.17 sound as before wherever
    // the feature is additive. (The tone stack, oversampling and ADAA
    // changes are always-on engine upgrades - see FIX-NOTES.)
    inline constexpr const char* tremOn    = "trem_on";
    inline constexpr const char* tremRate  = "trem_rate";    // knob 0..10 -> 0.5..12 Hz
    inline constexpr const char* tremDepth = "trem_depth";   // knob 0..10
    inline constexpr const char* springOn  = "spring_on";
    inline constexpr const char* springMix = "spring_mix";   // knob 0..10
    inline constexpr const char* springHp  = "spring_hp";    // Hz 40..400, default 40 = fully open (v0.17.9)
    inline constexpr const char* springLp  = "spring_lp";    // Hz 2000..12000, default 12000 = fully open
    inline constexpr const char* tubeAmt   = "tube_amt";     // knob 0..10, default 0 = bypassed
    inline constexpr const char* warmthAmt = "warmth_amt";   // knob 0..10, default 0 = bypassed
    inline constexpr const char* rtnBlend  = "rtn_blend";    // knob 0..10, 0 = model A, 10 = model B

    // Doubler pedal (v0.17)
    inline constexpr const char* doublerOn     = "doubler_on";
    inline constexpr const char* doublerMix    = "doubler_mix";
    inline constexpr const char* doublerDetune = "doubler_detune";
    inline constexpr const char* doublerWidth  = "doubler_width";

    // Envelope filter pedal (v0.17)
    inline constexpr const char* envOn   = "env_on";
    inline constexpr const char* envSens = "env_sens";
    inline constexpr const char* envFreq = "env_freq";
    inline constexpr const char* envReso = "env_reso";

    // Octaver pedal (v0.17)
    inline constexpr const char* octOn    = "oct_on";
    inline constexpr const char* octMix   = "oct_mix";
    inline constexpr const char* octTone  = "oct_tone";
    inline constexpr const char* octLevel = "oct_level";

    // --- v0.17.10 additions. All default OFF / neutral (sag default is
    // a subtle 1.0 - see PluginProcessor.cpp; knob 0 = exact v0.17.9).
    inline constexpr const char* hallOn   = "hall_on";
    inline constexpr const char* hallMix  = "hall_mix";
    inline constexpr const char* hallSize = "hall_size";
    inline constexpr const char* hallDamp = "hall_damp";
    inline constexpr const char* plateOn   = "plate_on";
    inline constexpr const char* plateMix  = "plate_mix";
    inline constexpr const char* plateSize = "plate_size";
    inline constexpr const char* plateDamp = "plate_damp";
    inline constexpr const char* wahOn    = "wah_on";
    inline constexpr const char* wahSens  = "wah_sens";
    inline constexpr const char* wahRange = "wah_range";
    inline constexpr const char* wahMix   = "wah_mix";
    inline constexpr const char* phaserOn    = "phaser_on";
    inline constexpr const char* phaserRate  = "phaser_rate";
    inline constexpr const char* phaserDepth = "phaser_depth";
    inline constexpr const char* phaserFb    = "phaser_fb";
    inline constexpr const char* flangerOn    = "flanger_on";
    inline constexpr const char* flangerRate  = "flanger_rate";
    inline constexpr const char* flangerDepth = "flanger_depth";
    inline constexpr const char* flangerFb    = "flanger_fb";
    inline constexpr const char* pitchOn   = "pitch_on";
    inline constexpr const char* pitchSemi = "pitch_semi";   // -12..+12 semitones, default +12
    inline constexpr const char* pitchMix  = "pitch_mix";
    inline constexpr const char* pitchTone = "pitch_tone";
    inline constexpr const char* velvetOn    = "velvet_on";
    inline constexpr const char* velvetGain  = "velvet_gain";
    inline constexpr const char* velvetTone  = "velvet_tone";
    inline constexpr const char* velvetLevel = "velvet_level";
    inline constexpr const char* sagAmt    = "sag_amt";      // knob 0..10, default 1 (subtle), 0 = v0.17.9 exact
    inline constexpr const char* loudMatch = "loud_match";   // preset loudness match, default ON (session setting)

    // The three amp heads (v0.6 redesign: Sam's minimal line-up).
    //   0 Clean Glass - Fender-inspired clean, high headroom
    //   1 Warm Blend  - clean + overdrive parallel blend (the Gain knob sweeps the mix)
    //   2 Crimson Gain - high gain
    // v0.17.5 (DSP package). The editor About panel reads the CMake
    // project version (JucePlugin_VersionString); this constant is the
    // processor-side copy so DSP code / tests can name the version too.
    // Parent: bump CMakeLists project(TLMAmp VERSION 0.17.5) to match.
    inline constexpr const char* versionString = "0.17.10";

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
    bool acceptsMidi() const override { return true; }   // v0.17: MIDI Learn (CC only)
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

    // --- v0.17.5: bundled factory high-gain capture ("Factory High
    // Gain" in the UI - deliberately no amp-brand name). The model is
    // embedded with juce_add_binary_data (see DSP-NOTES.md for the
    // exact CMake snippet + licence/attribution); the parent build
    // defines TLM_HAS_FACTORY_NAM=1 once the resource is added.
    // Without the define, loadFactoryHighGain() fails gracefully and
    // everything else behaves exactly as v0.17.4. Selecting it is
    // stored as the "factoryNam" state property (NOT a file path), so
    // DAW projects and user presets recall it on any machine.
    // Editor hook: a "Factory High Gain" button/menu item calling
    // loadFactoryHighGain(), showing getNam().getDisplayText() (which
    // reads "FACTORY HIGH GAIN" while it is active); clearNam()
    // returns to the built-in amp as before.
    bool loadFactoryHighGain();
    bool isFactoryNamActive() const { return factoryNamActive.load(); }
    static bool isFactoryNamEmbedded()
    {
       #if defined (TLM_HAS_FACTORY_NAM) && TLM_HAS_FACTORY_NAM
        return true;
       #else
        return false;
       #endif
    }

    // --- v0.17.5: Crimson Gain voicing A/B. The re-voiced Crimson is
    // the default; the exact v0.17.4 voicing stays recoverable via
    // this session switch (Sam's condition: sound must not get
    // worse). Stored in plugin state ("crimsonLegacy"), stripped
    // from presets like windowScale - loading a preset never flips
    // it. Editor hook: SETTINGS toggle "Crimson Gain: v0.17.4
    // voicing" bound to set/isCrimsonLegacyVoicing().
    void setCrimsonLegacyVoicing (bool legacy) { crimsonLegacy.store (legacy); }
    bool isCrimsonLegacyVoicing() const { return crimsonLegacy.load(); }

    // --- v0.17.5: input calibration. A global trim (dB) at the very
    // input of the chain (before gate/drive/comp/amp/NAM, so every
    // head and capture sees the corrected level; the DI recorder
    // still taps the raw input). Default 0 dB = bit-identical to
    // v0.17.4. This is a property of Sam's interface/guitar, not of
    // a preset: stored in plugin state ("inputCalibDb"), stripped
    // from presets by PresetManager, and preset loads never change
    // it. Range is clamped to -24..+24 dB.
    // Editor wizard hooks: resetCalibPeak(), then have Sam play his
    // loudest hit; getCalibPeakDb() is the RAW (pre-trim) peak, and
    // getSuggestedCalibDb() returns the trim that would put that
    // peak at the target (default -12 dBFS, a healthy DI level for
    // the amp models). Apply with setInputCalibDb().
    void setInputCalibDb (float db);
    float getInputCalibDb() const { return inputCalibDb.load(); }
    // v0.17.15: corner trims. The calibration wizard now drives
    // plugin_input directly (one interface trim, visible on the
    // corner knob); inputCalibDb is legacy-only and migrated into
    // plugin_input on state load, then zeroed, so the two never
    // stack. getCalibPeakDb() is measured AFTER the corner trim.
    float getPluginInputDb() const;
    void setPluginInputDb (float db);
    float getPluginOutputDb() const;
    void resetCalibPeak() { calibPeakLinear.store (0.0f); }
    float getCalibPeakLinear() const { return calibPeakLinear.load(); }
    float getCalibPeakDb() const;
    float getSuggestedCalibDb (float targetPeakDb = -12.0f) const;

    // v0.6: if the current state came from a pre-v0.6 file (no ampLayout marker),
    // remap its stored 6-head voice index to the nearest of the 3 new heads.
    void migrateLegacyVoice();
    NamEngine& getNam() { return nam; }
    juce::File getLastNamFolder() const { return lastNamFolder; }

    // Cab IR handling (message thread). A loaded IR replaces the built-in cab voicing
    // network on the built-in path and is also applied on the NAM path (amp + IR cab).
    void loadIrFile (const juce::File& file);
    void clearIr();
    // v0.17.6 factory cab IRs (embedded, selected via cab_ir param).
    // Message thread only. Index 0 = Modelled (no factory IR).
    void applyCabIrSelection (int index);
    int getFactoryIrIndex() const { return factoryIrIndex; }
    void restoreIrFromState();
    bool isIrLoaded() const { return irLoaded.load(); }
    juce::String getIrDisplayText() const;
    juce::File getLastIrFolder() const { return lastIrFolder; }

    PresetManager& getPresets() { return *presets; }

    // --- v0.17: RTNeural capture models A/B (priority NAM > RTN > built-in).
    // Loader UI lives in SETTINGS, not the top bar (Sam removed the top-bar
    // loader in Dec for clutter). Paths persist as rtnPathA / rtnPathB.
    void loadRtnFile (int slot, const juce::File& file);
    void clearRtn (int slot);
    void restoreRtnFromState();
    RtNeuralEngine& getRtn (int slot) { return slot == 0 ? rtnA : rtnB; }
    juce::File getLastRtnFolder() const { return lastRtnFolder; }

    // --- v0.17: MIDI Learn. Right-click a knob in the editor, then move a
    // MIDI CC; the mapping persists in the "midiLearn" state property.
    void setMidiLearnTarget (const juce::String& paramId);
    void clearMidiLearn (const juce::String& paramId);
    int getMidiCcFor (const juce::String& paramId) const;
    juce::String getMidiLearnTarget() const { return midiLearnTarget; }

    // --- v0.17: standalone DI recorder (clean input to WAV). In a DAW the
    // editor hides it and explains; startDiRecording() also refuses there.
    bool startDiRecording();
    void stopDiRecording();
    bool isDiRecording() const { return diRecording.load(); }
    juce::String getDiStatus() const { return diStatus; }
    bool isStandalone() const { return wrapperType == wrapperType_Standalone; }

    // HEAD LOCK: while on, loading a preset keeps the amp head you chose instead of switching to the preset's head.
    // v0.17.2: map a pre-v0.17.2 state's old parametric EQ + master
    // HP/LP onto the new 8-band EQ (once, guarded by the eqLayout state
    // property). Called from setStateInformation and preset loading.
    void migrateLegacyEq();

    // v0.17.2 EQ display support for the editor (message thread).
    tlmeq::Analyser& getEqAnalyser (bool post) { return post ? eqAnalyserPost : eqAnalyserPre; }
    float getEqBandDynGainDb (int band) const
    {
        return (band >= 0 && band < 8) ? eqDynGainDb[(size_t) band].load() : 0.0f;
    }

    // --- v0.17.10 preset loudness match. K-weighted measurement of the
    // final output; on preset load the current slow loudness becomes
    // the reference and a post-output trim (clamped +/-8 dB, slewed,
    // only while playing) adapts the new preset toward it. No
    // reference (fresh instance / silence) = trim stays 0, so the
    // first preset always sounds exactly as saved. The trim is a
    // session value (state property "loudTrimDb", stripped from
    // presets); loud_match itself survives preset loads.
    void captureLoudnessReference();
    float getLoudTrimDb() const { return loudTrimDb.load(); }
    double getMeasuredLoudnessDb() const { return loudSlowDb.load(); }
    bool isLoudMatchOn() const;

    void setHeadLock (bool on) { headLock = on; }
    bool isHeadLocked() const { return headLock.load(); }

    // PEDAL ORDER (v0.8; five pedals since v0.17.1 - the gate moved to
    // the AMP view and doubler/env/octaver to the FXS view): the on-screen
    // order of the pedal units, as a permutation of the pedal indices
    // 0..4 (drive, comp, chorus, delay, reverb); pedalOrder[slot] = pedal
    // shown in that slot. VISUAL ONLY - the audio chain order is fixed
    // whatever order the pedals are displayed in. Persisted as the
    // "pedalOrder" state property; older six- and nine-pedal orders are
    // migrated by dropping the units that left the row, keeping the
    // relative order of the five that remain. Message thread only.
    std::array<int, 5> getPedalOrder() const { return pedalOrder; }
    void setPedalOrder (const std::array<int, 5>& order);

    // WINDOW SIZE (v0.17.3, Sam; default raised to 70% in v0.17.4):
    // the editor opens at one of four fixed scales of the 1280x880
    // design size - 30% / 50% / 70% / 100%, chosen in SETTINGS.
    // Default 70% for fresh installs and old states with no
    // saved size. Stored on the processor (like headLock) and written
    // to the plugin state as "windowScale", so it survives DAW
    // save/reopen; presets do NOT carry it (PresetManager strips it,
    // loading a preset never resizes the window). Message thread only.
    static constexpr double windowScales[4] = { 0.3, 0.5, 0.7, 1.0 };
    double getWindowScale() const { return windowScale; }
    void setWindowScale (double scale);   // snaps to the nearest step

    // Tuner (v0.17.9 Variant C): while capture is on, the raw input is
    // tapped into a ring buffer for the editor. Output mute is separate:
    // the editor mutes only while the tuner card is open with the speaker
    // toggle off and Live Tuner off. Live Tuner keeps capture running
    // (bottom-bar indicator) with sound passing.
    static constexpr int tunerBufSize = 8192;
    void setTunerOn (bool on) { tunerOn = on; }
    bool isTunerOn() const { return tunerOn.load(); }
    void setTunerMuted (bool m) { tunerMuted = m; }
    bool isTunerMuted() const { return tunerMuted.load(); }
    void setTunerLive (bool on) { tunerLive = on; }
    bool isTunerLive() const { return tunerLive.load(); }
    void setTunerSpeaker (bool on) { tunerSpeaker = on; }
    bool isTunerSpeaker() const { return tunerSpeaker.load(); }
    void setTunerRef (float r) { tunerRef = juce::jlimit (432.0f, 445.0f, r); }
    float getTunerRef() const { return tunerRef.load(); }
    void setTunerShowHz (bool h) { tunerShowHz = h; }
    bool isTunerShowHz() const { return tunerShowHz.load(); }
    double getCurrentSampleRate() const { return currentSR.load(); }
    void copyTunerSamples (float* dest, int n) const;

    juce::AudioProcessorValueTreeState apvts;
    // Combined (max-of-channels) levels for the slim monochrome
    // indicators beside the corner INPUT/OUTPUT knobs (Sam: no
    // L/R split). inLevel is calibrated, outLevel post-trim true.
    std::atomic<float> outLevel { 0.0f };
    std::atomic<float> inLevel { 0.0f };

    // v0.13: compressor gain reduction in dB (smoothed estimate measured
    // around the compressor in processBlock) for the pedal's LED meter row.
    std::atomic<float> compGrDb { 0.0f };
    std::atomic<float> compInDb { -60.0f };   // v0.14: comp input level (dB) for the pedal LED meter

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void updateParameters (int numSamples);
    void updateLatency();
    void captureTuner (const juce::AudioBuffer<float>& buffer);
    bool loadIrBuffer (juce::AudioBuffer<float>& irBuf, double irSampleRate,
                       const juce::String& name, float trimDb = 0.0f);   // shared IR conditioning
    void processGate (float* x, int numSamples);

    using Coeffs     = juce::dsp::IIR::Coefficients<float>;
    using Filter     = juce::dsp::IIR::Filter<float>;
    using Duplicator = juce::dsp::ProcessorDuplicator<Filter, Coeffs>;
    using Atom       = std::atomic<float>*;

    struct Ptrs
    {
        Atom power, stereo, input, gain, voice, bass, mid, treble, presence, output, bright, eqHp, eqLp,
             pluginInput, pluginOutput,
             paraOn, paraFreq1, paraFreq2, paraFreq3, paraFreq4, paraGain1, paraGain2, paraGain3, paraGain4,
             pultOn, pultLowBoost, pultLowAtten, pultLowFreq, pultHighBoost, pultBandwidth, pultHighFreq, pultHighAtten, pultAttenSel,
             micAType, micAPos, micADist, micALevel, micBType, micBPos, micBDist, micBLevel, roomSend, cabSize, cabIr,
             gateOn, gateThresh, gateRelease, gateDepth,
             driveOn, drive, driveTone, driveLevel,
             compOn, comp, compAttack, compLevel,
             chorusOn, chorus, chorusRate, chorusDepth,
             delayOn, dtime, dmix, dfb,
             reverbOn, reverb, rsize, rdamp,
             tremOn, tremRate, tremDepth, springOn, springMix, springHp, springLp, tubeAmt, warmthAmt, rtnBlend,
             doublerOn, doublerMix, doublerDetune, doublerWidth,
             envOn, envSens, envFreq, envReso,
             octOn, octMix, octTone, octLevel,
             hallOn, hallMix, hallSize, hallDamp,
             plateOn, plateMix, plateSize, plateDamp,
             wahOn, wahSens, wahRange, wahMix,
             phaserOn, phaserRate, phaserDepth, phaserFb,
             flangerOn, flangerRate, flangerDepth, flangerFb,
             pitchOn, pitchSemi, pitchMix, pitchTone,
             velvetOn, velvetGain, velvetTone, velvetLevel,
             sagAmt, loudMatch,
             eq2On, eq2Out;
        Atom eq2BandOn[8] {}, eq2Shape[8] {}, eq2Freq[8] {}, eq2Gain[8] {}, eq2Q[8] {},
             eq2Slope[8] {}, eq2DynThr[8] {}, eq2DynRange[8] {}, eq2Mode[8] {};
    } p {};

    double sampleRate = 44100.0;
    std::atomic<double> currentSR { 44100.0 };

    NamEngine nam;
    std::unique_ptr<PresetManager> presets;
    juce::File lastNamFolder, lastIrFolder;

    // Cab IR (v0.5): stereo convolution, fed from the mono amp signal duplicated to
    // both channels (see processBlock step 6). irStatus mirrors the NAM status text.
    tlm17::CabConvolver cabConv;   // v0.17: FFTConvolver partitioned convolution (zero added latency)
    juce::AudioFormatManager irFormats;
    std::atomic<bool> irLoaded { false };
    int factoryIrIndex = 0;        // v0.17.6: 0 = none/modelled, 1-5 factory IR
    double factoryIrLoadedAtRate = 0.0;
    juce::String irName, irPath, irStatus;
    int baseLatency = 0;   // oversampler latency; IR latency is added on top

    // Tuner tap
    std::atomic<bool> headLock { false };
    std::array<int, 5> pedalOrder { 0, 1, 2, 3, 4 };   // v0.17.1 visual pedal order (drive..reverb)
    double windowScale = 0.7;   // v0.17.4 editor size step (Sam's default: 70%)
    std::atomic<bool> tunerOn { false };
    std::atomic<bool> tunerMuted { false };    // v0.17.9: card open + speaker off + live off
    std::atomic<bool> tunerLive { false };     // v0.17.9: bottom-bar live indicator
    std::atomic<bool> tunerSpeaker { false };  // v0.17.9: speaker toggle on the tuner card
    std::atomic<float> tunerRef { 440.0f };    // v0.17.9: A4 reference 432..445
    std::atomic<bool> tunerShowHz { false };   // v0.17.9: Cents|Hz readout choice
    std::array<std::atomic<float>, tunerBufSize> tunerBuf {};
    std::atomic<int> tunerWrite { 0 };

    // Signal chain
    juce::dsp::Gain<float> inputGain, compMakeup, outputGain, namInGain, driveLevelGain;
    juce::dsp::Gain<float> pluginOutputGain;   // v0.17.15 corner OUTPUT final trim (ramped)
    juce::dsp::Compressor<float> compressor;
    Duplicator driveHP, driveLP, inputHP, dcBlock, lowShelf, midPeak, highShelf, presenceShelf;
    Duplicator brightShelf;   // v0.16.2: fixed bright-switch shelf (coefficients set in prepareToPlay)
    // built-in cab voicing network: HP -> body peak -> mid-dip -> presence peak -> 2 x LP (~24 dB/oct)
    Duplicator cabHP, cabBody, cabNotch, cabPres, cabLP, cabLP2;
    // v0.17.2 parametric EQ v2 (replaces the v0.13 four-band unit) +
    // pre/post spectrum analysers for its display.
    tlmeq::DynamicEq eq2;
    tlmeq::Analyser eqAnalyserPre, eqAnalyserPost;
    std::array<std::atomic<float>, 8> eqDynGainDb {};
    juce::AudioBuffer<float> eqMonoScratch;   // mono-mix tap for the analysers
    // v0.13 Pultec-style unit + cab section (all run on the stereo FX block)
    Duplicator pultLowBoostF, pultLowAttenF, pultLowDipF,        // Pultec: boost shelf, atten shelf, atten dip peak
               pultHighBoostF, pultHighAttenF;                   //         boost peak, atten shelf
    // v0.17.5: per mic: peak, low shelf, high shelf, distance LP,
    // distance proximity low shelf, distance HF shelf. The last two
    // are bypassed at the mic's default distance (A=2, B=3), where
    // the whole distance section is bit-identical to v0.17.4.
    Duplicator micAFilters[6], micBFilters[6];
    juce::dsp::Reverb roomFx;                                    // CAB view room send
    juce::dsp::Reverb distRoomFx;
    Duplicator distRoomLP;   // v0.17.5: darkens the distance-room send (far = darker, not brighter)                                // v0.17.5: distance room blend (far mics)
    juce::AudioBuffer<float> micScratchA, micScratchB;           // mic blend work buffers
    // v0.17.6 cabinet size: low shelf (body weight) -> peak (box
    // resonance / focused mids) -> high shelf (top darkness), run on
    // a scratch copy and crossfaded in by |morph-1|. At 2x12 the mix
    // is exactly 0, so the dry path is bit-identical to v0.17.5 and
    // the filter state stays warm for click-free switching.
    Duplicator cabSizeFilters[3];
    juce::AudioBuffer<float> cabSizeScratch;
    float cabSizeMorph = 1.0f;        // smoothed 0..2 (1 = 2x12)
    float lastCabSizeCoeff = 1e9f;
    juce::AudioBuffer<float> micRoomScratch;                     // v0.17.5: far-mic room send accumulation
    // v0.17.5 distance smoothing (no zipper): smoothed distance per
    // mic drives the LP/shelf coefficients and the direct/room gains.
    float micDistSmoothA = 2.0f, micDistSmoothB = 3.0f;
    float lastMicDistCoeffA = 1e9f, lastMicDistCoeffB = 1e9f;
    juce::SmoothedValue<float> micDirectGainA, micDirectGainB, micRoomGainA, micRoomGainB;
    int distRoomTailSamples = 0;   // lets the distance-room tail decay after returning to default
    // v0.17.5 Crimson-only extras (bypassed for Clean/Warm/legacy):
    Duplicator crimsonHP;        // second pre-distortion high-pass (steeper low cut)
    Duplicator crimsonDepth;     // post-stack depth/resonance peak (~95 Hz)
    bool crimsonNewActive = false;   // voice==Crimson && !legacy, set in updateParameters
    int lastToneStackMode = -1;      // 0 = classic values, 1 = Crimson values
    float crimPeakLpState = 0.0f, crimPeakLpCoef = 0.0f;   // interstage treble peaker (oversampled rate)
    double osRateHz = 192000.0;
    // v0.17.5 input calibration + factory capture + Crimson A/B state
    std::atomic<float> inputCalibDb { 0.0f };
    std::atomic<float> calibPeakLinear { 0.0f };
    juce::SmoothedValue<float> calibGainSmooth;
    std::atomic<bool> factoryNamActive { false };
    std::atomic<bool> crimsonLegacy { false };
    float compGrSmooth = 0.0f;
    float compInSmoothDb = -60.0f;                                   // gain-reduction meter smoothing (audio thread)
    // v0.17: Signalsmith FIR oversampling (amp 4x cascade, drive pedal 2x)
    tlm17::Oversampler ampOS, driveOS;
    int preparedMaxBlock = 512;
    // v0.17 ADAA waveshapers (own implementation, see TlmDsp17.h)
    tlm17::AdaaTanh adaaStage1, adaaStage2, adaaStage3, adaaDrive;
    // v0.17 WDF tone stack + Airwindows warmth/tube/spring + amp FX
    tlm17::ToneStack toneStack;
    tlm17::AirTube airTube;
    tlm17::AirWarm airWarm;
    tlm17::Tremolo tremFx;
    tlm17::AirVerbity springFx;
    // v0.17.1 FXS section (after EQ): env filter -> octaver -> doubler.
    // Env/octaver are mono algorithms, so the stereo block runs one
    // instance per channel.
    tlm17::Doubler doublerFx;
    // v0.17.9: ENV FILTER + OCTAVER removed (Sam) - their parameters stay
    // in the APVTS (hidden) so old presets/projects load cleanly, but no
    // audio runs through them any more.
    // v0.17.9 spring wet-path EQ: one HP + one LP biquad per channel,
    // bypassed individually at the fully-open defaults (bit-identical).
    Filter springHpL, springHpR, springLpL, springLpR;
    float lastSpringHp = 1e9f, lastSpringLp = 1e9f;
    juce::SmoothedValue<float> springHpSmooth, springLpSmooth;   // log-Hz smoothing, no zipper
    juce::AudioBuffer<float> rtnScratch, springScratchL, springScratchR, monoScratchR;
    float lastToneBass = 1e9f, lastToneMid = 1e9f, lastToneTreble = 1e9f;
    // v0.17 RTNeural models A/B
    RtNeuralEngine rtnA, rtnB;
    juce::File lastRtnFolder;
    // v0.17 MIDI Learn: cc number -> parameter id (message thread writes,
    // audio thread reads under the spin lock try-lock)
    mutable juce::SpinLock midiLock;
    std::array<juce::String, 128> midiCcMap;
    juce::String midiLearnTarget;
    // v0.17 DI recorder (standalone only)
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> diWriter;
    juce::TimeSliceThread diThread { "TLM DI Recorder" };
    std::atomic<bool> diRecording { false };
    juce::String diStatus;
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
    float lastPult[8] = { 1e9f, 1e9f, 1e9f, 1e9f, 1e9f, 1e9f, 1e9f, 1e9f };   // lowBoost, lowAtten, lowFreq, highBoost, bw, highFreq, highAtten, attenSel
    float lastMicA[2] = { 1e9f, 1e9f }, lastMicB[2] = { 1e9f, 1e9f };   // type, pos per mic (distance handled smoothed, v0.17.5)
    float lastBass = 1e9f, lastMid = 1e9f, lastTreble = 1e9f, lastPres = 1e9f, lastCab = 1e9f,
          lastDriveTone = 1e9f, lastHp = 1e9f, lastMidHz = 1e9f,
          lastCabBody = 1e9f, lastCabDip = 1e9f, lastCabPres = 1e9f;

    // v0.17.10 FX units + loudness match state
    tlm10::HallVerb hallFx;
    tlm10::PlateVerb plateFx;
    tlm10::AutoWahFx wahFx;
    tlm10::PhaserFx phaserFx;
    tlm10::FlangerFx flangerFx;
    tlm10::PitchFx pitchFx;
    tlm10::VelvetDrive velvetFx;
    tlm10::PowerStage powerStage;
    tlm10::LoudnessMeter loudMeter;
    juce::AudioBuffer<float> fxScratchL, fxScratchR;   // hall/plate wet sends
    std::atomic<float> loudTrimDb { 0.0f };
    std::atomic<double> loudSlowDb { -80.0 };
    double loudRefDb = -80.0;
    bool loudRefValid = false;
    bool loudAdapting = false;
    float loudTrimSmooth = 0.0f;      // audio-thread trim (dB), slewed
    int lastNamLatency = -1;          // latency re-report on model load

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TLMAmpAudioProcessor)
};
