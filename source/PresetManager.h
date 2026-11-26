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

        if (auto xml = proc.apvts.copyState().createXml())
            if (xml->writeTo (fileFor (name)))
                return name;

        return {};
    }

    bool load (const Entry& e)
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

            for (auto* prm : proc.getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
                    rp->setValueNotifyingHost (rp->getDefaultValue());

            for (auto& kv : f.values)
                setParam (kv.first, kv.second);

            proc.clearNam();
            return;
        }
    }

    static const std::vector<Factory>& factoryPresets()
    {
        using namespace TLMParams;
        static const std::vector<Factory> presets
        {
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

            { "Neo-Soul Lead", {
                { voice, 1 }, { gain, 5.0f }, { bass, 4.5f }, { mid, 6.0f }, { treble, 4.5f }, { presence, 4.5f },
                { driveOn, 1 }, { drive, 3.0f }, { driveTone, 4.5f }, { driveLevel, 5.5f },
                { compOn, 1 }, { comp, 4.5f },
                { chorusOn, 1 }, { chorus, 3.0f },
                { delayOn, 1 }, { dtime, 380 }, { dmix, 2.5f }, { dfb, 4.5f },
                { reverbOn, 1 }, { reverb, 4.0f } } },

            { "Ballad Ambient", {
                { voice, 0 }, { gain, 3.0f }, { bass, 5.0f }, { mid, 4.5f }, { treble, 5.0f }, { presence, 4.5f },
                { compOn, 1 }, { comp, 3.0f },
                { chorusOn, 1 }, { chorus, 3.0f }, { chorusRate, 1.5f },
                { delayOn, 1 }, { dtime, 520 }, { dmix, 3.5f }, { dfb, 5.5f },
                { reverbOn, 1 }, { reverb, 5.5f }, { rsize, 6.5f }, { rdamp, 5.0f } } },

            { "Blues Drive", {
                { voice, 2 }, { gain, 3.5f }, { bass, 5.0f }, { mid, 5.5f }, { treble, 4.0f }, { presence, 3.5f },
                { driveOn, 1 }, { drive, 5.5f }, { driveTone, 5.5f }, { driveLevel, 5.0f },
                { compOn, 0 },
                { chorusOn, 0 },
                { delayOn, 1 }, { dmix, 1.0f },
                { reverbOn, 1 }, { reverb, 2.5f } } },

            { "Dry Studio", {
                { voice, 1 }, { gain, 3.5f },
                { compOn, 0 }, { chorusOn, 0 }, { delayOn, 0 }, { reverbOn, 0 } } },
        };
        return presets;
    }

    TLMAmpAudioProcessor& proc;
};
