#include "PluginEditor.h"

// v0.11: the Audio/MIDI settings dialog lives in JUCE's standalone holder.
// Only the standalone target has one; plugin targets never see this header.
#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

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
    // v0.8: richer, more vivid finishes (the painter adds gloss on top)
    // (body top, body bottom, lettering, band, band lettering)
    const std::vector<Spec> specs
    {
        // v0.9: the confirmed TLM Signature pedal colours (deliberately unlike
        // Cory Wong's): Compressor orange, Overdrive crimson, Chorus violet,
        // Delay teal, Reverb champagne gold, Noise Gate slate grey.
        { "Noise Gate", "TLM  *  SILENCER", juce::Colour (0xffb9c2cc), juce::Colour (0xff59636f), juce::Colour (0xff14161a),
          juce::Colour (0xff39424e), juce::Colour (0xfff2f0e6),
          TLMParams::gateOn, { TLMParams::gateThresh, TLMParams::gateRelease, TLMParams::gateDepth }, { "THRESH", "RELEASE", "DEPTH" } },

        { "Overdrive", "TLM  *  DRIVE", juce::Colour (0xffe2483d), juce::Colour (0xff8f130d), juce::Colour (0xffffece2),
          juce::Colour (0xff5d0a06), juce::Colour (0xffffe3d8),
          TLMParams::driveOn, { TLMParams::drive, TLMParams::driveTone, TLMParams::driveLevel }, { "DRIVE", "TONE", "LEVEL" } },

        { "Compressor", "TLM  *  OPTICAL COMP", juce::Colour (0xffffb03a), juce::Colour (0xffd96c06), juce::Colour (0xff33200a),
          juce::Colour (0xff9a4d00), juce::Colour (0xfffff3da),
          TLMParams::compOn, { TLMParams::comp, TLMParams::compAttack, TLMParams::compLevel }, { "COMP", "ATTACK", "LEVEL" } },

        { "Chorus", "TLM  *  ANALOG CHORUS", juce::Colour (0xffb07fe8), juce::Colour (0xff6d28b8), juce::Colour (0xfff6ecff),
          juce::Colour (0xff43136e), juce::Colour (0xfff0e2ff),
          TLMParams::chorusOn, { TLMParams::chorus, TLMParams::chorusRate, TLMParams::chorusDepth }, { "MIX", "RATE", "DEPTH" } },

        { "Delay", "TLM  *  ANALOG DELAY", juce::Colour (0xff3fd4c5), juce::Colour (0xff0a7d74), juce::Colour (0xff0c2a26),
          juce::Colour (0xff065a52), juce::Colour (0xffd8fffa),
          TLMParams::delayOn, { TLMParams::dtime, TLMParams::dmix, TLMParams::dfb }, { "TIME", "MIX", "REPEATS" } },

        { "Reverb", "TLM  *  SPRING ROOM", juce::Colour (0xfff7e3ae), juce::Colour (0xffcfa14e), juce::Colour (0xff33270f),
          juce::Colour (0xff8a6420), juce::Colour (0xfffff6da),
          TLMParams::reverbOn, { TLMParams::reverb, TLMParams::rsize, TLMParams::rdamp }, { "MIX", "SIZE", "DAMP" } }
    };

    for (auto& s : specs)
    {
        pedals.push_back (std::make_unique<PedalComponent> (processor.apvts, s, this, this));
        addAndMakeVisible (*pedals.back());
    }

    pedalOrder = processor.getPedalOrder();   // v0.8: restore the saved visual pedal order

    // ---- view switcher: AMP | PEDALS | EQ pills under the title, SETTINGS in the bottom bar ----
    ampViewButton.setClickingTogglesState (true);
    pedalsViewButton.setClickingTogglesState (true);
    eqViewButton.setClickingTogglesState (true);
    ampViewButton.onClick    = [this] { view = View::amp;    applyView(); };
    pedalsViewButton.onClick = [this] { view = View::pedals; applyView(); };
    eqViewButton.onClick     = [this] { view = View::eq;     applyView(); };
    addAndMakeVisible (ampViewButton);
    addAndMakeVisible (pedalsViewButton);
    addAndMakeVisible (eqViewButton);

    // the selected pill reads gold (TLMLookAndFeel uses textColourOnId for toggled flat buttons)
    {
        juce::TextButton* pills[3] = { &ampViewButton, &pedalsViewButton, &eqViewButton };
        for (auto* b : pills)
            b->setColour (juce::TextButton::textColourOnId, juce::Colour (0xffd9bc7c));
    }

    // ---- v0.9 EQ view: big faders on the SAME tone parameters ----------------
    setupEqFader (eqBass,     TLMParams::bass,     eqBassAtt);
    setupEqFader (eqMid,      TLMParams::mid,      eqMidAtt);
    setupEqFader (eqTreble,   TLMParams::treble,   eqTrebleAtt);
    setupEqFader (eqPresence, TLMParams::presence, eqPresenceAtt);

    // ---- v0.11 EQ view: master high-pass / low-pass faders + Hz readouts ----
    setupEqFader (eqHp, TLMParams::eqHp, eqHpAtt);
    setupEqFader (eqLp, TLMParams::eqLp, eqLpAtt);
    eqHp.onValueChange = [this] { refreshEqReadouts(); };
    eqLp.onValueChange = [this] { refreshEqReadouts(); };
    for (auto* l : { &eqHpValue, &eqLpValue })
    {
        l->setJustificationType (juce::Justification::centred);
        l->setFont (TLMLookAndFeel::makeFont (11.0f, true));
        l->setColour (juce::Label::textColourId, juce::Colour (0xfff5eeda).withAlpha (0.85f));
        addChildComponent (l);
    }
    refreshEqReadouts();

    // ---- v0.11 SETTINGS view: Audio/MIDI device settings -------------------
    audioSettingsButton.getProperties().set ("flatBar", 1);   // same flat pill style as the bar buttons
    audioSettingsButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xfff5eeda));
    audioSettingsButton.setColour (juce::TextButton::textColourOnId,  juce::Colour (0xfff5eeda));
    audioSettingsButton.onClick = [this]
    {
       #if JucePlugin_Build_Standalone
        if (auto* holder = juce::StandalonePluginHolder::getInstance())
            holder->showAudioSettingsDialog();
       #endif
    };
    addChildComponent (audioSettingsButton);   // applyView() reveals it on the SETTINGS view

    audioSettingsNote.setJustificationType (juce::Justification::centred);
    audioSettingsNote.setFont (TLMLookAndFeel::makeFont (11.0f, false));
    audioSettingsNote.setColour (juce::Label::textColourId, juce::Colour (0xfff5eeda).withAlpha (0.65f));
   #if JucePlugin_Build_Standalone
    audioSettingsNote.setText ("Standalone app - choose your audio interface and MIDI input here.",
                               juce::dontSendNotification);
   #else
    audioSettingsNote.setText ("Inside a DAW, audio + MIDI are set in the DAW (Fender Studio Pro).",
                               juce::dontSendNotification);
   #endif
    addChildComponent (audioSettingsNote);

    settingsButton.setButtonText (juce::String (juce::CharPointer_UTF8 ("\xe2\x9a\x99")) + " SETTINGS");
    settingsButton.setClickingTogglesState (true);
    // v0.10: SETTINGS is a toggle - press it again to return to the view
    // you came from (Sam: "click once opens, click again does not close").
    settingsButton.onClick = [this]
    {
        view = (view == View::settings) ? lastMainView : View::settings;
        applyView();
    };
    addAndMakeVisible (settingsButton);

    // ---- top bar: presets -----------------------------------------------------------------------
    for (auto* b : { &prevButton, &nextButton, &saveButton, &saveAsButton, &deleteButton, &namLoadButton, &namClearButton, &irLoadButton, &irClearButton, &tunerButton, &modeButton })
        addAndMakeVisible (b);
    addAndMakeVisible (presetBox);
    addAndMakeVisible (namLabel);
    addAndMakeVisible (irLabel);

    // ---- top bar: v0.8 flat styling - translucent pills + plain text over the photo ----
    {
        const auto barText = juce::Colour (0xfff5eeda);
        for (auto* b : { &prevButton, &nextButton, &saveButton, &saveAsButton, &deleteButton, &namLoadButton, &namClearButton, &irLoadButton, &irClearButton, &tunerButton, &modeButton,
                         &ampViewButton, &pedalsViewButton, &eqViewButton, &settingsButton })
        {
            b->getProperties().set ("flatBar", 1);   // TLMLookAndFeel draws these flat (see isFlatBarButton)
            b->setColour (juce::TextButton::textColourOffId, barText);
            b->setColour (juce::TextButton::textColourOnId, barText);
        }
        presetBox.setColour (juce::ComboBox::backgroundColourId, juce::Colours::black.withAlpha (0.45f));
        presetBox.setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.35f));
        presetBox.setColour (juce::ComboBox::textColourId, barText);
        presetBox.setColour (juce::ComboBox::arrowColourId, barText);

        for (auto* l : { &namLabel, &irLabel })
        {
            l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
            l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
            l->setColour (juce::Label::textColourId, barText);
        }

        // v0.11: the top bar is transparent now, so the NAM / IR status text
        // sits straight on the light room background - dark ink to stay
        // readable. (The buttons keep their cream text: they draw their own
        // dark pill fill behind it.)
        namLabel.setColour (juce::Label::textColourId, juce::Colour (0xff43301d));
        irLabel .setColour (juce::Label::textColourId, juce::Colour (0xff43301d));
    }

    // (re-assert after the flat-bar styling above, which sets both text
    // colours on every bar button including the pills)
    {
        juce::TextButton* pills[3] = { &ampViewButton, &pedalsViewButton, &eqViewButton };
        for (auto* b : pills)
            b->setColour (juce::TextButton::textColourOnId, juce::Colour (0xffd9bc7c));
    }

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
    namLabel.setFont (TLMLookAndFeel::makeFont (12.0f, true));   // v0.8: plain simple font
    namLabel.setMinimumHorizontalScale (0.7f);
    namLabel.setBorderSize ({ 0, 8, 0, 8 });

    // ---- top bar: cab IR ------------------------------------------------------------------------
    irLoadButton.onClick  = [this] { chooseIr(); };
    irClearButton.onClick = [this] { processor.clearIr(); updateIrDisplay(); };
    irLabel.setJustificationType (juce::Justification::centredLeft);
    irLabel.setFont (TLMLookAndFeel::makeFont (12.0f, true));   // v0.8: plain simple font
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
    applyView();

    // v0.10: resizable window, aspect locked to the 1280x880 design
    // (Sam: the fixed window could not be made smaller). 70% .. 130%.
    setResizable (true, true);
    setResizeLimits (896, 616, 1664, 1144);
    if (auto* cst = getConstrainer())
        cst->setFixedAspectRatio ((double) AmpLayout::W / (double) AmpLayout::H);
    setSize (AmpLayout::W, AmpLayout::H);
    startTimerHz (24);
}

