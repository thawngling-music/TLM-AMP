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
        state.setProperty (TLMParams::ampLayoutKey, TLMParams::currentAmpLayout, nullptr);   // v0.6: this file uses the 3-head layout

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

        const bool ok = loadInternal (e);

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

        resetAllToDefaults();
        proc.apvts.replaceState (juce::ValueTree::fromXml (*xml));
        proc.apvts.state.setProperty ("presetName", e.name, nullptr);
        proc.migrateLegacyVoice();       // v0.6: pre-v0.6 preset files store a 6-head voice index
        proc.restoreNamFromState();
        return true;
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
    struct Factory { const char* name; Values values; };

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

            proc.clearNam();
            return;
        }
    }

    static const std::vector<Factory>& factoryPresets()
    {
        using namespace TLMParams;
        // Amp head indices (v0.6): 0 Clean Glass, 1 Warm Blend, 2 Crimson Gain.
        // Every preset is built on these three amps only. Parameters not listed
        // take the layout defaults (applyFactory resets first) - note the pedal
        // on-switches for comp/chorus/delay/reverb default to ON, so a preset
        // that wants a pedal off must say so explicitly.
        static const std::vector<Factory> presets
        {
            // ---------------- R&B ----------------
            { "Thawng Velvet", {   // Clean Glass: warm clean, light chorus
                { voice, 0 }, { gain, 3.0f }, { bass, 5.5f }, { mid, 5.0f }, { treble, 4.5f }, { presence, 4.0f },
                { compOn, 1 }, { comp, 3.5f }, { compAttack, 3.0f },
                { chorusOn, 1 }, { chorus, 2.0f }, { chorusRate, 2.0f }, { chorusDepth, 4.5f },
                { delayOn, 1 }, { dtime, 340 }, { dmix, 1.0f }, { dfb, 3.0f },
                { reverbOn, 1 }, { reverb, 3.0f }, { rsize, 4.0f } } },

            { "Midnight Soul", {   // Clean Glass: darker clean, comp on
                { voice, 0 }, { gain, 3.0f }, { bass, 6.0f }, { mid, 4.5f }, { treble, 3.5f }, { presence, 3.0f },
                { compOn, 1 }, { comp, 4.5f }, { compAttack, 3.5f },
                { chorusOn, 1 }, { chorus, 1.5f }, { chorusRate, 1.2f }, { chorusDepth, 4.0f },
                { delayOn, 1 }, { dtime, 420 }, { dmix, 1.5f }, { dfb, 4.0f },
                { reverbOn, 1 }, { reverb, 3.5f }, { rsize, 5.0f }, { rdamp, 7.0f } } },

            { "Smooth Gospel", {   // Clean Glass: bright clean, comp + light reverb
                { voice, 0 }, { gain, 3.5f }, { bass, 5.0f }, { mid, 5.5f }, { treble, 5.5f }, { presence, 5.0f },
                { compOn, 1 }, { comp, 4.0f },
                { chorusOn, 0 },
                { delayOn, 1 }, { dtime, 300 }, { dmix, 0.8f }, { dfb, 2.5f },
                { reverbOn, 1 }, { reverb, 2.5f }, { rsize, 4.0f } } },

            { "Warm Soul Drive", {   // Warm Blend: Mayer-style warm drive, comp on for sustain, light delay
                { voice, 1 }, { gain, 5.5f }, { bass, 5.0f }, { mid, 6.0f }, { treble, 4.5f }, { presence, 4.0f },
                { compOn, 1 }, { comp, 4.5f }, { compAttack, 3.0f }, { compLevel, 5.5f },
                { chorusOn, 0 },
                { delayOn, 1 }, { dtime, 380 }, { dmix, 1.8f }, { dfb, 3.5f },
                { reverbOn, 1 }, { reverb, 3.0f }, { rsize, 4.5f } } },

            { "Clean Funk", {   // Clean Glass: tight comp, no wet FX
                { voice, 0 }, { gain, 2.5f }, { bass, 4.0f }, { mid, 6.0f }, { treble, 6.0f }, { presence, 5.5f },
                { compOn, 1 }, { comp, 6.5f }, { compAttack, 6.0f }, { compLevel, 5.5f },
                { chorusOn, 0 },
                { delayOn, 0 },
                { reverbOn, 0 } } },

            // ---------------- Indie ----------------
            { "Indie Sky", {   // Clean Glass: chorus + reverb, spacious
                { voice, 0 }, { gain, 3.0f }, { bass, 4.5f }, { mid, 5.0f }, { treble, 5.5f }, { presence, 5.0f },
                { compOn, 1 }, { comp, 3.0f },
                { chorusOn, 1 }, { chorus, 3.5f }, { chorusRate, 2.5f }, { chorusDepth, 5.5f },
                { delayOn, 1 }, { dtime, 400 }, { dmix, 1.5f }, { dfb, 4.0f },
                { reverbOn, 1 }, { reverb, 5.0f }, { rsize, 6.5f }, { rdamp, 5.0f } } },

            { "Bedroom Pop", {   // Warm Blend: low gain, chorus, soft
                { voice, 1 }, { gain, 3.0f }, { bass, 5.0f }, { mid, 5.0f }, { treble, 4.5f }, { presence, 3.5f },
                { compOn, 1 }, { comp, 3.5f },
                { chorusOn, 1 }, { chorus, 3.0f }, { chorusRate, 1.8f }, { chorusDepth, 5.0f },
                { delayOn, 1 }, { dtime, 360 }, { dmix, 1.2f }, { dfb, 3.0f },
                { reverbOn, 1 }, { reverb, 4.0f }, { rsize, 5.5f }, { rdamp, 6.5f } } },

            { "Yangon Rain", {   // Clean Glass: delay + reverb ambient wash
                { voice, 0 }, { gain, 3.0f }, { bass, 5.0f }, { mid, 4.5f }, { treble, 4.5f }, { presence, 4.0f },
                { compOn, 1 }, { comp, 3.0f },
                { chorusOn, 1 }, { chorus, 2.0f }, { chorusRate, 1.0f }, { chorusDepth, 4.5f },
                { delayOn, 1 }, { dtime, 520 }, { dmix, 3.0f }, { dfb, 5.5f },
                { reverbOn, 1 }, { reverb, 5.5f }, { rsize, 7.0f }, { rdamp, 5.5f } } },

            { "Jangly Dream", {   // Clean Glass: bright and chorused
                { voice, 0 }, { gain, 3.0f }, { bass, 4.0f }, { mid, 5.5f }, { treble, 6.5f }, { presence, 6.0f },
                { compOn, 1 }, { comp, 3.5f }, { compAttack, 4.0f },
                { chorusOn, 1 }, { chorus, 3.0f }, { chorusRate, 3.0f }, { chorusDepth, 4.5f },
                { delayOn, 1 }, { dtime, 330 }, { dmix, 1.0f }, { dfb, 3.0f },
                { reverbOn, 1 }, { reverb, 3.5f }, { rsize, 4.5f } } },

            { "Indie Drive", {   // Warm Blend: mid gain, light delay
                { voice, 1 }, { gain, 6.0f }, { bass, 5.0f }, { mid, 5.5f }, { treble, 5.0f }, { presence, 4.5f },
                { compOn, 1 }, { comp, 3.0f },
                { chorusOn, 0 },
                { delayOn, 1 }, { dtime, 350 }, { dmix, 1.2f }, { dfb, 3.0f },
                { reverbOn, 1 }, { reverb, 2.5f }, { rsize, 4.0f } } },
        };
        return presets;
    }

    TLMAmpAudioProcessor& proc;
};
