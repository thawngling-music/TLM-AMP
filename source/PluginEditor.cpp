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

    // amp-head selector knob (3 positions since v0.6)
    voiceKnob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    voiceKnob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    voiceKnob.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    voiceKnob.setMouseDragSensitivity (90);
    addAndMakeVisible (voiceKnob);
    voiceAtt = std::make_unique<SliderAttachment> (processor.apvts, TLMParams::voice, voiceKnob);

    ampNameLabel.setJustificationType (juce::Justification::centred);
    ampNameLabel.setFont (TLMLookAndFeel::makeFont (11.0f, true, 0.12f));
    ampNameLabel.setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    ampNameLabel.setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    ampNameLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (ampNameLabel);

    addAndMakeVisible (powerSwitch);
    powerAtt = std::make_unique<ButtonAttachment> (processor.apvts, TLMParams::power, powerSwitch);
    addAndMakeVisible (lamp);

    // ---- amp-head chooser strip: pick any head directly, no preset needed ------------------------
    for (size_t i = 0; i < headButtons.size(); ++i)
    {
        headButtons[i].setButtonText (juce::String (TLMParams::ampModelNames[i]).toUpperCase());
        headButtons[i].onClick = [this, i] { selectHead ((int) i); };
        addAndMakeVisible (headButtons[i]);
    }
    lockButton.setClickingTogglesState (true);
    lockButton.onClick = [this] { processor.setHeadLock (lockButton.getToggleState()); };
    addAndMakeVisible (lockButton);

    // ---- pedals ---------------------------------------------------------------------------------
    using Spec = PedalComponent::Spec;
    // v0.7: brushed-metal enclosure colours + a bold name band per pedal
    // (body top, body bottom, lettering, band, band lettering)
    const std::vector<Spec> specs
    {
        { "Noise Gate", "TLM  *  SILENCER", juce::Colour (0xffa7adb6), juce::Colour (0xff5b6068), juce::Colour (0xff14161a),
          juce::Colour (0xff22252a), juce::Colour (0xfff2f0e6),
          TLMParams::gateOn, { TLMParams::gateThresh, TLMParams::gateRelease, TLMParams::gateDepth }, { "THRESH", "RELEASE", "DEPTH" } },

        { "Overdrive", "TLM  *  DRIVE", juce::Colour (0xff55b183), juce::Colour (0xff1a5c3b), juce::Colour (0xffeaf7ee),
          juce::Colour (0xff0c2f1f), juce::Colour (0xffd9f2e2),
          TLMParams::driveOn, { TLMParams::drive, TLMParams::driveTone, TLMParams::driveLevel }, { "DRIVE", "TONE", "LEVEL" } },

        { "Compressor", "TLM  *  OPTICAL COMP", juce::Colour (0xffeceef2), juce::Colour (0xffb2b8c2), juce::Colour (0xff1d2126),
          juce::Colour (0xff1f4a8c), juce::Colour (0xffffffff),
          TLMParams::compOn, { TLMParams::comp, TLMParams::compAttack, TLMParams::compLevel }, { "COMP", "ATTACK", "LEVEL" } },

        { "Chorus", "TLM  *  ANALOG CHORUS", juce::Colour (0xff57bcbf), juce::Colour (0xff126166), juce::Colour (0xffe8fbfb),
          juce::Colour (0xff083638), juce::Colour (0xffcfeeef),
          TLMParams::chorusOn, { TLMParams::chorus, TLMParams::chorusRate, TLMParams::chorusDepth }, { "MIX", "RATE", "DEPTH" } },

        { "Delay", "TLM  *  ANALOG DELAY", juce::Colour (0xfff4ead0), juce::Colour (0xffd2b786), juce::Colour (0xff33270f),
          juce::Colour (0xff8a5a26), juce::Colour (0xfffff3da),
          TLMParams::delayOn, { TLMParams::dtime, TLMParams::dmix, TLMParams::dfb }, { "TIME", "MIX", "REPEATS" } },

        { "Reverb", "TLM  *  SPRING ROOM", juce::Colour (0xffd96a58), juce::Colour (0xff8e2418), juce::Colour (0xffffece2),
          juce::Colour (0xff571209), juce::Colour (0xffffe0d2),
          TLMParams::reverbOn, { TLMParams::reverb, TLMParams::rsize, TLMParams::rdamp }, { "MIX", "SIZE", "DAMP" } }
    };

    for (auto& s : specs)
    {
        pedals.push_back (std::make_unique<PedalComponent> (processor.apvts, s, this));
        addAndMakeVisible (*pedals.back());
    }

    // ---- top bar: presets -----------------------------------------------------------------------
    for (auto* b : { &prevButton, &nextButton, &saveButton, &saveAsButton, &deleteButton, &namLoadButton, &namClearButton, &irLoadButton, &irClearButton, &tunerButton, &modeButton })
        addAndMakeVisible (b);
    addAndMakeVisible (presetBox);
    addAndMakeVisible (namLabel);
    addAndMakeVisible (irLabel);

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

    // ---- top bar: cab IR ------------------------------------------------------------------------
    irLoadButton.onClick  = [this] { chooseIr(); };
    irClearButton.onClick = [this] { processor.clearIr(); updateIrDisplay(); };
    irLabel.setJustificationType (juce::Justification::centredLeft);
    irLabel.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::bold)));
    irLabel.setMinimumHorizontalScale (0.7f);
    irLabel.setBorderSize ({ 0, 8, 0, 8 });

    // tuner (output is muted while it is on) and stereo/mono switch
    tunerButton.setClickingTogglesState (true);
    tunerButton.onClick = [this]
    {
        const bool on = tunerButton.getToggleState();
        processor.setTunerOn (on);
        tunerDisplay.setVisible (on);
        haveNote = false;
        silentFrames = 0;
        tunerDisplay.setReading (false, 69, 0.0f, 0.0f);
    };
    addChildComponent (tunerDisplay);

    modeButton.setClickingTogglesState (true);
    modeAtt = std::make_unique<ButtonAttachment> (processor.apvts, TLMParams::stereo, modeButton);

    processor.getNam().addChangeListener (this);

    refreshPresetList();
    updateNamDisplay();
    updateIrDisplay();
    applyAmpHead (juce::jlimit (0, TLMParams::numAmpModels - 1, (int) processor.apvts.getRawParameterValue (TLMParams::voice)->load()));

    setSize (AmpLayout::W, AmpLayout::H);
    startTimerHz (24);
}