//==============================================================================
// v0.8 views: AMP (head + sticker + selector strip), PEDALS (board) and
// SETTINGS (About panel, drawn by the backdrop). Editor-only state - switching
// is just visibility + a backdrop repaint, so it is instant. The top bar, the
// view pills, the bottom bar and the tuner overlay are shared by all views
// (the tuner display's visibility is deliberately NOT touched here).
void TLMAmpAudioProcessorEditor::applyView()
{
    const bool amp    = (view == View::amp);
    const bool pedals = (view == View::pedals);
    const bool eq     = (view == View::eq);

    if (view != View::settings)
        lastMainView = view;   // SETTINGS toggles back to here

    backdrop.setViewMode (amp ? 0 : pedals ? 1 : view == View::settings ? 2 : 3);

    for (auto* k : { &inputKnob, &gainKnob, &bassKnob, &midKnob, &trebleKnob, &presenceKnob, &outputKnob, &voiceKnob })
        k->setVisible (amp);
    ampNameLabel.setVisible (amp);
    powerSwitch.setVisible (amp);
    lamp.setVisible (amp);
    for (auto& b : headButtons)
        b.setVisible (amp);
    lockButton.setVisible (amp);

    for (auto& p : this->pedals)
        p->setVisible (pedals);
    if (pedals)
        layoutPedals();

    {
        juce::Slider* eqFaders[6] = { &eqHp, &eqBass, &eqMid, &eqTreble, &eqPresence, &eqLp };
        for (auto* f : eqFaders)
            f->setVisible (eq);
    }
    eqHpValue.setVisible (eq);
    eqLpValue.setVisible (eq);
    audioSettingsButton.setVisible (view == View::settings);
    audioSettingsNote.setVisible (view == View::settings);

    ampViewButton.setToggleState (amp, juce::dontSendNotification);
    pedalsViewButton.setToggleState (pedals, juce::dontSendNotification);
    eqViewButton.setToggleState (eq, juce::dontSendNotification);
    settingsButton.setToggleState (view == View::settings, juce::dontSendNotification);
}

