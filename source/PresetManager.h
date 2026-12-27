#pragma once
#include "PluginProcessor.h"

// Factory presets live in code; user presets are .tlmpreset (XML) files in
//   macOS:   ~/Library/Application Support/TLM AMP/Presets
//   Windows: %APPDATA%\TLM AMP\Presets
// A preset stores every knob + switch, and the path of the NAM model (if one is loaded).
class PresetManager
{
public:
    struct Entry
    {
        juce::String name;
        bool factory = false;
        juce::File file;
        juce::StringArray tags;   // v0.17: preset browser tags (R&B / Indie / Clean / Drive / User)
    };

    explicit PresetManager (TLMAmpAudioProcessor& p) : proc (p)
    {
        folder().createDirectory();
    }

    static juce::File folder()
    {
        auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        base = base.getChildFile ("Application Support");
       #endif
        return base.getChildFile ("TLM AMP").getChildFile ("Presets");
    }

    juce::Array<Entry> list() const
    {
        juce::Array<Entry> out;
        for (auto& f : factoryPresets())
        {
            Entry e;
            e.name = f.name;
            e.factory = true;
            e.tags = juce::StringArray::fromTokens (f.tags, ",", "");
            out.add (e);
        }

        auto files = folder().findChildFiles (juce::File::findFiles, false, "*.tlmpreset");
        std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
                   { return a.getFileName().compareNatural (b.getFileName()) < 0; });