TLMAmpAudioProcessorEditor::~TLMAmpAudioProcessorEditor()
{
    stopTimer();
    processor.setTunerOn (false);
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
        k->setBounds (juce::Rectangle<int> (62, 62).withCentre (c.toInt()));
    }
    ampNameLabel.setBounds (juce::Rectangle<int> (102, 16).withCentre (layout.colCentre (7, AmpLayout::labelY).toInt()));

    powerSwitch.setBounds (juce::Rectangle<int> (36, 48).withCentre (layout.colCentre (8, 92.0f).toInt()));
    lamp.setBounds (juce::Rectangle<int> (56, 56).withCentre (layout.colCentre (8, 34.0f).toInt()));

    tunerDisplay.setBounds (layout.grille);

    for (size_t i = 0; i < headButtons.size(); ++i)
        headButtons[i].setBounds (AmpLayout::headButton ((int) i));
    lockButton.setBounds (AmpLayout::lockButton());

    // pedals
    for (size_t i = 0; i < pedals.size(); ++i)
        pedals[i]->setBounds (AmpLayout::pedalX ((int) i), AmpLayout::pedalY, AmpLayout::pedalW, AmpLayout::pedalH);

    // top bar
    const int y = layout.bar.getY() + 12, h = 30;
    prevButton.setBounds (94, y, 22, h);
    presetBox.setBounds (120, y, 150, h);
    nextButton.setBounds (274, y, 22, h);
    saveButton.setBounds (302, y, 46, h);
    saveAsButton.setBounds (352, y, 56, h);
    deleteButton.setBounds (412, y, 50, h);

    namLoadButton.setBounds (478, y, 66, h);
    namLabel.setBounds (548, y, 104, h);
    namClearButton.setBounds (656, y, 22, h);

    irLoadButton.setBounds (686, y, 60, h);
    irLabel.setBounds (750, y, 100, h);
    irClearButton.setBounds (854, y, 22, h);

    tunerButton.setBounds (884, y, 54, h);
    modeButton.setBounds (942, y, 62, h);
}