// v0.8: place the pedals into their slots following pedalOrder[slot] = pedal.
// Also normalises the stacking order (later slots in front) and keeps the
// tuner overlay above the pedals.
void TLMAmpAudioProcessorEditor::layoutPedals()
{
    for (int slot = 0; slot < AmpLayout::numPedals; ++slot)
    {
        auto* p = pedals[(size_t) pedalOrder[(size_t) slot]].get();
        p->setBounds (sc ({ AmpLayout::pedalX (slot), AmpLayout::pedalY, AmpLayout::pedalW, AmpLayout::pedalH }));
        p->toFront (false);
    }
    tunerDisplay.toFront (false);
}

// v0.8 drag-to-rearrange (visual order only - the audio chain never changes)
void TLMAmpAudioProcessorEditor::pedalDragStarted (PedalComponent& pedal)
{
    draggedPedal = -1;
    for (size_t i = 0; i < pedals.size(); ++i)
        if (pedals[i].get() == &pedal)
            draggedPedal = (int) i;
}

void TLMAmpAudioProcessorEditor::pedalDragEnded (PedalComponent& pedal)
{
    juce::ignoreUnused (pedal);
    if (draggedPedal < 0)
    {
        layoutPedals();
        return;
    }

    // nearest slot to the dragged pedal's centre (bounds are UI-scaled)
    const int centreX = pedals[(size_t) draggedPedal]->getBounds().getCentreX();
    const auto slotCentreX = [this] (int slot)
    {
        return juce::roundToInt ((AmpLayout::pedalX (slot) + AmpLayout::pedalW / 2) * uiScale);
    };
    int target = 0;
    int best = std::abs (centreX - slotCentreX (0));
    for (int slot = 1; slot < AmpLayout::numPedals; ++slot)
    {
        const int d = std::abs (centreX - slotCentreX (slot));
        if (d < best) { best = d; target = slot; }
    }

    // rebuild the order: remove the dragged pedal, insert it at the target slot
    std::array<int, 6> next;
    int w = 0;
    for (int slot = 0; slot < AmpLayout::numPedals; ++slot)
    {
        if (slot == target)
            next[(size_t) w++] = draggedPedal;
        const int p = pedalOrder[(size_t) slot];
        if (p != draggedPedal)
            next[(size_t) w++] = p;
    }
    jassert (w == AmpLayout::numPedals);   // dragged pedal + the other five

    pedalOrder = next;
    draggedPedal = -1;
    processor.setPedalOrder (pedalOrder);   // persists via the "pedalOrder" state property
    layoutPedals();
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

void TLMAmpAudioProcessorEditor::setupEqFader (juce::Slider& s, const char* paramId, std::unique_ptr<SliderAttachment>& att)
{
    s.setSliderStyle (juce::Slider::LinearVertical);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setColour (juce::Slider::backgroundColourId, juce::Colours::transparentBlack);
    s.setColour (juce::Slider::trackColourId, juce::Colours::transparentBlack);
    s.setColour (juce::Slider::thumbColourId, juce::Colour (0xffd9bc7c));
    s.setPopupDisplayEnabled (true, true, this);
    addChildComponent (s);   // applyView() reveals it on the EQ view
    att = std::make_unique<SliderAttachment> (processor.apvts, paramId, s);
}

// v0.10: design-space -> window-space scaler for the resizable window.
// Edges are scaled (not just the origin) so components tile exactly.
juce::Rectangle<int> TLMAmpAudioProcessorEditor::sc (juce::Rectangle<int> r) const
{
    return { juce::roundToInt (r.getX()     * uiScale), juce::roundToInt (r.getY()      * uiScale),
             juce::roundToInt (r.getWidth() * uiScale), juce::roundToInt (r.getHeight() * uiScale) };
}

void TLMAmpAudioProcessorEditor::resized()
{
    uiScale = (float) getWidth() / (float) AmpLayout::W;
    backdrop.setUiScale (uiScale);
    backdrop.setBounds (getLocalBounds());

    // amp knobs on the artwork's blank panel (v0.10 image-based amp)
    int col = 0;
    for (auto* k : { &inputKnob, &gainKnob, &bassKnob, &midKnob, &trebleKnob, &presenceKnob, &outputKnob, &voiceKnob })
    {
        const auto c = AmpLayout::panelKnobCentre (col++);
        k->setBounds (sc (juce::Rectangle<int> (62, 62).withCentre (c)));
    }
    ampNameLabel.setBounds (sc (juce::Rectangle<int> (102, 16).withCentre ({ AmpLayout::panelKnobCentre (7).x, 362 })));

    powerSwitch.setBounds (sc (juce::Rectangle<int> (36, 48).withCentre (AmpLayout::powerCentre())));
    lamp.setBounds (sc (juce::Rectangle<int> (28, 28).withCentre (AmpLayout::lampCentre())));

    tunerDisplay.setBounds (sc (layout.tunerRect));

    for (size_t i = 0; i < headButtons.size(); ++i)
        headButtons[i].setBounds (sc (AmpLayout::headButton ((int) i)));
    lockButton.setBounds (sc (AmpLayout::lockButton()));

    // pedals, in their saved visual order
    layoutPedals();

    // top bar (the backdrop's group dividers sit at x=584/860)
    const int y = 26, h = 30;
    prevButton.setBounds (sc ({ 118, y, 24, h }));
    presetBox.setBounds (sc ({ 148, y, 200, h }));
    nextButton.setBounds (sc ({ 354, y, 24, h }));
    saveButton.setBounds (sc ({ 386, y, 52, h }));
    saveAsButton.setBounds (sc ({ 444, y, 62, h }));
    deleteButton.setBounds (sc ({ 512, y, 56, h }));

    namLoadButton.setBounds (sc ({ 596, y, 72, h }));
    namLabel.setBounds (sc ({ 674, y, 150, h }));
    namClearButton.setBounds (sc ({ 830, y, 24, h }));

    irLoadButton.setBounds (sc ({ 868, y, 64, h }));
    irLabel.setBounds (sc ({ 938, y, 130, h }));
    irClearButton.setBounds (sc ({ 1074, y, 24, h }));

    modeButton.setBounds (sc ({ 1168, y, 72, h }));

    // view pills, centred under the TLM Signature title
    ampViewButton.setBounds (sc ({ 510, 126, 84, 28 }));
    pedalsViewButton.setBounds (sc ({ 602, 126, 96, 28 }));
    eqViewButton.setBounds (sc ({ 706, 126, 64, 28 }));

    // TUNER and SETTINGS live in the bottom bar, at its left; the
    // "DEVELOPED BY Thawng Ling" credit is drawn at its right by the backdrop.
    tunerButton.setBounds (sc ({ 44, layout.bottomBar.getY() + 7, 64, 26 }));
    settingsButton.setBounds (sc ({ 116, layout.bottomBar.getY() + 7, 108, 26 }));

    // EQ faders on the backdrop's EQ panel slots (six since v0.11)
    {
        juce::Slider* faders[6] = { &eqHp, &eqBass, &eqMid, &eqTreble, &eqPresence, &eqLp };
        for (int i = 0; i < 6; ++i)
            faders[i]->setBounds (sc ({ AmpLayout::eqSlotCentreX (i) - 45, AmpLayout::eqFaderY, 90, AmpLayout::eqFaderH }));
    }
    eqHpValue.setBounds (sc ({ AmpLayout::eqSlotCentreX (0) - 70, AmpLayout::eqFaderY + AmpLayout::eqFaderH + 54, 140, 18 }));
    eqLpValue.setBounds (sc ({ AmpLayout::eqSlotCentreX (5) - 70, AmpLayout::eqFaderY + AmpLayout::eqFaderH + 54, 140, 18 }));

    // SETTINGS view: the Audio/MIDI button inside the About panel
    audioSettingsButton.setBounds (sc ({ 490, 478, 300, 36 }));
    audioSettingsNote.setBounds (sc ({ 415, 524, 450, 34 }));
}

// v0.11: live Hz readouts under the EQ view's two filter faders. At the
// fully-open end of a fader's travel the filter is bypassed -> "OFF".
void TLMAmpAudioProcessorEditor::refreshEqReadouts()
{
    auto fmt = [] (float hz, bool isHighPass)
    {
        if (isHighPass ? (hz <= 10.5f) : (hz >= 19990.0f))
            return juce::String ("OFF");
        if (hz < 1000.0f)
            return juce::String (juce::roundToInt (hz)) + " Hz";
        return juce::String (hz / 1000.0f, 1) + " kHz";
    };
    eqHpValue.setText (fmt ((float) eqHp.getValue(), true),  juce::dontSendNotification);
    eqLpValue.setText (fmt ((float) eqLp.getValue(), false), juce::dontSendNotification);
}

//==============================================================================
void TLMAmpAudioProcessorEditor::timerCallback()
{
    for (auto& p : pedals)
        p->pollLed();

    // v0.8: adopt a pedal order loaded from DAW state while the editor is open
    // (preset loads replace the APVTS state directly, bypassing the processor's
    // setter, so poll here as the safety net)
    if (draggedPedal < 0 && processor.getPedalOrder() != pedalOrder)
    {
        pedalOrder = processor.getPedalOrder();
        if (view == View::pedals)
            layoutPedals();
    }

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