        for (auto& f : files)
        {
            Entry e;
            e.name = f.getFileNameWithoutExtension();
            e.factory = false;
            e.file = f;
            e.tags.add ("User");
            out.add (e);
        }
        return out;
    }

    juce::String getCurrentName() const
    {
        return proc.apvts.state.getProperty ("presetName").toString();
    }

    bool isUserPreset (const juce::String& name) const { return fileFor (name).existsAsFile(); }
    bool isFactoryName (const juce::String& name) const
    {
        for (auto& f : factoryPresets())
            if (name.equalsIgnoreCase (f.name))
                return true;
        return false;
    }

    // Returns the name it was saved under (empty on failure).
    juce::String save (juce::String name)
    {
        name = name.trim();
        if (name.isEmpty())
            return {};
        if (isFactoryName (name))
            name << " (mine)";

        folder().createDirectory();
        proc.apvts.state.setProperty ("presetName", name, nullptr);

        auto state = proc.apvts.copyState();
        state.removeProperty ("headLock", nullptr);       // the lock is a session setting, not part of a preset
        state.removeProperty ("windowScale", nullptr);    // v0.17.3: window size is a session setting too
        state.removeProperty ("inputCalibDb", nullptr);   // v0.17.5: input calibration belongs to the interface/guitar, not a preset
        state.removeProperty ("crimsonLegacy", nullptr);  // v0.17.5: Crimson voicing A/B is a session setting too
        state.removeProperty ("loudTrimDb", nullptr);     // v0.17.10: loudness trim is session-only, never baked into a preset
        // v0.17.15: corner INPUT/OUTPUT trims belong to the setup,
        // not the preset - remove their parameter nodes so a preset
        // file never carries them (head input/output stay).
        for (int i = state.getNumChildren(); --i >= 0;)
        {
            const auto id = state.getChild (i).getProperty ("id").toString();
            if (id == TLMParams::pluginInput || id == TLMParams::pluginOutput)
                state.removeChild (i, nullptr);
        }
        for (auto* k : { "tunerLive", "tunerSpeaker", "tunerRef", "tunerShowHz" })
            state.removeProperty (k, nullptr);             // v0.17.9: tuner prefs are session settings
        // NOTE: "factoryNam" IS kept - a preset that uses the bundled
        // Factory High Gain capture should recall it anywhere.
        state.setProperty (TLMParams::ampLayoutKey, TLMParams::currentAmpLayout, nullptr);   // v0.6: this file uses the 3-head layout
        state.setProperty ("eqLayout", 2, nullptr);   // v0.17.2: 8-band EQ layout

        if (auto xml = state.createXml())
            if (xml->writeTo (fileFor (name)))
                return name;

        return {};
    }

    bool load (const Entry& e)
    {
        // HEAD LOCK: remember the chosen amp head and put it back after the preset has been applied
        const bool lock = proc.isHeadLocked();
        const float keepHead = proc.apvts.getRawParameterValue (TLMParams::voice)->load();
        // v0.17.10: loudness match is a session setting - capture the
        // playing reference BEFORE the load and restore the toggle
        // after (factory reset / user preset must not flip it). The
        // preset's own OUTPUT trim is untouched; compensation is a
        // separate post-output trim on the processor.
        const bool keepLoudMatch = proc.isLoudMatchOn();
        // v0.17.15: corner trims survive every preset switch
        // (factory reset-to-defaults included) - capture + restore.
        const float keepPluginIn  = proc.getPluginInputDb();
        const float keepPluginOut = proc.getPluginOutputDb();
        proc.captureLoudnessReference();

        const bool ok = loadInternal (e);

        if (ok)
        {
            setParam (TLMParams::loudMatch, keepLoudMatch ? 1.0f : 0.0f);
            setParam (TLMParams::pluginInput, keepPluginIn);
            setParam (TLMParams::pluginOutput, keepPluginOut);
        }

        if (ok && lock)
        {
            setParam (TLMParams::voice, keepHead);
            proc.setHeadLock (true);
        }
        return ok;
    }

    bool loadInternal (const Entry& e)
    {
        if (e.factory)
        {
            applyFactory (e.name);
            proc.apvts.state.setProperty ("presetName", e.name, nullptr);
            return true;
        }

        auto xml = juce::XmlDocument::parse (e.file);
        if (xml == nullptr || ! xml->hasTagName (proc.apvts.state.getType()))
            return false;

        // v0.17.7: a user preset saved before cab_ir existed was
        // heard through the Modelled cab - keep it that way instead
        // of inheriting the new Darwin 2x12 default.
        bool presetHasCabIr = false;
        for (auto* child : xml->getChildIterator())
            if (child->getStringAttribute ("id") == TLMParams::cabIr)
                presetHasCabIr = true;
        resetAllToDefaults();
        proc.apvts.replaceState (juce::ValueTree::fromXml (*xml));
        if (! presetHasCabIr)
            setParam (TLMParams::cabIr, 0.0f);
        // Session settings survive preset loads (their live values are
        // on the processor, not in this tree); drop any copies a
        // hand-edited / future preset file might carry.
        proc.apvts.state.removeProperty ("inputCalibDb", nullptr);
        proc.apvts.state.removeProperty ("crimsonLegacy", nullptr);
        proc.apvts.state.removeProperty ("windowScale", nullptr);
        proc.apvts.state.removeProperty ("headLock", nullptr);
        proc.apvts.state.removeProperty ("loudTrimDb", nullptr);   // v0.17.10 session trim survives loads
        for (auto* k : { "tunerLive", "tunerSpeaker", "tunerRef", "tunerShowHz" })
            proc.apvts.state.removeProperty (k, nullptr);  // v0.17.9: tuner prefs survive preset loads
        proc.apvts.state.setProperty ("presetName", e.name, nullptr);
        proc.migrateLegacyVoice();       // v0.6: pre-v0.6 preset files store a 6-head voice index
        proc.migrateLegacyEq();          // v0.17.2: old 4-band EQ + HP/LP -> 8-band EQ
        proc.restoreNamFromState();
        proc.restoreIrFromState();
        proc.restoreRtnFromState();      // v0.17: capture models follow the preset
        return true;
    }

    // v0.17 favourites: a plain list beside the presets, so it survives
    // preset loads (which replace the APVTS state).
    juce::StringArray favourites() const
    {
        juce::StringArray out;
        auto f = folder().getChildFile ("favourites.txt");
        if (f.existsAsFile())
            out.addLines (f.loadFileAsString());
        out.removeEmptyStrings();
        return out;
    }

    bool isFavourite (const juce::String& name) const { return favourites().contains (name); }

    void toggleFavourite (const juce::String& name)
    {
        auto favs = favourites();
        if (favs.contains (name))
            favs.removeString (name);
        else
            favs.add (name);
        folder().createDirectory();
        folder().getChildFile ("favourites.txt").replaceWithText (favs.joinIntoString ("\n"));
    }

    bool remove (const juce::String& name)
    {
        const auto f = fileFor (name);
        const bool ok = f.existsAsFile() && f.moveToTrash();
        if (ok && getCurrentName() == name)
            proc.apvts.state.removeProperty ("presetName", nullptr);
        return ok;
    }

