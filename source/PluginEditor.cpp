#include "PluginEditor.h"

TLMAmpAudioProcessorEditor::TLMAmpAudioProcessorEditor (TLMAmpAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&laf);
    addAndMakeVisible (backdrop);

    // ---- amp head knobs --------------------------------------------------------------------------
    setupAmpKnob (inputKnob,    TLMParams::input,    inputAtt);
    setupAmpKnob (gainKnob,     TLMParams::gain,     gainAtt);
    setupAmpKnob (bassKnob,     TLMParams::bass,     bassAtt);
    setupAmpKnob (midKnob,      TLMParams::mid,      midAtt);
    setupAmpKnob (trebleKnob,   TLMParams::treble,   trebleAtt);
    setupAmpKnob (presenceKnob, TLMParams::presence, presenceAtt);
    setupAmpKnob (outputKnob,   TLMParams::output,   outputAtt);

    // 3-position voicing selector (Clean / Warm / Crunch)
    voiceKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    voiceKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    voiceKnob.setRotaryParameters (juce::degreesToRadians (300.0f), juce::degreesToRadians (420.0f), true);
    voiceKnob.setMouseDragSensitivity (60);
    addAndMakeVisible (voiceKnob);
    voiceAtt = std::make_unique<SliderAttachment> (processor.apvts, TLMParams::voice, voiceKnob);

    addAndMakeVisible (powerSwitch);
    powerAtt = std::make_unique<ButtonAttachment> (processor.apvts, TLMParams::power, powerSwitch);
    addAndMakeVisible (lamp);

    // ---- pedals ---------------------------------------------------------------------------------
    using Spec = PedalComponent::Spec;
    const std::vector<Spec> specs
    {
        { "Overdrive", "TLM  *  DRIVE", juce::Colour (0xff58b585), juce::Colour (0xff1f6a47), juce::Colour (0xff0e2a1c),
          TLMParams::driveOn, { TLMParams::drive, TLMParams::driveTone, TLMParams::driveLevel }, { "DRIVE", "TONE", "LEVEL" } },

        { "Sustain", "TLM  *  OPTICAL COMP", juce::Colour (0xff5b8fd6), juce::Colour (0xff1f4a8c), juce::Colour (0xfff2f6ff),
          TLMParams::compOn, { TLMParams::comp, TLMParams::compAttack, TLMParams::compLevel }, { "SUSTAIN", "ATTACK", "LEVEL" } },

        { "Chorus", "TLM  *  ANALOG CHORUS", juce::Colour (0xff4cc0c4), juce::Colour (0xff17747a), juce::Colour (0xff062b2d),
          TLMParams::chorusOn, { TLMParams::chorus, TLMParams::chorusRate, TLMParams::chorusDepth }, { "MIX", "RATE", "DEPTH" } },

        { "Echo", "TLM  *  TAPE-STYLE DELAY", juce::Colour (0xfff1e6c4), juce::Colour (0xffc9b684), juce::Colour (0xff3a2a10),
          TLMParams::delayOn, { TLMParams::dtime, TLMParams::dmix, TLMParams::dfb }, { "TIME", "MIX", "REPEATS" } },

        { "Reverb", "TLM  *  SPRING ROOM", juce::Colour (0xffcf5a4a), juce::Colour (0xff7e241a), juce::Colour (0xfffff0e0),
          TLMParams::reverbOn, { TLMParams::reverb, TLMParams::rsize, TLMParams::rdamp }, { "MIX", "SIZE", "DAMP" } }
    };

    for (auto& s : specs)
    {
        pedals.push_back (std::make_unique<PedalComponent> (processor.apvts, s, this));
        addAndMakeVisible (*pedals.back());
    }

    // ---- top bar: presets -----------------------------------------------------------------------
    for (auto* b : { &prevButton, &nextButton, &saveButton, &saveAsButton, &deleteButton, &namLoadButton, &namClearButton })
        addAndMakeVisible (b);
    addAndMakeVisible (presetBox);
    addAndMakeVisible (namLabel);

    presetBox.setTextWhenNothingSelected ("- INIT -");
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0 && idx < entries.size())
        {
            processor.getPresets().load (entries[idx]);
            syncPresetSelection();
        }
    };

    prevButton.onClick     = [this] { stepPreset (-1); };
    nextButton.onClick     = [this] { stepPreset (+1); };
    saveButton.onClick     = [this] { saveCurrent(); };
    saveAsButton.onClick   = [this] { saveAs(); };
    deleteButton.onClick   = [this] { deleteCurrent(); };

    // ---- top bar: NAM ---------------------------------------------------------------------------
    namLoadButton.onClick  = [this] { chooseNam(); };
    namClearButton.onClick = [this] { processor.clearNam(); };
    namLabel.setJustificationType (juce::Justification::centredLeft);
    namLabel.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::bold)));
    namLabel.setMinimumHorizontalScale (0.7f);
    namLabel.setBorderSize ({ 0, 8, 0, 8 });

    processor.getNam().addChangeListener (this);

    refreshPresetList();
    updateNamDisplay();

    setSize (AmpLayout::W, AmpLayout::H);
    startTimerHz (24);
}