//==============================================================================
void TLMAmpAudioProcessorEditor::timerCallback()
{
    for (auto& p : pedals)
        p->pollLed();

    updateIrDisplay();

    const int voice = juce::jlimit (0, TLMParams::numAmpModels - 1, (int) processor.apvts.getRawParameterValue (TLMParams::voice)->load());
    if (voice != shownVoice)
        applyAmpHead (voice);

    for (size_t i = 0; i < headButtons.size(); ++i)
        headButtons[i].setToggleState ((int) i == voice, juce::dontSendNotification);
    lockButton.setToggleState (processor.isHeadLocked(), juce::dontSendNotification);

    const bool stereo = processor.apvts.getRawParameterValue (TLMParams::stereo)->load() > 0.5f;
    const char* modeText = stereo ? "STEREO" : "MONO";
    if (modeButton.getButtonText() != modeText)
        modeButton.setButtonText (modeText);

    const bool on = processor.apvts.getRawParameterValue (TLMParams::power)->load() > 0.5f;
    const float meter = juce::jlimit (0.0f, 1.0f, processor.outLevel.load() * 1.6f);
    lamp.setLevel (on ? 0.4f + 0.6f * meter : 0.03f);

    if (processor.isTunerOn() && (++tickCount % 2) == 0)
        updateTuner();
}

void TLMAmpAudioProcessorEditor::selectHead (int index)
{
    if (auto* prm = processor.apvts.getParameter (TLMParams::voice))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) index));
        prm->endChangeGesture();
    }
}

void TLMAmpAudioProcessorEditor::applyAmpHead (int voice)
{
    shownVoice = voice;
    backdrop.setSkin (voice);

    const auto skin = AmpSkin::forVoice (voice);
    ampNameLabel.setColour (juce::Label::textColourId, skin.ink);
    ampNameLabel.setText (juce::String (TLMParams::ampModelNames[voice]).toUpperCase(), juce::dontSendNotification);
}

void TLMAmpAudioProcessorEditor::updateTuner()
{
    const double sr = processor.getCurrentSampleRate();
    const int n = juce::jmin (TLMAmpAudioProcessor::tunerBufSize, juce::nextPowerOfTwo ((int) (sr / 60.0 * 2.0)));

    tunerSamples.resize ((size_t) n);
    processor.copyTunerSamples (tunerSamples.data(), n);

    double energy = 0.0;
    for (float v : tunerSamples)
        energy += (double) v * (double) v;
    const float rms = (float) std::sqrt (energy / (double) n);

    const float freq = rms > 0.002f ? pitchDetector.detect (tunerSamples.data(), n, sr) : 0.0f;

    if (freq > 0.0f)
    {
        silentFrames = 0;
        const float noteF = 69.0f + 12.0f * std::log2 (freq / tunerDisplay.getRef());

        if (haveNote && std::abs (noteF - smoothedNote) < 0.6f)
            smoothedNote += 0.35f * (noteF - smoothedNote);      // smooth jitter, but jump on a new note
        else
            smoothedNote = noteF;
        haveNote = true;

        const int note = juce::roundToInt (smoothedNote);
        tunerDisplay.setReading (true, note, (smoothedNote - (float) note) * 100.0f, freq);
    }
    else if (++silentFrames > 8)                                 // ~0.7 s without a pitch -> blank
    {
        haveNote = false;
        tunerDisplay.setReading (false, 69, 0.0f, 0.0f);
    }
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

//==============================================================================
// Cab IR files
void TLMAmpAudioProcessorEditor::chooseIr()
{
    irChooser = std::make_unique<juce::FileChooser> ("Choose a cabinet IR (.wav / .aif)", processor.getLastIrFolder(), "*.wav;*.aif;*.aiff");

    irChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<TLMAmpAudioProcessorEditor> (this)] (const juce::FileChooser& fc)
        {
            if (safe == nullptr)
                return;

            const auto f = fc.getResult();
            if (f.existsAsFile())
            {
                safe->processor.loadIrFile (f);
                safe->updateIrDisplay();
            }
        });
}

void TLMAmpAudioProcessorEditor::updateIrDisplay()
{
    const auto text = processor.getIrDisplayText();
    if (irLabel.getText() != text)
        irLabel.setText (text, juce::dontSendNotification);
    irClearButton.setEnabled (processor.isIrLoaded() || processor.apvts.state.hasProperty ("irPath"));
}

namespace
{
    bool isIrFileName (const juce::String& f)
    {
        return f.endsWithIgnoreCase (".wav") || f.endsWithIgnoreCase (".aif") || f.endsWithIgnoreCase (".aiff");
    }
}

bool TLMAmpAudioProcessorEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (f.endsWithIgnoreCase (".nam") || isIrFileName (f))
            return true;
    return false;
}

void TLMAmpAudioProcessorEditor::filesDropped (const juce::StringArray& files, int, int)
{
    for (auto& f : files)
        if (f.endsWithIgnoreCase (".nam"))
        {
            processor.loadNamFile (juce::File (f));
            return;
        }

    for (auto& f : files)
        if (isIrFileName (f))
        {
            processor.loadIrFile (juce::File (f));
            updateIrDisplay();
            return;
        }
}
