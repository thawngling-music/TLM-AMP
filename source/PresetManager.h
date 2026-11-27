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
        // Amp head indices: 0 Clean Glass, 1 Warm Velvet, 2 Smooth Crunch, 3 Pearl Clean, 4 Plexi Drive, 5 Crimson Gain
        static const std::vector<Factory> presets
        {
            // ---------------- Thawng's R&B / neo-soul set ----------------
            { "Thawng Silk Clean", {
                { voice, 3 }, { gain, 2.5f }, { bass, 4.5f }, { mid, 4.5f }, { treble, 5.5f }, { presence, 5.0f },
                { compOn, 1 }, { comp, 3.5f }, { compAttack, 3.5f },
                { chorusOn, 1 }, { chorus, 2.0f }, { chorusRate, 2.0f }, { chorusDepth, 4.0f },
                { delayOn, 1 }, { dtime, 340 }, { dmix, 1.2f }, { dfb, 3.5f },
                { reverbOn, 1 }, { reverb, 3.0f }, { rsize, 4.0f } } },

            { "Thawng Midnight R&B", {
                { voice, 1 }, { gain, 3.0f }, { bass, 5.5f }, { mid, 4.5f }, { treble, 4.0f }, { presence, 3.5f },
                { compOn, 1 }, { comp, 4.0f },
                { chorusOn, 1 }, { chorus, 3.0f }, { chorusRate, 1.5f }, { chorusDepth, 5.0f },
                { delayOn, 1 }, { dtime, 420 }, { dmix, 2.0f }, { dfb, 4.5f },
                { reverbOn, 1 }, { reverb, 4.0f }, { rsize, 5.0f }, { rdamp, 6.5f } } },

            { "Thawng Neo-Soul Keys", {
                { voice, 0 }, { gain, 3.0f }, { bass, 4.5f }, { mid, 5.5f }, { treble, 5.0f }, { presence, 4.5f },
                { compOn, 1 }, { comp, 5.0f }, { compAttack, 4.0f }, { compLevel, 5.5f },
                { chorusOn, 1 }, { chorus, 4.0f }, { chorusRate, 2.5f }, { chorusDepth, 4.5f },
                { delayOn, 1 }, { dtime, 300 }, { dmix, 1.5f }, { dfb, 3.5f },
                { reverbOn, 1 }, { reverb, 3.5f } } },

            { "Thawng Slow Jam", {
                { voice, 1 }, { gain, 3.5f }, { bass, 5.5f }, { mid, 5.0f }, { treble, 4.0f }, { presence, 3.5f },
                { compOn, 1 }, { comp, 4.5f },
                { chorusOn, 1 }, { chorus, 2.5f }, { chorusRate, 1.0f },
                { delayOn, 1 }, { dtime, 480 }, { dmix, 2.5f }, { dfb, 5.0f },
                { reverbOn, 1 }, { reverb, 4.5f }, { rsize, 5.5f } } },

            { "Thawng Quiet Storm", {
                { voice, 0 }, { gain, 3.0f }, { bass, 5.0f }, { mid, 4.5f }, { treble, 4.5f }, { presence, 4.0f },
                { compOn, 1 }, { comp, 3.0f },
                { chorusOn, 1 }, { chorus, 3.5f }, { chorusRate, 1.2f }, { chorusDepth, 5.5f },
                { delayOn, 1 }, { dtime, 560 }, { dmix, 3.5f }, { dfb, 5.5f },
                { reverbOn, 1 }, { reverb, 5.5f }, { rsize, 6.5f }, { rdamp, 5.0f } } },

            { "Thawng Gospel Warm", {
                { voice, 1 }, { gain, 4.0f }, { bass, 5.5f }, { mid, 5.5f }, { treble, 4.0f }, { presence, 3.5f },
                { compOn, 1 }, { comp, 4.0f },
                { chorusOn, 0 },
                { delayOn, 1 }, { dtime, 380 }, { dmix, 1.0f }, { dfb, 3.0f },
                { reverbOn, 1 }, { reverb, 4.5f }, { rsize, 5.5f } } },

            { "Thawng Myanmar Love", {
                { voice, 3 }, { gain, 3.0f }, { bass, 4.5f }, { mid, 5.0f }, { treble, 5.0f }, { presence, 4.5f },
                { compOn, 1 }, { comp, 3.5f },
                { chorusOn, 1 }, { chorus, 3.0f }, { chorusRate, 1.8f }, { chorusDepth, 5.0f },
                { delayOn, 1 }, { dtime, 450 }, { dmix, 2.0f }, { dfb, 4.5f },
                { reverbOn, 1 }, { reverb, 5.0f }, { rsize, 6.0f }, { rdamp, 5.5f } } },

            { "Thawng Funk Chops", {
                { voice, 0 }, { gain, 2.5f }, { bass, 4.0f }, { mid, 6.0f }, { treble, 6.0f }, { presence, 5.5f },
                { compOn, 1 }, { comp, 6.0f }, { compAttack, 5.5f }, { compLevel, 5.5f },
                { chorusOn, 0 },
                { delayOn, 1 }, { dtime, 190 }, { dmix, 0.8f }, { dfb, 2.0f },
                { reverbOn, 1 }, { reverb, 1.5f }, { rsize, 2.5f } } },

            { "Thawng Smooth Lead", {
                { voice, 4 }, { gain, 3.5f }, { bass, 4.5f }, { mid, 6.0f }, { treble, 4.5f }, { presence, 4.0f },
                { driveOn, 1 }, { drive, 3.0f }, { driveTone, 4.5f }, { driveLevel, 5.5f },
                { compOn, 1 }, { comp, 4.0f },
                { chorusOn, 0 },
                { delayOn, 1 }, { dtime, 400 }, { dmix, 2.5f }, { dfb, 4.5f },
                { reverbOn, 1 }, { reverb, 4.0f }, { rsize, 5.0f } } },

            { "Thawng Soul Crunch", {
                { voice, 4 }, { gain, 2.5f }, { bass, 5.0f }, { mid, 5.5f }, { treble, 4.5f }, { presence, 4.0f },
                { compOn, 1 }, { comp, 2.5f },
                { chorusOn, 0 },
                { delayOn, 1 }, { dtime, 340 }, { dmix, 1.2f },
                { reverbOn, 1 }, { reverb, 3.0f } } },

            { "Thawng Blues Soul", {
                { voice, 2 }, { gain, 3.5f }, { bass, 5.0f }, { mid, 5.5f }, { treble, 4.0f }, { presence, 3.5f },
                { driveOn, 1 }, { drive, 5.0f }, { driveTone, 5.5f }, { driveLevel, 5.0f },
                { compOn, 0 },
                { chorusOn, 0 },
                { delayOn, 1 }, { dtime, 360 }, { dmix, 1.0f },
                { reverbOn, 1 }, { reverb, 3.5f } } },

            { "Thawng Rock Rhythm", {
                { voice, 5 }, { gain, 3.5f }, { bass, 5.0f }, { mid, 4.5f }, { treble, 5.5f }, { presence, 5.0f },
                { gateOn, 1 }, { gateThresh, 4.0f }, { gateRelease, 3.0f }, { gateDepth, 7.0f },
                { compOn, 0 }, { chorusOn, 0 },
                { delayOn, 0 },
                { reverbOn, 1 }, { reverb, 1.5f }, { rsize, 3.0f } } },

            { "Thawng Gain Solo", {
                { voice, 5 }, { gain, 5.5f }, { bass, 4.5f }, { mid, 6.0f }, { treble, 5.0f }, { presence, 4.5f },
                { gateOn, 1 }, { gateThresh, 4.5f }, { gateRelease, 3.5f }, { gateDepth, 7.5f },
                { driveOn, 1 }, { drive, 2.5f }, { driveTone, 5.0f }, { driveLevel, 5.0f },
                { compOn, 1 }, { comp, 3.0f },
                { chorusOn, 0 },
                { delayOn, 1 }, { dtime, 420 }, { dmix, 2.5f }, { dfb, 4.5f },
                { reverbOn, 1 }, { reverb, 3.5f }, { rsize, 5.0f } } },

            { "Thawng Dry DI", {
                { voice, 1 }, { gain, 3.5f },
                { compOn, 0 }, { chorusOn, 0 }, { delayOn, 0 }, { reverbOn, 0 } } },

            // ---------------- original v0.1 voicings ----------------
            { "Clean Glass", {
                { voice, 0 }, { gain, 2.5f }, { bass, 4.5f }, { mid, 5.0f }, { treble, 5.5f }, { presence, 5.0f },
                { compOn, 1 }, { comp, 3.0f },
                { chorusOn, 1 }, { chorus, 2.5f }, { chorusRate, 3.0f }, { chorusDepth, 4.0f },
                { delayOn, 1 }, { dtime, 360 }, { dmix, 1.5f }, { dfb, 4.0f },
                { reverbOn, 1 }, { reverb, 3.0f } } },

            { "Warm Velvet", {
                { voice, 1 }, { gain, 3.5f }, { bass, 5.0f }, { mid, 5.0f }, { treble, 4.5f }, { presence, 4.0f },
                { compOn, 1 }, { comp, 3.0f },
                { chorusOn, 1 }, { chorus, 2.0f },
                { delayOn, 1 }, { dmix, 1.5f },
                { reverbOn, 1 }, { reverb, 3.0f } } },

            { "Smooth Crunch", {
                { voice, 2 }, { gain, 4.5f }, { bass, 5.0f }, { mid, 5.5f }, { treble, 4.5f }, { presence, 4.0f },
                { compOn, 1 }, { comp, 2.0f },
                { chorusOn, 0 },
                { delayOn, 1 }, { dmix, 1.0f },
                { reverbOn, 1 }, { reverb, 2.5f } } },
        };
        return presets;
    }

    TLMAmpAudioProcessor& proc;
};