TLMAmpAudioProcessorEditor::~TLMAmpAudioProcessorEditor()
{
    stopTimer();
    processor.getNam().removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void TLMAmpAudioProcessorEditor::setupAmpKnob (juce::Slider& s, const char* paramId, std::unique_ptr<SliderAttachment>& att)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    s.setPopupDisplayEnabled (true, true, this);
    addAndMakeVisible (s);
    att = std::make_unique<SliderAttachment> (processor.apvts, paramId, s);
}

void TLMAmpAudioProcessorEditor::resized()
{
    backdrop.setBounds (getLocalBounds());

    // amp knobs
    int col = 0;
    for (auto* k : { &inputKnob, &gainKnob, &bassKnob, &midKnob, &trebleKnob, &presenceKnob, &outputKnob, &voiceKnob })
    {
        const auto c = layout.colCentre (col++, AmpLayout::knobY);
        k->setBounds (juce::Rectangle<int> (68, 68).withCentre (c.toInt()));
    }

    powerSwitch.setBounds (juce::Rectangle<int> (36, 48).withCentre (layout.colCentre (8, 92.0f).toInt()));
    lamp.setBounds (juce::Rectangle<int> (56, 56).withCentre (layout.colCentre (8, 34.0f).toInt()));

    // pedals
    for (size_t i = 0; i < pedals.size(); ++i)
        pedals[i]->setBounds (AmpLayout::pedalX ((int) i), AmpLayout::pedalY, AmpLayout::pedalW, AmpLayout::pedalH);

    // top bar
    const int y = layout.bar.getY() + 12, h = 30;
    prevButton.setBounds (100, y, 24, h);
    presetBox.setBounds (128, y, 220, h);
    nextButton.setBounds (352, y, 24, h);
    saveButton.setBounds (384, y, 58, h);
    saveAsButton.setBounds (446, y, 70, h);
    deleteButton.setBounds (520, y, 58, h);

    namLoadButton.setBounds (668, y, 80, h);
    namLabel.setBounds (752, y, 196, h);
    namClearButton.setBounds (952, y, 36, h);
}

//==============================================================================
void TLMAmpAudioProcessorEditor::timerCallback()
{
    for (auto& p : pedals)
        p->pollLed();

    const bool on = processor.apvts.getRawParameterValue (TLMParams::power)->load() > 0.5f;
    const float meter = juce::jlimit (0.0f, 1.0f, processor.outLevel.load() * 1.6f);
    lamp.setLevel (on ? 0.4f + 0.6f * meter : 0.03f);
}

void TLMAmpAudioProcessorEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    updateNamDisplay();
}

void TLMAmpAudioProcessorEditor::updateNamDisplay()
{
    auto& nam = processor.getNam();
    namLabel.setText (nam.getDisplayText(), juce::dontSendNotification);
    namClearButton.setEnabled (nam.isLoaded() || processor.apvts.state.hasProperty ("namPath"));
}

//==============================================================================
// Presets
void TLMAmpAudioProcessorEditor::refreshPresetList()
{
    entries = processor.getPresets().list();
    presetBox.clear (juce::dontSendNotification);

    bool separatorAdded = false;
    for (int i = 0; i < entries.size(); ++i)
    {
        if (! entries[i].factory && ! separatorAdded)
        {
            presetBox.addSeparator();
            separatorAdded = true;
        }
        presetBox.addItem (entries[i].name, i + 1);
    }
    syncPresetSelection();
}