private:
    using Values = std::vector<std::pair<const char*, float>>;
    struct Factory { const char* name; const char* tags; Values values; };

    juce::File fileFor (const juce::String& name) const
    {
        return folder().getChildFile (juce::File::createLegalFileName (name.trim()) + ".tlmpreset");
    }

    void resetAllToDefaults()
    {
        for (auto* prm : proc.getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
                rp->setValueNotifyingHost (rp->getDefaultValue());
    }

    void setParam (const char* id, float plainValue)
    {
        if (auto* prm = proc.apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (plainValue));
    }

    void applyFactory (const juce::String& name)
    {
        for (auto& f : factoryPresets())
        {
            if (name != f.name)
                continue;

            resetAllToDefaults();

            for (auto& kv : f.values)
                setParam (kv.first, kv.second);

            proc.restoreIrFromState();   // v0.17.7: load this preset's factory IR now
            proc.clearNam();
            proc.clearRtn (0);
            proc.clearRtn (1);
            // v0.17.5: the Factory High Gain factory preset selects
            // the bundled capture instead of the built-in head.
            if (name == "Factory High Gain")
                proc.loadFactoryHighGain();
            return;
        }
    }

    static const std::vector<Factory>& factoryPresets()
    {
        using namespace TLMParams;
        // Amp head indices (v0.6): 0 Clean Glass, 1 Warm Blend, 2 Crimson Gain.
        // v0.17.7: every factory preset carries a fitting factory cab
        // IR + matching cab size (cabIr: 1 Darwin 1x12, 2 Darwin 2x12,
        // 4 Emerald 4x12, 5 Brutal 4x12; cabSize 0/1/2 = 1x12/2x12/4x12),
        // chosen after Sam's 2026-12-23 ear test. Output values are
        // per-preset loudness trims measured in the harness.
        // Every preset is built on these three amps only. Parameters not listed
        // take the layout defaults (applyFactory resets first) - note the pedal
        // on-switches for comp/chorus/delay/reverb default to ON, so a preset
        // that wants a pedal off must say so explicitly. v0.17.8 changed some
        // layout defaults to the signature-clean values; every preset below
        // already lists voice/gain/tone/output and the pedal settings it
        // uses, so preset sounds are unchanged (harness-checked).
        static const std::vector<Factory> presets
        {
            // v0.17.8 (Sam): Empty init preset, first in the list.
            // Factory presets are recalled by NAME (applyFactory matches
            // e.name), and no preset index is stored in state, so putting
            // Empty first cannot break existing preset recall. Clean
            // starting point: every pedal/FXS/EQ off, gate off (an init
            // preset should not chop quiet playing), neutral tone knobs,
            // Darwin 2x12 default IR; applyFactory also clears any
            // loaded NAM/RTN, and cabIr 2 replaces any user IR.
            { "Empty", "Clean", {
                { cabIr, 2 }, { cabSize, 1 },
                { voice, 0 }, { input, 5.0f }, { gain, 3.5f }, { bass, 5.0f }, { mid, 5.0f },
                { treble, 5.0f }, { presence, 5.0f }, { output, 5.0f }, { bright, 0 },
                { gateOn, 0 }, { driveOn, 0 }, { compOn, 0 }, { chorusOn, 0 },
                { delayOn, 0 }, { reverbOn, 0 }, { tremOn, 0 }, { springOn, 0 },
                { doublerOn, 0 }, { envOn, 0 }, { octOn, 0 },
                { hallOn, 0 }, { plateOn, 0 }, { wahOn, 0 }, { phaserOn, 0 },
                { flangerOn, 0 }, { pitchOn, 0 }, { velvetOn, 0 },
                { eq2On, 0 }, { pultOn, 0 }, { paraOn, 0 },
                { tubeAmt, 0.0f }, { warmthAmt, 0.0f },
                { micAType, 0 }, { micAPos, 2.0f }, { micADist, 2.0f }, { micALevel, 8.0f },
                { micBType, 1 }, { micBPos, 5.0f }, { micBDist, 3.0f }, { micBLevel, 0.0f },
                { roomSend, 0.0f } } },

            // ---------------- R&B ----------------
            { "Thawng Velvet", "R&B,Clean", {   // Clean Glass: warm clean, light chorus
                { cabIr, 2 }, { cabSize, 1 }, { output, 4.7f },
                { voice, 0 }, { gain, 3.0f }, { bass, 6.0f }, { mid, 5.0f }, { treble, 4.0f }, { presence, 4.0f },
                { compOn, 1 }, { comp, 3.5f }, { compAttack, 3.0f },
                { chorusOn, 1 }, { chorus, 2.0f }, { chorusRate, 2.0f }, { chorusDepth, 4.5f },
                { delayOn, 1 }, { dtime, 340 }, { dmix, 1.0f }, { dfb, 3.0f },
                { reverbOn, 1 }, { reverb, 3.0f }, { rsize, 4.0f } } },

            { "Midnight Soul", "R&B,Clean", {   // Clean Glass: darker clean, comp on
                { cabIr, 2 }, { cabSize, 1 }, { output, 5.0f },
                { voice, 0 }, { gain, 3.0f }, { bass, 6.5f }, { mid, 4.5f }, { treble, 3.0f }, { presence, 3.0f },
                { compOn, 1 }, { comp, 4.5f }, { compAttack, 3.5f },
                { chorusOn, 1 }, { chorus, 1.5f }, { chorusRate, 1.2f }, { chorusDepth, 4.0f },
                { delayOn, 1 }, { dtime, 420 }, { dmix, 1.5f }, { dfb, 4.0f },
                { reverbOn, 1 }, { reverb, 3.5f }, { rsize, 5.0f }, { rdamp, 7.0f } } },

            { "Smooth Gospel", "R&B,Clean", {   // Clean Glass: bright clean, comp + light reverb
                { cabIr, 1 }, { cabSize, 0 }, { output, 4.5f },
                { voice, 0 }, { gain, 3.5f }, { bass, 5.5f }, { mid, 5.5f }, { treble, 5.0f }, { presence, 5.0f },
                { compOn, 1 }, { comp, 4.0f },
                { chorusOn, 0 },
                { delayOn, 1 }, { dtime, 300 }, { dmix, 0.8f }, { dfb, 2.5f },
                { reverbOn, 1 }, { reverb, 2.5f }, { rsize, 4.0f } } },

            { "Warm Soul Drive", "R&B,Drive", {   // Warm Blend: Mayer-style warm drive, comp on for sustain, light delay
                { cabIr, 4 }, { cabSize, 2 }, { output, 2.5f },
                { voice, 1 }, { gain, 5.5f }, { bass, 5.5f }, { mid, 6.0f }, { treble, 4.0f }, { presence, 4.0f },
                { compOn, 1 }, { comp, 4.5f }, { compAttack, 3.0f }, { compLevel, 5.5f },
                { chorusOn, 0 },
                { delayOn, 1 }, { dtime, 380 }, { dmix, 1.8f }, { dfb, 3.5f },
                { reverbOn, 1 }, { reverb, 3.0f }, { rsize, 4.5f } } },

            { "Clean Funk", "R&B,Clean", {   // Clean Glass: tight comp, no wet FX
                { cabIr, 1 }, { cabSize, 0 }, { output, 6.2f },
                { voice, 0 }, { gain, 2.5f }, { bass, 4.5f }, { mid, 6.0f }, { treble, 5.5f }, { presence, 5.5f },
                { compOn, 1 }, { comp, 6.5f }, { compAttack, 6.0f }, { compLevel, 5.5f },
                { chorusOn, 0 },
                { delayOn, 0 },
                { reverbOn, 0 } } },

            // ---------------- Indie ----------------
            { "Indie Sky", "Indie,Clean", {   // Clean Glass: chorus + reverb, spacious
                { cabIr, 2 }, { cabSize, 1 }, { output, 4.7f },
                { voice, 0 }, { gain, 3.0f }, { bass, 5.0f }, { mid, 5.0f }, { treble, 5.0f }, { presence, 5.0f },
                { compOn, 1 }, { comp, 3.0f },
                { chorusOn, 1 }, { chorus, 3.5f }, { chorusRate, 2.5f }, { chorusDepth, 5.5f },
                { delayOn, 1 }, { dtime, 400 }, { dmix, 1.5f }, { dfb, 4.0f },
                { reverbOn, 1 }, { reverb, 5.0f }, { rsize, 6.5f }, { rdamp, 5.0f } } },

            { "Bedroom Pop", "Indie,Clean", {   // Warm Blend: low gain, chorus, soft
                { cabIr, 1 }, { cabSize, 0 }, { output, 4.3f },
                { voice, 1 }, { gain, 3.0f }, { bass, 5.5f }, { mid, 5.0f }, { treble, 4.0f }, { presence, 3.5f },
                { compOn, 1 }, { comp, 3.5f },
                { chorusOn, 1 }, { chorus, 3.0f }, { chorusRate, 1.8f }, { chorusDepth, 5.0f },
                { delayOn, 1 }, { dtime, 360 }, { dmix, 1.2f }, { dfb, 3.0f },
                { reverbOn, 1 }, { reverb, 4.0f }, { rsize, 5.5f }, { rdamp, 6.5f } } },

            { "Yangon Rain", "Indie,Clean", {   // Clean Glass: delay + reverb ambient wash
                { cabIr, 2 }, { cabSize, 1 }, { output, 4.8f },
                { voice, 0 }, { gain, 3.0f }, { bass, 5.5f }, { mid, 4.5f }, { treble, 4.0f }, { presence, 4.0f },
                { compOn, 1 }, { comp, 3.0f },
                { chorusOn, 1 }, { chorus, 2.0f }, { chorusRate, 1.0f }, { chorusDepth, 4.5f },
                { delayOn, 1 }, { dtime, 520 }, { dmix, 3.0f }, { dfb, 5.5f },
                { reverbOn, 1 }, { reverb, 5.5f }, { rsize, 7.0f }, { rdamp, 5.5f } } },

            { "Jangly Dream", "Indie,Clean", {   // Clean Glass: bright and chorused
                { cabIr, 1 }, { cabSize, 0 }, { output, 5.3f },
                { voice, 0 }, { gain, 3.0f }, { bass, 4.5f }, { mid, 5.5f }, { treble, 6.0f }, { presence, 6.0f },
                { compOn, 1 }, { comp, 3.5f }, { compAttack, 4.0f },
                { chorusOn, 1 }, { chorus, 3.0f }, { chorusRate, 3.0f }, { chorusDepth, 4.5f },
                { delayOn, 1 }, { dtime, 330 }, { dmix, 1.0f }, { dfb, 3.0f },
                { reverbOn, 1 }, { reverb, 3.5f }, { rsize, 4.5f } } },

            { "Indie Drive", "Indie,Drive", {   // Warm Blend: mid gain, light delay
                { cabIr, 4 }, { cabSize, 2 }, { output, 2.5f },
                { voice, 1 }, { gain, 6.0f }, { bass, 5.5f }, { mid, 5.5f }, { treble, 4.5f }, { presence, 4.5f },
                { compOn, 1 }, { comp, 3.0f },
                { chorusOn, 0 },
                { delayOn, 1 }, { dtime, 350 }, { dmix, 1.2f }, { dfb, 3.0f },
                { reverbOn, 1 }, { reverb, 2.5f }, { rsize, 4.0f } } },

            // ---------------- Signature (v0.17.14) ----------------
            // Approximations of Sam's own recorded guitar colours,
            // analysed from the full mixes (see README). Factory
            // top-level so they ship with the plugin; Sam's own
            // saved presets stay in the Mr Thawng submenu.
            { "Healing Signature", "Signature,Clean", {   // Cry Of Hope: wide ambient clean, sparse verse (0:20-0:50)
                { cabIr, 2 }, { cabSize, 1 }, { output, 4.8f },
                { voice, 0 }, { gain, 3.0f }, { bass, 5.0f }, { mid, 5.5f }, { treble, 4.5f }, { presence, 4.0f },
                { compOn, 1 }, { comp, 3.0f },
                { chorusOn, 1 }, { chorus, 2.0f }, { chorusRate, 1.2f }, { chorusDepth, 4.5f },
                { delayOn, 1 }, { dtime, 480 }, { dmix, 2.5f }, { dfb, 5.0f },
                { tremOn, 1 }, { tremRate, 3.0f }, { tremDepth, 2.5f },   // Sam: strum vibrato/tremolo vibe, tasteful
                { reverbOn, 1 }, { reverb, 5.5f }, { rsize, 7.0f }, { rdamp, 5.5f } } },

            { "Thu Signature", "Signature,Clean", {   // X-Boxin & Rachel: bright clean arpeggio intro (0:15-0:45)
                { cabIr, 1 }, { cabSize, 0 }, { output, 5.0f },
                { voice, 0 }, { gain, 2.8f }, { bass, 5.0f }, { mid, 5.5f }, { treble, 5.5f }, { presence, 5.5f },
                { compOn, 1 }, { comp, 3.5f }, { compAttack, 4.0f },
                { chorusOn, 1 }, { chorus, 2.5f }, { chorusRate, 2.0f }, { chorusDepth, 4.5f },
                { delayOn, 1 }, { dtime, 340 }, { dmix, 1.5f }, { dfb, 3.5f },
                { reverbOn, 1 }, { reverb, 3.5f }, { rsize, 5.0f } } },

            { "Suicide Love Signature", "Signature,Clean", {   // Yung Hugo: dark warm clean intro (0:00-0:15), narrow
                { cabIr, 2 }, { cabSize, 1 }, { output, 4.5f },
                { voice, 1 }, { gain, 3.8f }, { bass, 6.0f }, { mid, 5.0f }, { treble, 3.5f }, { presence, 3.0f },
                { compOn, 1 }, { comp, 4.0f },
                { chorusOn, 1 }, { chorus, 1.5f }, { chorusRate, 1.0f }, { chorusDepth, 4.0f },
                { delayOn, 1 }, { dtime, 380 }, { dmix, 1.2f }, { dfb, 3.0f },
                { reverbOn, 1 }, { reverb, 4.0f }, { rsize, 5.5f }, { rdamp, 7.0f } } },

            // ---------------- High gain (v0.17.5) ----------------
            { "Crimson Rhythm", "Drive", {   // Crimson Gain re-voice: tight rhythm, gate on (part of the feel)
                { cabIr, 5 }, { cabSize, 2 }, { output, 5.2f },
                { voice, 2 }, { gain, 6.0f }, { bass, 5.0f }, { mid, 4.5f }, { treble, 5.5f }, { presence, 5.0f },
                { gateOn, 1 }, { gateThresh, 5.0f }, { gateRelease, 3.0f }, { gateDepth, 7.0f },
                { compOn, 0 }, { chorusOn, 0 }, { delayOn, 0 }, { reverbOn, 1 }, { reverb, 1.5f }, { rsize, 3.0f } } },

            { "Factory High Gain", "Drive", {   // bundled factory capture (applyFactory selects it); gain = input trim into the snapshot
                { cabIr, 4 }, { cabSize, 2 }, { output, 4.7f },
                { voice, 2 }, { gain, 3.5f }, { bass, 5.0f }, { mid, 5.0f }, { treble, 5.0f }, { presence, 4.0f },
                { gateOn, 1 }, { gateThresh, 5.0f }, { gateRelease, 3.0f }, { gateDepth, 7.0f },
                { compOn, 0 }, { chorusOn, 0 }, { delayOn, 0 }, { reverbOn, 1 }, { reverb, 1.5f }, { rsize, 3.0f } } },
        };
        return presets;
    }

    TLMAmpAudioProcessor& proc;
};