void TLMAmpAudioProcessorEditor::syncPresetSelection()
{
    const auto current = processor.getPresets().getCurrentName();
    int id = 0;
    for (int i = 0; i < entries.size(); ++i)
        if (entries[i].name == current)
            id = i + 1;

    presetBox.setSelectedId (id, juce::dontSendNotification);
    deleteButton.setEnabled (id > 0 && ! entries[id - 1].factory);
}

void TLMAmpAudioProcessorEditor::stepPreset (int direction)
{
    if (entries.isEmpty())
        return;

    const int current = presetBox.getSelectedId() - 1;
    const int next = current < 0 ? 0 : (current + direction + entries.size()) % entries.size();
    presetBox.setSelectedId (next + 1, juce::sendNotificationSync);
}

void TLMAmpAudioProcessorEditor::saveCurrent()
{
    auto& pm = processor.getPresets();
    const auto name = pm.getCurrentName();

    if (name.isNotEmpty() && pm.isUserPreset (name))
    {
        pm.save (name);          // overwrite your own preset with the current knob settings
        refreshPresetList();
    }
    else
    {
        saveAs();                // factory presets can't be overwritten
    }
}

void TLMAmpAudioProcessorEditor::saveAs()
{
    auto* w = new juce::AlertWindow ("Save preset", "Preset name:", juce::MessageBoxIconType::NoIcon, this);
    const auto cur = processor.getPresets().getCurrentName();
    w->addTextEditor ("name", cur.isNotEmpty() ? cur : juce::String ("My Preset"));
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    w->enterModalState (true,
        juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<TLMAmpAudioProcessorEditor> (this), w] (int result)
        {
            if (result != 1 || safe == nullptr)
                return;

            const auto name = w->getTextEditorContents ("name").trim();
            if (name.isNotEmpty())
                safe->commitSaveAs (name);
        }),
        true);
}

void TLMAmpAudioProcessorEditor::commitSaveAs (const juce::String& name)
{
    auto& pm = processor.getPresets();

    if (pm.isUserPreset (name) && name != pm.getCurrentName())
    {
        juce::AlertWindow::showAsync (
            juce::MessageBoxOptions::makeOptionsOkCancel (juce::MessageBoxIconType::QuestionIcon, "Overwrite preset?",
                                                          "\"" + name + "\" already exists.", "Overwrite", "Cancel", this),
            [safe = juce::Component::SafePointer<TLMAmpAudioProcessorEditor> (this), name] (int r)
            {
                if (r == 1 && safe != nullptr)
                {
                    safe->processor.getPresets().save (name);
                    safe->refreshPresetList();
                }
            });
        return;
    }

    pm.save (name);
    refreshPresetList();
}

void TLMAmpAudioProcessorEditor::deleteCurrent()
{
    const auto name = processor.getPresets().getCurrentName();
    if (name.isEmpty() || ! processor.getPresets().isUserPreset (name))
        return;

    juce::AlertWindow::showAsync (
        juce::MessageBoxOptions::makeOptionsOkCancel (juce::MessageBoxIconType::WarningIcon, "Delete preset",
                                                      "Move \"" + name + "\" to the Trash?", "Delete", "Cancel", this),
        [safe = juce::Component::SafePointer<TLMAmpAudioProcessorEditor> (this), name] (int r)
        {
            if (r == 1 && safe != nullptr)
            {
                safe->processor.getPresets().remove (name);
                safe->refreshPresetList();
            }
        });
}

//==============================================================================
// NAM models
void TLMAmpAudioProcessorEditor::chooseNam()
{
    namChooser = std::make_unique<juce::FileChooser> ("Choose a NAM model (.nam)", processor.getLastNamFolder(), "*.nam");

    namChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<TLMAmpAudioProcessorEditor> (this)] (const juce::FileChooser& fc)
        {
            if (safe == nullptr)
                return;

            const auto f = fc.getResult();
            if (f.existsAsFile())
                safe->processor.loadNamFile (f);
        });
}

bool TLMAmpAudioProcessorEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (f.endsWithIgnoreCase (".nam"))
            return true;
    return false;
}

void TLMAmpAudioProcessorEditor::filesDropped (const juce::StringArray& files, int, int)
{
    for (auto& f : files)
        if (f.endsWithIgnoreCase (".nam"))
        {
            processor.loadNamFile (juce::File (f));
            break;
        }
}
