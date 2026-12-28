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

    // v0.16.2: the BRIGHT toggle at the strip's left end (Sam's preview)
    addAndMakeVisible (brightSwitch);
    brightAtt = std::make_unique<ButtonAttachment> (processor.apvts, TLMParams::bright, brightSwitch);

    // ---- amp-head chooser: pick any head directly, no preset needed.
    // v0.17.4 (Sam): pill buttons in the same flat-bar family as the
    // top-bar SAVE / SAVE AS pills (was plain transparent text),
    // closer together under the stack; the selected head reads gold
    // with the flat-bar gold rim. Click behaviour + LOCK HEAD are
    // unchanged; visible in the AMP view only (applyView).
    for (size_t i = 0; i < headButtons.size(); ++i)
    {
        headButtons[i].setButtonText (juce::String (TLMParams::ampModelNames[i]).toUpperCase());
        headButtons[i].getProperties().set ("flatBar", 1);
        headButtons[i].setColour (juce::TextButton::textColourOffId, juce::Colour (0xfff5eeda));
        headButtons[i].setColour (juce::TextButton::textColourOnId,  juce::Colour (0xffd9bc7c));
        headButtons[i].setClickingTogglesState (true);
        headButtons[i].onClick = [this, i] { selectHead ((int) i); };
        addAndMakeVisible (headButtons[i]);
    }
    // v0.17.6 cabinet-size pills (CAB view only, applyView toggles)
    {
        static const char* sizeNames[3] = { "1x12", "2x12", "4x12" };
        for (size_t i = 0; i < cabSizeButtons.size(); ++i)
        {
            cabSizeButtons[i].setButtonText (sizeNames[i]);
            cabSizeButtons[i].getProperties().set ("flatBar", 1);
            cabSizeButtons[i].setColour (juce::TextButton::textColourOffId, juce::Colour (0xfff5eeda));
            cabSizeButtons[i].setColour (juce::TextButton::textColourOnId,  juce::Colour (0xffd9bc7c));
            cabSizeButtons[i].setClickingTogglesState (true);
            cabSizeButtons[i].setTooltip ("Cabinet size - 1x12 tight and focused, 2x12 balanced, 4x12 big and deep");
            cabSizeButtons[i].onClick = [this, i]
            {
                if (auto* prm = processor.apvts.getParameter (TLMParams::cabSize))
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i));
                backdrop.setCabSize ((int) i);
            };
            addAndMakeVisible (cabSizeButtons[i]);
        }
    }
    lockButton.getProperties().set ("flatBar", 1);
    lockButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xfff5eeda));
    lockButton.setColour (juce::TextButton::textColourOnId,  juce::Colour (0xffd9bc7c));
    lockButton.setClickingTogglesState (true);
    lockButton.onClick = [this] { processor.setHeadLock (lockButton.getToggleState()); };
    // v0.17.3 (Sam): LOCK HEAD lives in the bottom bar next to
    // SETTINGS now (was right side of the AMP view) - same pill
    // family, gold rim/text when locked, visible in every view.
    lockButton.setTooltip ("Lock the amp head - loading a preset will not change it");
    addAndMakeVisible (lockButton);

    // ---- pedals (v0.17.1: five - gate moved to the AMP view,
    // doubler/env/octaver to the FXS view after EQ) ----------------------
    using Spec = PedalComponent::Spec;
    const std::vector<Spec> specs
    {
        // v0.17.9 (Sam): the five pedals join the FXS colourful
        // realistic language - saturated enamel body per effect
        // (TLM's own shades), black knobs with white ticks/pointers,
        // LED dot, white line-art, metal footswitch, name
        // bottom-left. plate = enamel colour, band = LED colour.
        // Drag-to-rearrange and all parameters unchanged.
        { "OVERDRIVE", juce::Colour (0xffd96c1e), 1, juce::Colour (0xffffe08a),
          TLMParams::driveOn, { TLMParams::drive, TLMParams::driveTone, TLMParams::driveLevel }, { "GAIN", "TONE", "VOLUME" }, false, true },

        { "COMPRESSOR", juce::Colour (0xff3f9e63), 2, juce::Colour (0xffa8ffd0),
          TLMParams::compOn, { TLMParams::comp, TLMParams::compAttack, TLMParams::compLevel }, { "COMP", "ATTACK", "LEVEL" }, true, true },

        { "CHORUS", juce::Colour (0xff5a4fd0), 3, juce::Colour (0xff8ae8ff),
          TLMParams::chorusOn, { TLMParams::chorus, TLMParams::chorusRate, TLMParams::chorusDepth }, { "MIX", "RATE", "DEPTH" }, false, true },

        { "DELAY", juce::Colour (0xff0e8a7a), 4, juce::Colour (0xffffd23a),
          TLMParams::delayOn, { TLMParams::dtime, TLMParams::dmix, TLMParams::dfb }, { "TIME", "MIX", "REPEATS" }, false, true },

        { "REVERB", juce::Colour (0xffb03a6b), 5, juce::Colour (0xffffc4dd),
          TLMParams::reverbOn, { TLMParams::reverb, TLMParams::rsize, TLMParams::rdamp }, { "MIX", "SIZE", "DAMP" }, false, true }
    };

    for (size_t i = 0; i < specs.size(); ++i)
    {
        pedals.push_back (std::make_unique<PedalComponent> (processor.apvts, specs[i], this, this, (int) i + 1));
        addAndMakeVisible (*pedals.back());
    }

    // ---- FXS view units (v0.17.10): ten colourful units, two rows
    // of five (see AmpLayout). Row 1: front-of-amp + amp FX. Row 2:
    // after-EQ modulation + HALL/PLATE. All new units default off.
    // Code-drawn bodies, not draggable; tremolo has 2 knobs.
    const std::vector<Spec> fxsSpecs
    {
        { "VELVET", juce::Colour (0xff7a1f3d), 4, juce::Colour (0xffffd23a),
          TLMParams::velvetOn, { TLMParams::velvetGain, TLMParams::velvetTone, TLMParams::velvetLevel }, { "GAIN", "TONE", "LEVEL" }, false, true },

        { "AUTOWAH", juce::Colour (0xffe08a00), 1, juce::Colour (0xff8ae8ff),
          TLMParams::wahOn, { TLMParams::wahSens, TLMParams::wahRange, TLMParams::wahMix }, { "SENS", "RANGE", "MIX" }, false, true },

        { "DOUBLER", juce::Colour (0xff14919b), 3, juce::Colour (0xffffd23a),
          TLMParams::doublerOn, { TLMParams::doublerMix, TLMParams::doublerDetune, TLMParams::doublerWidth }, { "MIX", "DETUNE", "WIDTH" }, false, true },

        { "TREMOLO", juce::Colour (0xffd94f30), 5, juce::Colour (0xffffe08a),
          TLMParams::tremOn, { TLMParams::tremRate, TLMParams::tremDepth, nullptr }, { "RATE", "DEPTH", "" }, false, true },

        { "SPRING", juce::Colour (0xff2e6fd8), 0, juce::Colour (0xffff8a5a),
          TLMParams::springOn, { TLMParams::springMix, TLMParams::springHp, TLMParams::springLp }, { "MIX", "HP", "LP" }, false, true },

        { "PITCH", juce::Colour (0xff2e8a4f), 2, juce::Colour (0xffffe08a),
          TLMParams::pitchOn, { TLMParams::pitchSemi, TLMParams::pitchMix, TLMParams::pitchTone }, { "SEMI", "MIX", "TONE" }, false, true },

        { "PHASER", juce::Colour (0xff6a3fd0), 3, juce::Colour (0xff8ae8ff),
          TLMParams::phaserOn, { TLMParams::phaserRate, TLMParams::phaserDepth, TLMParams::phaserFb }, { "RATE", "DEPTH", "FEEDBK" }, false, true },

        { "FLANGER", juce::Colour (0xffc2185b), 5, juce::Colour (0xffa8ffd0),
          TLMParams::flangerOn, { TLMParams::flangerRate, TLMParams::flangerDepth, TLMParams::flangerFb }, { "RATE", "DEPTH", "FEEDBK" }, false, true },

        { "HALL", juce::Colour (0xff1f4e79), 0, juce::Colour (0xffffc4dd),
          TLMParams::hallOn, { TLMParams::hallMix, TLMParams::hallSize, TLMParams::hallDamp }, { "MIX", "SIZE", "DAMP" }, false, true },

        { "PLATE", juce::Colour (0xff8a6d1f), 4, juce::Colour (0xff8ae8ff),
          TLMParams::plateOn, { TLMParams::plateMix, TLMParams::plateSize, TLMParams::plateDamp }, { "MIX", "SIZE", "DAMP" }, false, true }
    };

    for (size_t i = 0; i < fxsSpecs.size(); ++i)
    {
        fxsPedals.push_back (std::make_unique<PedalComponent> (processor.apvts, fxsSpecs[i], this, nullptr, 8 + (int) i));
        addChildComponent (*fxsPedals.back());   // applyView() reveals them on the FXS view
    }

    // ---- simple gate (v0.17.3, Sam): GATE pill + small threshold knob
    // + dB readout in the BOTTOM BAR, left of TUNER/SETTINGS, same row
    // and height as those pills, visible in every view. Release/depth
    // stay in state for compatibility, not shown.
    setupAmpKnob (gateThreshKnob, TLMParams::gateThresh, gateThreshAtt);
    gateThreshKnob.getProperties().set ("knob", "clean");   // v0.17.9 reference-style knob
    gateThreshKnob.onValueChange = [this] { refreshGateReadout(); };
    gateOnButton.getProperties().set ("flatBar", 1);   // same pill family as TUNER/SETTINGS
    gateOnButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xfff5eeda));
    gateOnButton.setColour (juce::TextButton::textColourOnId,  juce::Colour (0xffd9bc7c));   // gold when on
    gateOnButton.setClickingTogglesState (true);
    addAndMakeVisible (gateOnButton);
    gateOnAtt = std::make_unique<ButtonAttachment> (processor.apvts, TLMParams::gateOn, gateOnButton);
    gateValueLabel.setJustificationType (juce::Justification::centredLeft);
    gateValueLabel.setFont (TLMLookAndFeel::makeFont (12.0f, true));
    gateValueLabel.setColour (juce::Label::textColourId, juce::Colour (0xff3a3026));   // dark brown on the cream bar (v0.17.19)
    // v0.17.3 (Sam): plain text, NO black bar - the LookAndFeel gives
    // labels a near-black background by default, which rendered the
    // readout as a solid black rectangle with invisible text.
    gateValueLabel.setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    gateValueLabel.setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    gateValueLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (gateValueLabel);
    refreshGateReadout();

    // ---- corner level knobs (v0.17.15, Sam, Neural-style): small
    // INPUT at the top-left, OUTPUT at the top-right, in the top
    // bar so they show in every view. These are the PLUGIN's own
    // trims (plugin_input -24..+24 dB at the chain start,
    // plugin_output -12..+12 dB at the very end), fully separate
    // from the amp head's INPUT LVL / OUTPUT. Double-click resets
    // to 0 dB (registerKnob uses the parameter default).
    setupAmpKnob (cornerInputKnob,  TLMParams::pluginInput,  cornerInputAtt);
    setupAmpKnob (cornerOutputKnob, TLMParams::pluginOutput, cornerOutputAtt);
    // v0.17.9 (Sam's reference): clean cream knobs + dB readout under each
    cornerInputKnob.getProperties().set ("knob", "clean");
    cornerOutputKnob.getProperties().set ("knob", "clean");
    cornerInputKnob.onValueChange = [this] { refreshCornerReadouts(); };
    cornerOutputKnob.onValueChange = [this] { refreshCornerReadouts(); };
    for (auto* l : { &cornerInputLabel, &cornerOutputLabel, &cornerInputValue, &cornerOutputValue })
    {
        l->setJustificationType (juce::Justification::centred);
        l->setFont (TLMLookAndFeel::makeFont (9.5f, true, 0.18f));
        l->setColour (juce::Label::textColourId, juce::Colour (0xff43301d).withAlpha (0.92f));
        l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        l->setInterceptsMouseClicks (false, false);
        addAndMakeVisible (l);
    }
    cornerInputLabel.setText ("INPUT", juce::dontSendNotification);
    cornerOutputLabel.setText ("OUTPUT", juce::dontSendNotification);
    refreshCornerReadouts();

    pedalOrder = processor.getPedalOrder();   // v0.8: restore the saved visual pedal order
    for (auto& ped : pedals)
        for (auto& k : ped->knobs)
            k.addMouseListener (this, false);   // v0.17 MIDI Learn right-click
    for (auto& ped : fxsPedals)
        for (auto& k : ped->knobs)
            k.addMouseListener (this, false);

    // ---- view switcher: AMP | PEDALS | EQ pills under the title, SETTINGS in the bottom bar ----
    ampViewButton.setClickingTogglesState (true);
    pedalsViewButton.setClickingTogglesState (true);
    eqViewButton.setClickingTogglesState (true);
    cabViewButton.setClickingTogglesState (true);
    fxsViewButton.setClickingTogglesState (true);
    ampViewButton.onClick    = [this] { view = View::amp;    applyView(); };
    pedalsViewButton.onClick = [this] { view = View::pedals; applyView(); };
    eqViewButton.onClick     = [this] { view = View::eq;     applyView(); };
    cabViewButton.onClick    = [this] { view = View::cab;    applyView(); };
    fxsViewButton.onClick    = [this] { view = View::fxs;    applyView(); };
    addAndMakeVisible (ampViewButton);
    addAndMakeVisible (pedalsViewButton);
    addAndMakeVisible (eqViewButton);
    addAndMakeVisible (cabViewButton);
    addAndMakeVisible (fxsViewButton);

    // v0.16.2: the view switcher is the icon row under the amp stack in
    // Sam's approved preview - the LookAndFeel draws the line icon for
    // the "viewIcon" property and the gold pill for "viewPill".
    pedalsViewButton.getProperties().set ("viewIcon", 0);
    ampViewButton.getProperties().set ("viewIcon", 1);
    cabViewButton.getProperties().set ("viewIcon", 2);
    eqViewButton.getProperties().set ("viewIcon", 3);
    fxsViewButton.getProperties().set ("viewIcon", 4);
    for (auto* b : { &ampViewButton, &pedalsViewButton, &eqViewButton, &cabViewButton, &fxsViewButton })
    {
        b->getProperties().set ("viewPill", 1);
        b->setButtonText ({});
    }

    // the selected pill reads gold (TLMLookAndFeel uses textColourOnId for toggled flat buttons)
    {
        juce::TextButton* pills[5] = { &ampViewButton, &pedalsViewButton, &eqViewButton, &cabViewButton, &fxsViewButton };
        for (auto* b : pills)
            b->setColour (juce::TextButton::textColourOnId, juce::Colour (0xffd9bc7c));
    }

    // ---- EQ view: PARAMETRIC (v0.17.2 dynamic 8-band) + PROGRAM units --
    addChildComponent (eqDisplay);
    eqDisplay.onBandSelected = [this] (int b) { selectEqBand (b); };
    eqDisplay.onParamsChanged = [this] { refreshEqReadout(); };

    for (auto* box : { &eqShapeBox, &eqModeBox, &eqSlopeBox })
    {
        box->setColour (juce::ComboBox::backgroundColourId, juce::Colours::black.withAlpha (0.45f));
        box->setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.35f));
        box->setColour (juce::ComboBox::textColourId, juce::Colour (0xfff5eeda));
        box->setColour (juce::ComboBox::arrowColourId, juce::Colour (0xfff5eeda));
        addChildComponent (box);
    }
    if (auto* prm = processor.apvts.getParameter (TLMParams::eq2Id (0, "shape")))
        eqShapeBox.addItemList (prm->getAllValueStrings(), 1);
    if (auto* prm = processor.apvts.getParameter (TLMParams::eq2Id (0, "mode")))
        eqModeBox.addItemList (prm->getAllValueStrings(), 1);
    if (auto* prm = processor.apvts.getParameter (TLMParams::eq2Id (0, "slope")))
        eqSlopeBox.addItemList (prm->getAllValueStrings(), 1);

    // band-panel knobs: attachments rebind per selected band in
    // selectEqBand(); style them like the unit knobs here.
    for (auto* k : { &eqQKnob, &eqDynThrKnob, &eqDynRangeKnob, &eqOutKnob })
    {
        k->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k->setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        k->getProperties().set ("knob", "pedal");
        k->setPopupDisplayEnabled (true, true, this);
        k->onValueChange = [this] { refreshEqReadout(); eqDisplay.repaint(); };
        addChildComponent (k);
    }
    eqOutAtt = std::make_unique<SliderAttachment> (processor.apvts, TLMParams::eq2Out, eqOutKnob);
    registerKnob (eqOutKnob, TLMParams::eq2Out);

    eqBandOnButton.getProperties().set ("flatBar", 1);
    eqBandOnButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xfff5eeda));
    eqBandOnButton.setColour (juce::TextButton::textColourOnId,  juce::Colour (0xffd9bc7c));
    eqBandOnButton.setClickingTogglesState (true);
    addChildComponent (eqBandOnButton);

    eqAnalyserButton.getProperties().set ("flatBar", 1);
    eqAnalyserButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xfff5eeda));
    eqAnalyserButton.setColour (juce::TextButton::textColourOnId,  juce::Colour (0xffd9bc7c));
    eqAnalyserButton.setClickingTogglesState (true);
    eqAnalyserButton.setToggleState (true, juce::dontSendNotification);
    eqAnalyserButton.onClick = [this]
    {
        eqDisplay.analyserPost = eqAnalyserButton.getToggleState();
        eqAnalyserButton.setButtonText (eqDisplay.analyserPost ? "POST" : "PRE");
        eqDisplay.repaint();
    };
    addChildComponent (eqAnalyserButton);

    eqBandReadout.setJustificationType (juce::Justification::centredLeft);
    eqBandReadout.setFont (TLMLookAndFeel::makeFont (11.5f, true));   // v0.17.5: smaller (Sam)
    eqBandReadout.setColour (juce::Label::textColourId, juce::Colour (0xfff5eeda));
    addChildComponent (eqBandReadout);
    for (auto* l : { &eqQLabel, &eqDynThrLabel, &eqDynRangeLabel, &eqOutLabel })
    {
        l->setJustificationType (juce::Justification::centred);
        l->setFont (TLMLookAndFeel::makeFont (9.0f, true, 0.12f));   // v0.17.5: smaller (Sam)
        l->setColour (juce::Label::textColourId, juce::Colour (0xfff5eeda).withAlpha (0.85f));
        addChildComponent (l);
    }
    eqQLabel.setText ("Q", juce::dontSendNotification);
    eqDynThrLabel.setText ("DYN THR", juce::dontSendNotification);
    eqDynRangeLabel.setText ("DYN RANGE", juce::dontSendNotification);
    eqOutLabel.setText ("OUTPUT", juce::dontSendNotification);
    selectEqBand (eqDisplay.selected);

    setupUnitKnob (pultLowBoost,  TLMParams::pultLowBoost,  pultLowBoostAtt);
    setupUnitKnob (pultLowAtten,  TLMParams::pultLowAtten,  pultLowAttenAtt);
    setupUnitKnob (pultHighBoost, TLMParams::pultHighBoost, pultHighBoostAtt);
    setupUnitKnob (pultBandwidth, TLMParams::pultBandwidth, pultBandwidthAtt);
    setupUnitKnob (pultHighAtten, TLMParams::pultHighAtten, pultHighAttenAtt);

    paraUnitButton.setClickingTogglesState (true);
    pultUnitButton.setClickingTogglesState (true);
    paraUnitButton.onClick = [this] { eqUnit = 0; applyView(); };
    pultUnitButton.onClick = [this] { eqUnit = 1; applyView(); };
    for (auto* b : { &paraUnitButton, &pultUnitButton, &paraOnButton, &pultOnButton })
    {
        b->getProperties().set ("flatBar", 1);
        b->setColour (juce::TextButton::textColourOffId, juce::Colour (0xfff5eeda));
        b->setColour (juce::TextButton::textColourOnId,  juce::Colour (0xffd9bc7c));
        addChildComponent (b);
    }
    paraOnButton.setClickingTogglesState (true);
    pultOnButton.setClickingTogglesState (true);
    paraOnAtt = std::make_unique<ButtonAttachment> (processor.apvts, TLMParams::eq2On, paraOnButton);
    pultOnAtt = std::make_unique<ButtonAttachment> (processor.apvts, TLMParams::pultOn, pultOnButton);

    // stepped selectors (choice parameters) on both EQ units + cab mics
    auto setupChoice = [this] (juce::ComboBox& box, const char* paramId,
                               std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& att)
    {
        if (auto* prm = processor.apvts.getParameter (paramId))
            box.addItemList (prm->getAllValueStrings(), 1);
        box.setColour (juce::ComboBox::backgroundColourId, juce::Colours::black.withAlpha (0.45f));
        box.setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.35f));
        box.setColour (juce::ComboBox::textColourId, juce::Colour (0xfff5eeda));
        box.setColour (juce::ComboBox::arrowColourId, juce::Colour (0xfff5eeda));
        addChildComponent (box);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, paramId, box);
    };
    setupChoice (pultLowFreqBox,  TLMParams::pultLowFreq,  pultLowFreqAtt);
    setupChoice (pultHighFreqBox, TLMParams::pultHighFreq, pultHighFreqAtt);
    setupChoice (pultAttenSelBox, TLMParams::pultAttenSel, pultAttenSelAtt);

    // ---- v0.13 CAB view: mic columns + room send -------------------------
    setupChoice (micATypeBox, TLMParams::micAType, micATypeAtt);
    setupChoice (micBTypeBox, TLMParams::micBType, micBTypeAtt);
    // v0.17.6 factory cab IR selector (v0.17.7 default: Darwin 2x12)
    setupChoice (cabIrBox, TLMParams::cabIr, cabIrAtt);
    cabIrBox.setTooltip ("Factory cab IR - Darwin 2x12 is the default; Modelled is the built-in cab");
    cabIrBox.onChange = [this]
    {
        processor.applyCabIrSelection (juce::jlimit (0, 19, cabIrBox.getSelectedItemIndex()));
    };
    setupUnitKnob (micAPos,      TLMParams::micAPos,   micAPosAtt);
    setupUnitKnob (micADist,     TLMParams::micADist,  micADistAtt);
    setupUnitKnob (micALevel,    TLMParams::micALevel, micALevelAtt);
    setupUnitKnob (micBPos,      TLMParams::micBPos,   micBPosAtt);
    setupUnitKnob (micBDist,     TLMParams::micBDist,  micBDistAtt);
    setupUnitKnob (micBLevel,    TLMParams::micBLevel, micBLevelAtt);
    setupUnitKnob (roomSendKnob, TLMParams::roomSend,  roomSendAtt);
    // v0.17.4 (Sam, CAB Variant A): the CAB knobs use the cream/gold
    // amp-knob painter like the head knobs (was the black knurled
    // "mic" painter); their tick rings are painted by the backdrop.
    for (auto* k : { &micAPos, &micADist, &micALevel, &micBPos, &micBDist, &micBLevel, &roomSendKnob })
        k->getProperties().set ("knob", "amp");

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
    audioSettingsNote.setText ("Inside a DAW, audio + MIDI are set in your DAW.",
                               juce::dontSendNotification);
   #endif
    addChildComponent (audioSettingsNote);

    // ---- v0.17.3 SETTINGS: WINDOW SIZE segmented control (Sam) -------
    // 30% / 50% / 70% / 100% of the 1280x880 design size, default
    // 70% since v0.17.4 (refreshSizeButtons highlights the step the
    // processor holds, so the default highlight follows it).
    sizeLabel.setText ("WINDOW SIZE", juce::dontSendNotification);
    sizeLabel.setJustificationType (juce::Justification::centred);
    sizeLabel.setColour (juce::Label::textColourId, juce::Colour (0xffd9bc7c));
    sizeLabel.setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    sizeLabel.setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    sizeLabel.setInterceptsMouseClicks (false, false);
    addChildComponent (sizeLabel);
    for (int i = 0; i < 4; ++i)
    {
        auto& b = sizeButtons[(size_t) i];
        b.setButtonText (juce::String (juce::roundToInt (TLMAmpAudioProcessor::windowScales[i] * 100.0)) + "%");
        b.getProperties().set ("flatBar", 1);
        b.setColour (juce::TextButton::textColourOffId, juce::Colour (0xfff5eeda));
        b.setColour (juce::TextButton::textColourOnId,  juce::Colour (0xffd9bc7c));
        b.setClickingTogglesState (true);
        b.setRadioGroupId (7717);
        b.onClick = [this, i]
        {
            const double s = TLMAmpAudioProcessor::windowScales[i];
            processor.setWindowScale (s);
            setSize (juce::roundToInt (AmpLayout::W * s),
                     juce::roundToInt (AmpLayout::H * s));
            refreshSizeButtons();
        };
        addChildComponent (b);   // applyView() reveals them on SETTINGS
    }
    refreshSizeButtons();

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

    // ---- top bar: v0.8 flat styling - translucent pills + plain text over the photo ----
    {
        const auto barText = juce::Colour (0xfff5eeda);
        for (auto* b : { &prevButton, &nextButton, &saveButton, &saveAsButton, &deleteButton, &namLoadButton, &namClearButton, &irLoadButton, &irClearButton, &tunerButton, &modeButton,
                         &ampViewButton, &pedalsViewButton, &eqViewButton, &cabViewButton, &fxsViewButton, &settingsButton })
        {
            b->getProperties().set ("flatBar", 1);   // TLMLookAndFeel draws these flat (see isFlatBarButton)
            b->setColour (juce::TextButton::textColourOffId, barText);
            b->setColour (juce::TextButton::textColourOnId, barText);
        }
        presetBox.setColour (juce::ComboBox::backgroundColourId, juce::Colours::black.withAlpha (0.45f));
        presetBox.setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.35f));
        presetBox.setColour (juce::ComboBox::textColourId, barText);
        presetBox.setColour (juce::ComboBox::arrowColourId, barText);

        // v0.17.3 (Sam): no NAM/IR status text in the bar. Loaded
        // state reads on the button itself: toggle state on = the
        // flat-bar gold rim (TLMLookAndFeel) + gold text here; the
        // name/status lives on the tooltip, errors pop a dialog.
        namLoadButton.setColour (juce::TextButton::textColourOnId, juce::Colour (0xffd9bc7c));
        irLoadButton .setColour (juce::TextButton::textColourOnId, juce::Colour (0xffd9bc7c));
    }

    // (re-assert after the flat-bar styling above, which sets both text
    // colours on every bar button including the pills)
    {
        juce::TextButton* pills[5] = { &ampViewButton, &pedalsViewButton, &eqViewButton, &cabViewButton, &fxsViewButton };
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
    namClearButton.setTooltip ("Clear NAM - back to the built-in amp");

    // ---- top bar: cab IR ------------------------------------------------------------------------
    irLoadButton.onClick  = [this] { chooseIr(); };
    irClearButton.onClick = [this] { processor.clearIr(); updateIrDisplay(); };
    irClearButton.setTooltip ("Clear IR - back to the built-in cab");

    // tuner (v0.17.9 Variant C card; mute only while the card is open
    // with speaker + Live both off) and stereo/mono switch
    tunerButton.setClickingTogglesState (true);
    tunerButton.onClick = [this] { refreshTunerState(); };
    addChildComponent (tunerDisplay);
    addChildComponent (liveIndicator);
    tunerDisplay.setLive (processor.isTunerLive());
    tunerDisplay.setSpeaker (processor.isTunerSpeaker());
    tunerDisplay.setRef (processor.getTunerRef());
    tunerDisplay.setShowHz (processor.isTunerShowHz(), false);
    tunerDisplay.onClose = [this]
    {
        tunerButton.setToggleState (false, juce::dontSendNotification);
        refreshTunerState();
    };
    tunerDisplay.onLiveChanged = [this] (bool on)
    {
        processor.setTunerLive (on);
        refreshTunerState();
    };
    tunerDisplay.onSpeakerChanged = [this] (bool on)
    {
        processor.setTunerSpeaker (on);
        refreshTunerState();
    };
    tunerDisplay.onRefChanged = [this] (float r) { processor.setTunerRef (r); };
    tunerDisplay.onShowHzChanged = [this] (bool h) { processor.setTunerShowHz (h); };
    refreshTunerState();

    modeButton.setClickingTogglesState (true);
    modeAtt = std::make_unique<ButtonAttachment> (processor.apvts, TLMParams::stereo, modeButton);

    processor.getNam().addChangeListener (this);
    processor.getRtn (0).addChangeListener (this);
    processor.getRtn (1).addChangeListener (this);

    // ---- v0.17: meters, A/B compare, preset browser ----------------------
    addAndMakeVisible (inIndicator);
    addAndMakeVisible (outIndicator);
    for (auto* b : { &abButtonA, &abButtonB, &browseButton })
    {
        b->getProperties().set ("flatBar", 1);
        b->setColour (juce::TextButton::textColourOffId, juce::Colour (0xfff5eeda));
        b->setColour (juce::TextButton::textColourOnId, juce::Colour (0xffd9bc7c));
        addAndMakeVisible (b);
    }
    abButtonA.setClickingTogglesState (true);
    abButtonB.setClickingTogglesState (true);
    abButtonA.setToggleState (true, juce::dontSendNotification);
    abButtonA.onClick = [this] { switchAb (0); };
    abButtonB.onClick = [this] { switchAb (1); };
    browseButton.onClick = [this] { openBrowser (! browserPanel.isVisible()); };

    addChildComponent (browserPanel);
    browserSearch.setTextToShowWhenEmpty ("Search presets...", juce::Colours::white.withAlpha (0.5f));
    browserSearch.onTextChange = [this] { refreshBrowser(); };
    addChildComponent (browserSearch);
    browserList.setModel (this);
    browserList.setRowHeight (30);
    browserList.setColour (juce::ListBox::backgroundColourId, juce::Colours::black.withAlpha (0.25f));
    browserList.setColour (juce::ListBox::outlineColourId, juce::Colours::white.withAlpha (0.25f));
    addChildComponent (browserList);
    {
        const char* tags[7] = { "All", "R&B", "Indie", "Clean", "Drive", "User", "Favourites" };
        for (int i = 0; i < 7; ++i)
        {
            auto& b = browserTagButtons[(size_t) i];
            b.setButtonText (tags[i]);
            b.getProperties().set ("flatBar", 1);
            b.setColour (juce::TextButton::textColourOffId, juce::Colour (0xfff5eeda));
            b.setColour (juce::TextButton::textColourOnId, juce::Colour (0xffd9bc7c));
            b.setClickingTogglesState (true);
            b.setToggleState (i == 0, juce::dontSendNotification);
            b.onClick = [this, i, tags]
            {
                browserTag = tags[i];
                for (int j = 0; j < 7; ++j)
                    browserTagButtons[(size_t) j].setToggleState (j == i, juce::dontSendNotification);
                refreshBrowser();
            };
            addChildComponent (b);
        }
    }
    for (auto* b : { &browserFavButton, &browserLoadButton, &browserCloseButton })
    {
        b->getProperties().set ("flatBar", 1);
        b->setColour (juce::TextButton::textColourOffId, juce::Colour (0xfff5eeda));
        b->setColour (juce::TextButton::textColourOnId, juce::Colour (0xfff5eeda));
        addChildComponent (b);
    }
    browserCloseButton.onClick = [this] { openBrowser (false); };
    browserLoadButton.onClick = [this]
    {
        const int row = browserList.getSelectedRow();
        if (row >= 0 && row < browserEntries.size())
        {
            processor.getPresets().load (browserEntries[row]);
            refreshPresetList();
        }
    };
    browserFavButton.onClick = [this]
    {
        const int row = browserList.getSelectedRow();
        if (row >= 0 && row < browserEntries.size())
        {
            processor.getPresets().toggleFavourite (browserEntries[row].name);
            refreshBrowser();
        }
    };

    // ---- v0.17 SETTINGS side panels ---------------------------------------
    addChildComponent (rtnPanel);
    addChildComponent (fxPanel);
    auto styleFlat = [] (juce::TextButton& b)
    {
        b.getProperties().set ("flatBar", 1);
        b.setColour (juce::TextButton::textColourOffId, juce::Colour (0xfff5eeda));
        b.setColour (juce::TextButton::textColourOnId, juce::Colour (0xffd9bc7c));
    };
    for (int slot = 0; slot < 2; ++slot)
    {
        styleFlat (rtnLoadButton[slot]);
        styleFlat (rtnClearButton[slot]);
        rtnLoadButton[slot].onClick = [this, slot] { chooseRtn (slot); };
        rtnClearButton[slot].onClick = [this, slot] { processor.clearRtn (slot); updateRtnDisplay(); };
        addChildComponent (rtnLoadButton[slot]);
        addChildComponent (rtnClearButton[slot]);
        rtnLabel[slot].setJustificationType (juce::Justification::centred);
        rtnLabel[slot].setFont (TLMLookAndFeel::makeFont (11.0f, true));
        rtnLabel[slot].setColour (juce::Label::textColourId, juce::Colour (0xfff5eeda));
        rtnLabel[slot].setMinimumHorizontalScale (0.65f);
        addChildComponent (rtnLabel[slot]);
    }
    // v0.17.3 (Sam): SETTINGS knobs in the cream/gold amp-knob style
    // (round, premium) instead of the black barrel knobs, and labels
    // with NO black background bar (the LookAndFeel label default).
    auto styleSettingsKnob = [] (juce::Slider& k)
    {
        k.getProperties().set ("knob", "amp");   // cream Fender-style knob
    };
    auto styleSettingsLabel = [] (juce::Label& l)
    {
        l.setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        l.setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    };
    for (auto* l : { &rtnLabel[0], &rtnLabel[1], &diLabel, &fxNoteLabel })
        styleSettingsLabel (*l);

    setupUnitKnob (rtnBlendKnob, TLMParams::rtnBlend, rtnBlendAtt);
    styleSettingsKnob (rtnBlendKnob);
    rtnBlendLabel.setText ("BLEND A-B", juce::dontSendNotification);
    rtnBlendLabel.setJustificationType (juce::Justification::centred);
    rtnBlendLabel.setFont (TLMLookAndFeel::makeFont (11.0f, true, 0.1f));
    rtnBlendLabel.setColour (juce::Label::textColourId, juce::Colour (0xfff5eeda));
    styleSettingsLabel (rtnBlendLabel);
    addChildComponent (rtnBlendLabel);

    // TREMOLO/SPRING moved to the FXS view (v0.17.3, Sam); tube and
    // warmth stay here.
    setupUnitKnob (tubeKnob,       TLMParams::tubeAmt,    tubeAtt);
    setupUnitKnob (warmthKnob,     TLMParams::warmthAmt,  warmthAtt);
    setupUnitKnob (sagKnob,        TLMParams::sagAmt,     sagAtt);   // v0.17.10 power-amp sag (0 = v0.17.9 exact)
    styleSettingsKnob (tubeKnob);
    styleSettingsKnob (warmthKnob);
    styleSettingsKnob (sagKnob);
    sagKnob.setTooltip ("Power-amp sag / bias / speaker load. 1 = subtle default, 0 = exact v0.17.9 sound");
    {
        juce::Label* labels[3] = { &tubeLabel, &warmthLabel, &sagLabel };
        const char* texts[3] = { "TUBE", "WARMTH", "SAG" };
        for (int i = 0; i < 3; ++i)
        {
            labels[i]->setText (texts[i], juce::dontSendNotification);
            labels[i]->setJustificationType (juce::Justification::centred);
            labels[i]->setFont (TLMLookAndFeel::makeFont (10.5f, true, 0.08f));
            labels[i]->setColour (juce::Label::textColourId, juce::Colour (0xfff5eeda));
            styleSettingsLabel (*labels[i]);
            addChildComponent (labels[i]);
        }
    }
    styleFlat (diRecordButton);
    diRecordButton.setClickingTogglesState (true);
    diRecordButton.onClick = [this]
    {
        if (processor.isDiRecording())
            processor.stopDiRecording();
        else
            processor.startDiRecording();
        diRecordButton.setToggleState (processor.isDiRecording(), juce::dontSendNotification);
    };
    addChildComponent (diRecordButton);
    // v0.17.10 preset loudness match toggle (default ON; session setting)
    styleFlat (loudMatchButton);
    loudMatchButton.setClickingTogglesState (true);
    loudMatchButton.setTooltip ("Preset loudness match: switching presets keeps the level you were playing at (no volume jumps). Off = presets exactly as saved");
    addChildComponent (loudMatchButton);
    loudMatchAtt = std::make_unique<ButtonAttachment> (processor.apvts, TLMParams::loudMatch, loudMatchButton);
    diLabel.setJustificationType (juce::Justification::centred);
    diLabel.setFont (TLMLookAndFeel::makeFont (10.5f, false));
    diLabel.setColour (juce::Label::textColourId, juce::Colour (0xfff5eeda).withAlpha (0.8f));
    diLabel.setMinimumHorizontalScale (0.65f);
    diLabel.setText (processor.isStandalone()
                         ? "Clean DI to ~/Music/TLM AMP DI"
                         : "DI recording is standalone-only (record DI in your DAW)",
                     juce::dontSendNotification);
    addChildComponent (diLabel);
    fxNoteLabel.setText ("Right-click any knob: MIDI Learn. Double-click: reset.",
                         juce::dontSendNotification);
    fxNoteLabel.setJustificationType (juce::Justification::centred);
    fxNoteLabel.setFont (TLMLookAndFeel::makeFont (10.5f, false));
    fxNoteLabel.setColour (juce::Label::textColourId, juce::Colour (0xfff5eeda).withAlpha (0.75f));
    addChildComponent (fxNoteLabel);

    // ---- v0.17.5 INPUT CALIBRATION (SETTINGS entry + wizard) --------
    // ASSUMED PROCESSOR API (parallel DSP agent; parent integrates):
    //   float getInputCalibTrimDb() const;        // saved trim, dB
    //   void  setInputCalibTrimDb (float db);     // apply + persist
    //   void  resetInputCalibTrim();              // back to 0 dB + persist
    //   float getInputPeakDb() const;             // peak-hold input dBFS
    //                                             // AFTER current trim,
    //                                             // since resetInputPeakHold()
    //   void  resetInputPeakHold();
    //   bool  loadFactoryHighGainCapture();       // bundled MIT capture
    calibTitleLabel.setText ("INPUT CALIBRATION", juce::dontSendNotification);
    calibTitleLabel.setJustificationType (juce::Justification::centred);
    calibTitleLabel.setFont (TLMLookAndFeel::makeFont (11.0f, true, 0.14f));
    calibTitleLabel.setColour (juce::Label::textColourId, juce::Colour (0xffd9bc7c));
    styleSettingsLabel (calibTitleLabel);
    addChildComponent (calibTitleLabel);
    calibTrimLabel.setJustificationType (juce::Justification::centred);
    calibTrimLabel.setFont (TLMLookAndFeel::makeFont (11.0f, false));
    calibTrimLabel.setColour (juce::Label::textColourId, juce::Colour (0xfff5eeda).withAlpha (0.85f));
    styleSettingsLabel (calibTrimLabel);
    addChildComponent (calibTrimLabel);
    styleFlat (calibButton);
    styleFlat (calibResetButton);
    calibButton.onClick = [this] { openCalibration(); };
    calibResetButton.onClick = [this]
    {
        processor.setPluginInputDb (0.0f);   // v0.17.15: reset corner INPUT
        refreshCalibReadout();
    };
    addChildComponent (calibButton);
    addChildComponent (calibResetButton);
    refreshCalibReadout();

    // v0.17.5: factory high-gain capture (bundled MIT model) loader,
    // in the CAPTURE MODELS panel under BLEND.
    styleFlat (factoryGainButton);
    factoryGainButton.setTooltip ("Load the bundled factory high-gain capture");
    factoryGainButton.onClick = [this]
    {
        if (processor.loadFactoryHighGain())
            updateNamDisplay();
    };
    addChildComponent (factoryGainButton);

    calibWizard.onCancel = [this] { closeCalibration (false); };
    calibWizard.onDone   = [this] { closeCalibration (true); };
    addChildComponent (calibWizard);   // shown over the AMP view only

    refreshPresetList();
    updateNamDisplay();
    updateIrDisplay();
    applyAmpHead (juce::jlimit (0, TLMParams::numAmpModels - 1, (int) processor.apvts.getRawParameterValue (TLMParams::voice)->load()));
    applyView();

    // v0.10: resizable window, aspect locked to the 1280x880 design.
    // v0.17.3 (Sam): opens at the chosen WINDOW SIZE step (30/50/70/
    // 100%, default 70% since v0.17.4).
    // Dragging the corner still works (30%..130%, aspect locked) but
    // does not change the saved step: the next open returns to the
    // step chosen in SETTINGS.
    setResizable (true, true);
    setResizeLimits (384, 264, 1664, 1144);
    if (auto* cst = getConstrainer())
        cst->setFixedAspectRatio ((double) AmpLayout::W / (double) AmpLayout::H);
    {
        const double s = processor.getWindowScale();
        setSize (juce::roundToInt (AmpLayout::W * s),
                 juce::roundToInt (AmpLayout::H * s));
    }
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
    const bool pedalsView = (view == View::pedals);
    const bool eq     = (view == View::eq);
    const bool cab    = (view == View::cab);
    const bool fxs    = (view == View::fxs);

    if (view != View::settings)
        lastMainView = view;   // SETTINGS toggles back to here

    backdrop.setViewMode (amp ? 0 : pedalsView ? 1 : view == View::settings ? 2 : eq ? 3 : cab ? 4 : 5);
    backdrop.setEqUnit (eqUnit,
                        processor.apvts.getRawParameterValue (TLMParams::eq2On)->load() > 0.5f,
                        processor.apvts.getRawParameterValue (TLMParams::pultOn)->load() > 0.5f);

    for (auto* k : { &inputKnob, &gainKnob, &bassKnob, &midKnob, &trebleKnob, &presenceKnob, &outputKnob, &voiceKnob })
        k->setVisible (amp || cab);
    ampNameLabel.setVisible (false);   // v0.16.2: the head names row under the stack carries the name now
    powerSwitch.setVisible (amp || cab);
    lamp.setVisible (false);   // v0.17.9: LED dot is part of the power button now
    brightSwitch.setVisible (amp || cab);
    layoutAmpControls();
    for (auto& b : headButtons)
        b.setVisible (amp);
    // LOCK HEAD is in the bottom bar (all views) - nothing to toggle.

    for (auto& p : this->pedals)
        p->setVisible (pedalsView);
    if (pedalsView)
        layoutPedals();

    // FXS view (v0.17.1)
    for (auto& p : fxsPedals)
        p->setVisible (fxs);

    // simple gate (v0.17.3): in the bottom bar, visible in all views -
    // nothing to toggle here.

    // EQ view: the unit switch + the shown unit's controls
    paraUnitButton.setVisible (eq);
    pultUnitButton.setVisible (eq);
    paraUnitButton.setToggleState (eqUnit == 0, juce::dontSendNotification);
    pultUnitButton.setToggleState (eqUnit == 1, juce::dontSendNotification);
    const bool para = eq && eqUnit == 0, pult = eq && eqUnit == 1;
    eqDisplay.setVisible (para);
    eqShapeBox.setVisible (para);
    eqModeBox.setVisible (para);
    eqSlopeBox.setVisible (para);
    eqQKnob.setVisible (para);
    eqDynThrKnob.setVisible (para);
    eqDynRangeKnob.setVisible (para);
    eqOutKnob.setVisible (para);
    eqBandOnButton.setVisible (para);
    eqAnalyserButton.setVisible (para);
    eqBandReadout.setVisible (para);
    eqQLabel.setVisible (para);
    eqDynThrLabel.setVisible (para);
    eqDynRangeLabel.setVisible (para);
    eqOutLabel.setVisible (para);
    paraOnButton.setVisible (para);
    if (para)
        refreshEqReadout();
    pultLowBoost.setVisible (pult);
    pultLowAtten.setVisible (pult);
    pultHighBoost.setVisible (pult);
    pultBandwidth.setVisible (pult);
    pultHighAtten.setVisible (pult);
    pultLowFreqBox.setVisible (pult);
    pultHighFreqBox.setVisible (pult);
    pultAttenSelBox.setVisible (pult);
    pultOnButton.setVisible (pult);

    // CAB view
    if (cab)
        backdrop.setCabMicPositions (processor.apvts.getRawParameterValue (TLMParams::micAPos)->load() / 10.0f,
                                     processor.apvts.getRawParameterValue (TLMParams::micBPos)->load() / 10.0f);
    micATypeBox.setVisible (cab);
    micBTypeBox.setVisible (cab);
    for (auto& b : cabSizeButtons)
        b.setVisible (cab);
    cabIrBox.setVisible (cab);
    if (cab)
        backdrop.setCabSize (juce::jlimit (0, 2, (int) processor.apvts.getRawParameterValue (TLMParams::cabSize)->load()));
    for (auto* k : { &micAPos, &micADist, &micALevel, &micBPos, &micBDist, &micBLevel, &roomSendKnob })
        k->setVisible (cab);

    audioSettingsButton.setVisible (view == View::settings);
    audioSettingsNote.setVisible (view == View::settings);
    sizeLabel.setVisible (view == View::settings);
    for (auto& b : sizeButtons)
        b.setVisible (view == View::settings);
    if (view == View::settings)
        refreshSizeButtons();

    // v0.17 SETTINGS side panels
    const bool settings = (view == View::settings);
    rtnPanel.setVisible (settings);
    fxPanel.setVisible (settings);
    for (int slot = 0; slot < 2; ++slot)
    {
        rtnLoadButton[slot].setVisible (settings);
        rtnClearButton[slot].setVisible (settings);
        rtnLabel[slot].setVisible (settings);
    }
    rtnBlendKnob.setVisible (settings);
    rtnBlendLabel.setVisible (settings);
    for (auto* k : { &tubeKnob, &warmthKnob, &sagKnob })
        k->setVisible (settings);
    for (auto* l : { &tubeLabel, &warmthLabel, &sagLabel, &diLabel, &fxNoteLabel })
        l->setVisible (settings);
    diRecordButton.setVisible (settings);
    loudMatchButton.setVisible (settings);
    calibTitleLabel.setVisible (settings);
    calibTrimLabel.setVisible (settings);
    calibButton.setVisible (settings);
    calibResetButton.setVisible (settings);
    factoryGainButton.setVisible (settings);
    if (settings)
        refreshCalibReadout();
    if (calibActive && view != View::amp)   // leaving AMP cancels the wizard
    {
        calibActive = false;
        calibWizard.setVisible (false);
    }
    if (settings)
        updateRtnDisplay();

    ampViewButton.setToggleState (amp, juce::dontSendNotification);
    pedalsViewButton.setToggleState (pedalsView, juce::dontSendNotification);
    eqViewButton.setToggleState (eq, juce::dontSendNotification);
    cabViewButton.setToggleState (cab, juce::dontSendNotification);
    fxsViewButton.setToggleState (fxs, juce::dontSendNotification);
    settingsButton.setToggleState (view == View::settings, juce::dontSendNotification);

    // v0.17.13: Live Tuner indicator survives view switches on top of
    // any view panel that was raised after it.
    if (processor.isTunerLive())
        liveIndicator.toFront (false);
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
    if (processor.isTunerLive())
        liveIndicator.toFront (false);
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
    std::array<int, 5> next;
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
    processor.setTunerMuted (false);
    processor.getNam().removeChangeListener (this);
    processor.getRtn (0).removeChangeListener (this);
    processor.getRtn (1).removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void TLMAmpAudioProcessorEditor::registerKnob (juce::Slider& s, const char* paramId)
{
    // v0.17: double-click reset to the parameter default, hover value
    // readout (popup display), right-click MIDI Learn.
    if (auto* prm = processor.apvts.getParameter (paramId))
        s.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    s.getProperties().set ("paramId", paramId);
    s.addMouseListener (this, false);
}

void TLMAmpAudioProcessorEditor::setupAmpKnob (juce::Slider& s, const char* paramId, std::unique_ptr<SliderAttachment>& att)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    s.setPopupDisplayEnabled (true, true, this);
    registerKnob (s, paramId);
    addAndMakeVisible (s);
    att = std::make_unique<SliderAttachment> (processor.apvts, paramId, s);
}

// v0.13: the EQ units and the CAB view use rotary knobs in the black
// barrel style (the pedal knob painter) - hardware, not faders.
void TLMAmpAudioProcessorEditor::setupUnitKnob (juce::Slider& s, const char* paramId, std::unique_ptr<SliderAttachment>& att)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    s.getProperties().set ("knob", "pedal");
    s.setPopupDisplayEnabled (true, true, this);
    registerKnob (s, paramId);
    addChildComponent (s);   // applyView() reveals it on its view
    att = std::make_unique<SliderAttachment> (processor.apvts, paramId, s);
}

// v0.10: design-space -> window-space scaler for the resizable window.
// Edges are scaled (not just the origin) so components tile exactly.
juce::Rectangle<int> TLMAmpAudioProcessorEditor::sc (juce::Rectangle<int> r) const
{
    return { juce::roundToInt (r.getX()     * uiScale), juce::roundToInt (r.getY()      * uiScale),
             juce::roundToInt (r.getWidth() * uiScale), juce::roundToInt (r.getHeight() * uiScale) };
}

// v0.14: the head's own controls are visible in the AMP view at full
// size on the stack artwork and, since v0.17.4 (CAB Variant A), small
// and LIVE on the CAB view's head strip - the same knobs/power/lamp/
// bright on the AmpLayout::cabHead* centres the backdrop paints.
void TLMAmpAudioProcessorEditor::layoutAmpControls()
{
    const bool stacked = (view == View::cab);
    int col = 0;
    for (auto* k : { &inputKnob, &gainKnob, &bassKnob, &midKnob, &trebleKnob, &presenceKnob, &outputKnob, &voiceKnob })
    {
        const int i = col++;
        k->setBounds (stacked ? sc (juce::Rectangle<int> (32, 32).withCentre (AmpLayout::cabHeadKnobCentre (i)))
                              : sc (juce::Rectangle<int> (54, 54).withCentre (AmpLayout::panelKnobCentre (i))));
    }
    if (stacked)
    {
        powerSwitch.setBounds (sc (juce::Rectangle<int> (28, 46).withCentre ({ AmpLayout::cabPowerCentre().x, 136 })));   // v0.17.9 LED + round button
        lamp.setBounds (sc (juce::Rectangle<int> (20, 20).withCentre (AmpLayout::cabLampCentre())));
        brightSwitch.setBounds (sc (juce::Rectangle<int> (16, 28).withCentre (AmpLayout::cabBrightCentre())));
    }
    else
    {
        powerSwitch.setBounds (sc (juce::Rectangle<int> (36, 54).withCentre ({ AmpLayout::powerCentre().x, 198 })));   // v0.17.9 LED + round button
        lamp.setBounds (sc (juce::Rectangle<int> (28, 28).withCentre (AmpLayout::lampCentre())));
        brightSwitch.setBounds (sc (juce::Rectangle<int> (24, 40).withCentre (AmpLayout::brightCentre())));
    }
}

void TLMAmpAudioProcessorEditor::resized()
{
    uiScale = (float) getWidth() / (float) AmpLayout::W;
    backdrop.setUiScale (uiScale);
    backdrop.setBounds (getLocalBounds());

    // amp knobs on the artwork's panel (v0.10 image-based amp; v0.14 the
    // helper also lays them out small on the CAB view's stacked head)
    layoutAmpControls();
    ampNameLabel.setBounds (sc (juce::Rectangle<int> (102, 16).withCentre ({ AmpLayout::panelKnobCentre (7).x, 308 })));

    tunerDisplay.setBounds (sc (layout.tunerRect));
    // v0.17.9 Live Tuner mini indicator on the bottom black bar (right
    // side, clear of GATE/TUNER/SETTINGS/LOCK HEAD and A/B centre)
    liveIndicator.setBounds (sc ({ 1036, layout.bottomBar.getY() + 7, 216, 26 }));   // v0.17.13: a touch wider, plain note + dot

    for (size_t i = 0; i < headButtons.size(); ++i)
        headButtons[i].setBounds (sc (AmpLayout::headButton ((int) i)));

    // pedals, in their saved visual order
    layoutPedals();

    // top bar (the backdrop's group dividers sit at x=652/806).
    // v0.17.3 (Sam): small INPUT / OUTPUT knobs at the extreme
    // corners, and no status text after LOAD NAM / LOAD IR (it
    // looked cluttered - state is on the buttons + tooltips now).
    // The freed label space lets the whole row re-spread evenly
    // between the corner knobs (x=140..1140, centred) with the
    // preset box back to a comfortable width - nothing overlaps at
    // any window size because everything scales through sc().
    const int y = 26, h = 30;
    // v0.17.4 (Sam): corner knobs a touch bigger, 34 -> 36 px
    // (centres unchanged; labels nudged down clear of the knob).
    // v0.17.9: clean knobs, enlarged again at Sam's request to 54px
    // (centres unchanged), dB readout under each, name under readout
    cornerInputKnob.setBounds  (sc (juce::Rectangle<int> (54, 54).withCentre ({ 42, 31 })));
    cornerInputValue.setBounds (sc ({ 6, 58, 72, 13 }));
    cornerInputLabel.setBounds (sc ({ 6, 71, 72, 13 }));
    cornerOutputKnob.setBounds  (sc (juce::Rectangle<int> (54, 54).withCentre ({ 1238, 31 })));
    cornerOutputValue.setBounds (sc ({ 1202, 58, 72, 13 }));
    cornerOutputLabel.setBounds (sc ({ 1202, 71, 72, 13 }));
    {
        const auto cornerFont = TLMLookAndFeel::makeFont (
            juce::jlimit (6.5f, 9.5f, 9.5f * uiScale), true, 0.18f);
        cornerInputLabel.setFont (cornerFont);
        cornerOutputLabel.setFont (cornerFont);
        cornerInputValue.setFont (cornerFont);
        cornerOutputValue.setFont (cornerFont);
    }

    prevButton.setBounds (sc ({ 140, y, 24, h }));
    presetBox.setBounds (sc ({ 168, y, 180, h }));
    nextButton.setBounds (sc ({ 352, y, 24, h }));
    saveButton.setBounds (sc ({ 380, y, 56, h }));
    saveAsButton.setBounds (sc ({ 440, y, 66, h }));
    deleteButton.setBounds (sc ({ 510, y, 56, h }));
    browseButton.setBounds (sc ({ 570, y, 66, h }));   // v0.17 preset browser

    // v0.17.9 (Sam): horizontal IN/OUT meters removed; one slim
    // monochrome double-line indicator sits beside each corner knob.
    namLoadButton.setBounds (sc ({ 692, y, 100, h }));
    namClearButton.setBounds (sc ({ 796, y, 26, h }));

    irLoadButton.setBounds (sc ({ 842, y, 92, h }));
    irClearButton.setBounds (sc ({ 938, y, 26, h }));

    modeButton.setBounds (sc ({ 984, y, 84, h }));
    // indicators: IN right of the INPUT knob (ends x=69), OUT left
    // of the OUTPUT knob (starts x=1211); clear of the preset row
    // (140..) and STEREO (ends 1068) at every size.
    inIndicator.setBounds  (sc ({ 76, 10, 10, 58 }));
    outIndicator.setBounds (sc ({ 1192, 10, 10, 58 }));

    // view switcher (v0.16.2): the icon row under the head names, which
    // sit under the amp stack (order follows the signal chain:
    // PEDALS | AMP | CAB | EQ | FXS since v0.17.1)
    pedalsViewButton.setBounds (sc ({ 490, 762, 52, 38 }));
    ampViewButton.setBounds (sc ({ 552, 762, 52, 38 }));
    cabViewButton.setBounds (sc ({ 614, 762, 52, 38 }));
    eqViewButton.setBounds (sc ({ 676, 762, 52, 38 }));
    fxsViewButton.setBounds (sc ({ 738, 762, 52, 38 }));

    // FXS view units (v0.17.1)
    for (int i = 0; i < (int) fxsPedals.size(); ++i)
        fxsPedals[(size_t) i]->setBounds (sc ({ AmpLayout::fxsX (i), AmpLayout::fxsRowY (i),
                                                AmpLayout::fxsW, AmpLayout::fxsH }));

    // Bottom bar left cluster (v0.17.3, Sam): GATE pill + small knob +
    // dB readout, then TUNER, SETTINGS and LOCK HEAD - one row, same
    // pill height (26) throughout; A/B compare at the centre.
    {
        const int by = layout.bottomBar.getY() + 7;
        gateOnButton.setBounds   (sc ({ 36, by, 64, 26 }));
        // v0.17.9 (Sam): gate knob enlarged with the corner knobs,
        // 34 -> 38 px (fits the 40px bottom bar; readout nudged right).
        gateThreshKnob.setBounds (sc (juce::Rectangle<int> (38, 38)
                                          .withCentre ({ 121, layout.bottomBar.getCentreY() })));
        gateValueLabel.setBounds (sc ({ 143, by + 3, 63, 20 }));
        tunerButton.setBounds    (sc ({ 214, by, 64, 26 }));
        settingsButton.setBounds (sc ({ 286, by, 108, 26 }));
        lockButton.setBounds     (sc ({ 402, by, 108, 26 }));
    }
    // v0.17 A/B compare in the bottom bar centre
    abButtonA.setBounds (sc ({ 596, layout.bottomBar.getY() + 7, 40, 26 }));
    abButtonB.setBounds (sc ({ 644, layout.bottomBar.getY() + 7, 40, 26 }));

    // EQ view PARAMETRIC (v0.17.2): display + selected-band panel strip
    eqDisplay.setBounds (sc ({ 90, 198, 1100, 402 }));
    eqBandReadout.setBounds (sc ({ 96, 612, 620, 20 }));   // v0.17.5: smaller/tidier
    eqAnalyserButton.setBounds (sc ({ 1108, 608, 76, 28 }));
    eqShapeBox.setBounds (sc ({ 96, 648, 150, 34 }));
    eqModeBox.setBounds  (sc ({ 256, 648, 120, 34 }));
    eqSlopeBox.setBounds (sc ({ 386, 648, 130, 34 }));
    eqBandOnButton.setBounds (sc ({ 526, 648, 110, 34 }));
    eqQKnob.setBounds        (sc (juce::Rectangle<int> (72, 72).withCentre ({ 712, 676 })));
    eqDynThrKnob.setBounds   (sc (juce::Rectangle<int> (72, 72).withCentre ({ 822, 676 })));
    eqDynRangeKnob.setBounds (sc (juce::Rectangle<int> (72, 72).withCentre ({ 932, 676 })));
    eqOutKnob.setBounds      (sc (juce::Rectangle<int> (72, 72).withCentre ({ 1082, 676 })));
    eqQLabel.setBounds        (sc ({ 652, 714, 120, 15 }));   // v0.17.5: smaller, clear of knobs
    eqDynThrLabel.setBounds   (sc ({ 762, 714, 120, 15 }));
    eqDynRangeLabel.setBounds (sc ({ 872, 714, 120, 15 }));
    eqOutLabel.setBounds      (sc ({ 1022, 714, 120, 15 }));
    {
        // v0.17.5: EQ bottom text scales with the window (fixed-size
        // label fonts read oversized/overlapping at 70%), floored so
        // it stays legible at 50%/30%.
        eqBandReadout.setFont (TLMLookAndFeel::makeFont (
            juce::jlimit (7.0f, 11.5f, 11.5f * uiScale), true));
        for (auto* l : { &eqQLabel, &eqDynThrLabel, &eqDynRangeLabel, &eqOutLabel })
            l->setFont (TLMLookAndFeel::makeFont (
                juce::jlimit (6.0f, 9.0f, 9.0f * uiScale), true, 0.12f));
    }
    {
        juce::Slider* pk[5] = { &pultLowBoost, &pultLowAtten, &pultHighBoost, &pultHighAtten, &pultBandwidth };
        const juce::Point<int> pc[5] = { AmpLayout::pultKnobCentre (0), AmpLayout::pultKnobCentre (1),
                                         AmpLayout::pultKnobCentre (2), AmpLayout::pultKnobCentre (3),
                                         AmpLayout::pultBandwidthCentre() };
        for (int i = 0; i < 5; ++i)
            pk[i]->setBounds (sc (juce::Rectangle<int> (76, 76).withCentre (pc[i])));
    }
    pultLowFreqBox.setBounds (sc (AmpLayout::pultLowFreqBox()));
    pultHighFreqBox.setBounds (sc (AmpLayout::pultHighFreqBox()));
    pultAttenSelBox.setBounds (sc (AmpLayout::pultAttenSelBox()));
    paraUnitButton.setBounds (sc ({ 830, 156, 130, 26 }));
    pultUnitButton.setBounds (sc ({ 968, 156, 110, 26 }));
    paraOnButton.setBounds (sc ({ 190, 156, 64, 26 }));
    pultOnButton.setBounds (sc ({ 190, 156, 64, 26 }));

    // CAB view (v0.17.4 Variant A): mic type boxes + big cream/gold
    // knobs in the side columns, ROOM SEND bottom-left - all on the
    // backdrop's AmpLayout centres.
    micATypeBox.setBounds (sc (AmpLayout::micTypeBox (false)));
    micBTypeBox.setBounds (sc (AmpLayout::micTypeBox (true)));
    {
        juce::Slider* mk[3] = { &micAPos, &micADist, &micALevel };
        juce::Slider* mkB[3] = { &micBPos, &micBDist, &micBLevel };
        for (int i = 0; i < 3; ++i)
        {
            mk[i]->setBounds (sc (juce::Rectangle<int> (68, 68).withCentre (AmpLayout::micKnobCentre (false, i))));
            mkB[i]->setBounds (sc (juce::Rectangle<int> (68, 68).withCentre (AmpLayout::micKnobCentre (true, i))));
        }
    }
    roomSendKnob.setBounds (sc (juce::Rectangle<int> (60, 60).withCentre (AmpLayout::roomKnobCentre())));
    for (size_t i = 0; i < cabSizeButtons.size(); ++i)
        cabSizeButtons[i].setBounds (sc (AmpLayout::cabSizeButton ((int) i)));
    cabIrBox.setBounds (sc ({ 1060, 700, 184, 30 }));   // under MIC B column

    // SETTINGS view: the Audio/MIDI button inside the About panel
    audioSettingsButton.setBounds (sc ({ 490, 478, 300, 36 }));
    audioSettingsNote.setBounds (sc ({ 415, 524, 450, 34 }));

    // v0.17.3 WINDOW SIZE segmented control under the note, still
    // inside the About panel (365,215,550,410 -> bottom 625)
    sizeLabel.setBounds (sc ({ 490, 560, 300, 18 }));
    sizeLabel.setFont (TLMLookAndFeel::makeFont (juce::jlimit (7.0f, 11.0f, 11.0f * uiScale), true, 0.14f));
    for (int i = 0; i < 4; ++i)
        sizeButtons[(size_t) i].setBounds (sc ({ 491 + i * 76, 582, 70, 30 }));

    // v0.17.3: gate readout text shrinks with the window so it stays
    // readable inside its bounds at 50% (12px at 100%)
    gateValueLabel.setFont (TLMLookAndFeel::makeFont (juce::jlimit (7.0f, 12.0f, 12.0f * uiScale), true));

    // v0.17 SETTINGS side panels (About stays centred)
    rtnPanel.setBounds (sc ({ 24, 120, 316, 560 }));
    rtnLoadButton[0].setBounds (sc ({ 44, 176, 110, 32 }));
    rtnClearButton[0].setBounds (sc ({ 162, 176, 36, 32 }));
    rtnLabel[0].setBounds (sc ({ 36, 214, 292, 44 }));
    rtnLoadButton[1].setBounds (sc ({ 44, 286, 110, 32 }));
    rtnClearButton[1].setBounds (sc ({ 162, 286, 36, 32 }));
    rtnLabel[1].setBounds (sc ({ 36, 324, 292, 44 }));
    rtnBlendKnob.setBounds (sc (juce::Rectangle<int> (84, 84).withCentre ({ 182, 452 })));
    rtnBlendLabel.setBounds (sc ({ 92, 500, 180, 20 }));
    fxNoteLabel.setBounds (sc ({ 36, 596, 292, 44 }));

    // v0.17.3: right panel shrunk and aligned with the About panel
    // (215..625) now tremolo/spring live in FXS - no empty hole.
    fxPanel.setBounds (sc ({ 940, 215, 316, 410 }));
    // v0.17.10: three AMP POLISH knobs (TUBE / WARMTH / SAG)
    tubeKnob.setBounds (sc (juce::Rectangle<int> (76, 76).withCentre ({ 1000, 330 })));
    warmthKnob.setBounds (sc (juce::Rectangle<int> (76, 76).withCentre ({ 1098, 330 })));
    sagKnob.setBounds (sc (juce::Rectangle<int> (76, 76).withCentre ({ 1196, 330 })));
    tubeLabel.setBounds (sc ({ 952, 378, 96, 18 }));
    warmthLabel.setBounds (sc ({ 1050, 378, 96, 18 }));
    sagLabel.setBounds (sc ({ 1148, 378, 96, 18 }));
    diRecordButton.setBounds (sc ({ 968, 446, 150, 34 }));
    loudMatchButton.setBounds (sc ({ 1128, 446, 116, 34 }));
    diLabel.setBounds (sc ({ 952, 488, 292, 36 }));
    // v0.17.5 INPUT CALIBRATION entry, AMP POLISH panel lower half
    // (panel 940,215,316,410 -> bottom 625; DI label ends 524)
    calibTitleLabel.setBounds (sc ({ 952, 532, 292, 18 }));
    calibTrimLabel.setBounds  (sc ({ 952, 552, 292, 18 }));
    calibButton.setBounds     (sc ({ 968, 576, 150, 32 }));
    calibResetButton.setBounds (sc ({ 1128, 576, 96, 32 }));
    // v0.17.5 factory capture, CAPTURE MODELS panel (blend label ends 520)
    factoryGainButton.setBounds (sc ({ 44, 532, 190, 32 }));
    // v0.17.5 calibration wizard card over the AMP view (approved
    // preview geometry, centred on the stack)
    calibWizard.setBounds (sc ({ 300, 196, 680, 470 }));

    // v0.17 preset browser overlay (centred panel)
    browserPanel.setBounds (sc ({ 340, 110, 600, 620 }));
    browserSearch.setBounds (sc ({ 368, 156, 544, 34 }));
    for (int i = 0; i < 7; ++i)
        browserTagButtons[(size_t) i].setBounds (sc ({ 368 + i * 79, 200, 74, 28 }));
    browserList.setBounds (sc ({ 368, 240, 544, 400 }));
    browserFavButton.setBounds (sc ({ 368, 656, 130, 34 }));
    browserLoadButton.setBounds (sc ({ 640, 656, 120, 34 }));
    browserCloseButton.setBounds (sc ({ 776, 656, 120, 34 }));
}

// v0.17.3: highlight the WINDOW SIZE step currently chosen.
void TLMAmpAudioProcessorEditor::refreshSizeButtons()
{
    const double s = processor.getWindowScale();
    for (int i = 0; i < 4; ++i)
        sizeButtons[(size_t) i].setToggleState (
            std::abs (TLMAmpAudioProcessor::windowScales[i] - s) < 0.01,
            juce::dontSendNotification);
}

// v0.17.2: gate threshold readout (knob 0..10 -> -75..-25 dB, the
// mapping updateParameters has always used).
void TLMAmpAudioProcessorEditor::refreshGateReadout()
{
    const float db = -75.0f + (float) gateThreshKnob.getValue() * 5.0f;
    gateValueLabel.setText (juce::String (db, 1) + " dB", juce::dontSendNotification);
}

// v0.17.5 INPUT CALIBRATION: CALIBRATE (SETTINGS) jumps to the AMP
// view with the frosted wizard over the stack; DONE applies the trim
// that puts the loudest strum at -9 dBFS (centre of the -12..-6
// target zone) and returns to SETTINGS. CANCEL changes nothing.
void TLMAmpAudioProcessorEditor::openCalibration()
{
    calibPeakDb = -60.0f;
    calibStartMs = juce::Time::currentTimeMillis();
    processor.resetCalibPeak();
    view = View::amp;
    applyView();
    calibActive = true;
    calibWizard.setState (-60.0f, -60.0f, processor.getPluginInputDb(), 10, 0.0f);
    calibWizard.setVisible (true);
    calibWizard.toFront (false);
}

void TLMAmpAudioProcessorEditor::closeCalibration (bool apply)
{
    if (apply && calibPeakDb > -39.0f)   // no signal heard: keep old trim
    {
        // calibPeakDb is post-corner-trim (v0.17.15): adjust from current
        const float trim = juce::jlimit (-24.0f, 24.0f,
                                         processor.getPluginInputDb() + (-9.0f - calibPeakDb));
        processor.setPluginInputDb (trim);
    }
    calibActive = false;
    calibWizard.setVisible (false);
    view = View::settings;
    applyView();
    refreshCalibReadout();
}

void TLMAmpAudioProcessorEditor::refreshCalibReadout()
{
    const float trim = processor.getPluginInputDb();
    calibTrimLabel.setText ("Trim  " + juce::String (trim >= 0.0f ? "+" : "")
                                + juce::String (trim, 1) + " dB",
                            juce::dontSendNotification);
}

// v0.17.2: rebind the band-panel controls to the selected EQ band.
void TLMAmpAudioProcessorEditor::selectEqBand (int band)
{
    eqDisplay.selected = juce::jlimit (0, 7, band);
    const int b = eqDisplay.selected;
    auto id = [b] (const char* s) { return TLMParams::eq2Id (b, s); };
    eqShapeAtt.reset(); eqModeAtt.reset(); eqSlopeAtt.reset();
    eqQAtt.reset(); eqDynThrAtt.reset(); eqDynRangeAtt.reset(); eqBandOnAtt.reset();
    eqShapeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, id ("shape"), eqShapeBox);
    eqModeAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, id ("mode"), eqModeBox);
    eqSlopeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, id ("slope"), eqSlopeBox);
    eqQAtt        = std::make_unique<SliderAttachment> (processor.apvts, id ("q"), eqQKnob);
    eqDynThrAtt   = std::make_unique<SliderAttachment> (processor.apvts, id ("dyn_thr"), eqDynThrKnob);
    eqDynRangeAtt = std::make_unique<SliderAttachment> (processor.apvts, id ("dyn_range"), eqDynRangeKnob);
    eqBandOnAtt   = std::make_unique<ButtonAttachment> (processor.apvts, id ("on"), eqBandOnButton);
    registerKnob (eqQKnob, id ("q").toRawUTF8());
    registerKnob (eqDynThrKnob, id ("dyn_thr").toRawUTF8());
    registerKnob (eqDynRangeKnob, id ("dyn_range").toRawUTF8());
    refreshEqReadout();
    eqDisplay.repaint();
}

void TLMAmpAudioProcessorEditor::refreshEqReadout()
{
    const int b = eqDisplay.selected;
    const auto bp = eqDisplay.band (b);
    static const char* shapes[7] = { "BELL", "LOW SHELF", "HIGH SHELF", "LOW CUT",
                                     "HIGH CUT", "NOTCH", "BAND PASS" };
    static const char* modes[5] = { "STEREO", "MID", "SIDE", "LEFT", "RIGHT" };
    const juce::String freq = bp.freq < 1000.0f
        ? juce::String (juce::roundToInt (bp.freq)) + " Hz"
        : juce::String (bp.freq / 1000.0f, 2) + " kHz";
    juce::String text = "BAND " + juce::String (b + 1) + "  " + shapes[juce::jlimit (0, 6, bp.shape)]
                      + "  " + freq;
    if (bp.shape == tlmeq::Bell || bp.shape == tlmeq::LowShelf || bp.shape == tlmeq::HighShelf)
        text += "  " + juce::String (bp.gainDb, 1) + " dB";
    if (bp.shape == tlmeq::LowCut || bp.shape == tlmeq::HighCut)
        text += "  " + juce::String (bp.slopeDbOct) + " dB/oct";
    text += "  Q " + juce::String (bp.q, 2);
    if (bp.dynRangeDb != 0.0f)
        text += "  DYN " + juce::String (bp.dynRangeDb, 1) + " dB @ "
              + juce::String (bp.dynThresholdDb, 0) + " dB";
    text += "  " + juce::String (modes[juce::jlimit (0, 4, bp.chanMode)]);
    if (! bp.enabled)
        text += "  (OFF)";
    if (eqBandReadout.getText() != text)
        eqBandReadout.setText (text, juce::dontSendNotification);
}

//==============================================================================
void TLMAmpAudioProcessorEditor::timerCallback()
{
    for (auto& p : pedals)
        p->pollLed();
    for (auto& p : fxsPedals)
        p->pollLed();

    // v0.14: the compressor pedal's main LED row shows the INPUT SIGNAL
    // level (Sam) - pedal index 1 = Compressor (v0.17.1: gate left the row).
    if (pedals.size() > 1)
        pedals[1]->setSignalDb (processor.compInDb.load());

    // v0.13: keep the EQ backdrop's unit lamps in sync with the parameters
    backdrop.setEqUnit (eqUnit,
                        processor.apvts.getRawParameterValue (TLMParams::eq2On)->load() > 0.5f,
                        processor.apvts.getRawParameterValue (TLMParams::pultOn)->load() > 0.5f);
    if (view == View::eq && eqUnit == 0)
    {
        eqDisplay.repaint();   // analyser + dynamic indicators at timer rate
        refreshEqReadout();
    }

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

    refreshCornerReadouts();
    // one combined level each: inLevel/outLevel already hold the
    // max magnitude across channels (no L/R split, Sam).
    inIndicator.setLevel  (juce::Decibels::gainToDecibels (processor.inLevel.load(),  -60.0f));
    outIndicator.setLevel (juce::Decibels::gainToDecibels (processor.outLevel.load(), -60.0f));

    // v0.17.4 CAB view: the drawn mics slide with POSITION (cheap -
    // the backdrop repaints only when a value actually moved).
    if (view == View::cab)
    {
        backdrop.setCabMicPositions (processor.apvts.getRawParameterValue (TLMParams::micAPos)->load() / 10.0f,
                                     processor.apvts.getRawParameterValue (TLMParams::micBPos)->load() / 10.0f);
        const int cabSz = juce::jlimit (0, 2, (int) processor.apvts.getRawParameterValue (TLMParams::cabSize)->load());
        backdrop.setCabSize (cabSz);
        for (size_t i = 0; i < cabSizeButtons.size(); ++i)
            cabSizeButtons[i].setToggleState ((int) i == cabSz, juce::dontSendNotification);
    }
    {
        const int irSel = juce::jlimit (0, 19, (int) processor.apvts.getRawParameterValue (TLMParams::cabIr)->load());
        if (irSel != processor.getFactoryIrIndex())
            processor.applyCabIrSelection (irSel);
    }
    if (diRecordButton.getToggleState() != processor.isDiRecording())
        diRecordButton.setToggleState (processor.isDiRecording(), juce::dontSendNotification);

    // v0.17.5 calibration wizard: live level + peak-hold + countdown
    if (calibActive)
    {
        const float liveDb = juce::Decibels::gainToDecibels (processor.inLevel.load(), -60.0f);
        // peak + live level are already post-corner-trim (v0.17.15)
        calibPeakDb = juce::jmax (calibPeakDb,
                                  juce::jmax (liveDb, processor.getCalibPeakDb()));
        const float elapsed = (float) (juce::Time::currentTimeMillis() - calibStartMs) / 1000.0f;
        const float trim = juce::jlimit (-24.0f, 24.0f,
                                         processor.getPluginInputDb() + (-9.0f - calibPeakDb));
        calibWizard.setState (liveDb, calibPeakDb, trim,
                              juce::jmax (0, 10 - (int) elapsed),
                              juce::jlimit (0.0f, 1.0f, elapsed / 10.0f));
    }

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

// v0.17.15: corner INPUT/OUTPUT readouts show the trim dB directly
// (the parameters ARE dB now; 0.0 dB = unity).
void TLMAmpAudioProcessorEditor::refreshCornerReadouts()
{
    auto fmt = [] (double dbv)
    {
        return (dbv > 0.05 ? "+" : "") + juce::String (dbv, 1) + " dB";
    };
    cornerInputValue.setText (fmt (cornerInputKnob.getValue()), juce::dontSendNotification);
    cornerOutputValue.setText (fmt (cornerOutputKnob.getValue()), juce::dontSendNotification);
}

// v0.17.9 tuner state machine: capture runs while the card is open OR
// Live Tuner is on; output mutes only while the card is open with the
// speaker toggle off AND Live off (speaker = sound while tuning on the
// card; Live = bottom-bar indicator + sound). v0.17.13: the indicator
// shows whenever Live is on, card open or closed.
void TLMAmpAudioProcessorEditor::refreshTunerState()
{
    const bool cardOpen = tunerButton.getToggleState();
    const bool live = processor.isTunerLive();
    const bool speaker = processor.isTunerSpeaker();
    processor.setTunerOn (cardOpen || live);
    processor.setTunerMuted (cardOpen && ! speaker && ! live);
    tunerDisplay.setVisible (cardOpen);
    if (cardOpen)
        tunerDisplay.toFront (false);
    // v0.17.13 (Sam): show the bottom-bar indicator as soon as Live
    // Tuner is pressed, card open or closed. It used to be hidden
    // while the card was open (live && !cardOpen), so pressing Live
    // Tuner appeared to do nothing on the bottom bar.
    liveIndicator.setVisible (live);
    if (live)
        liveIndicator.toFront (false);
    if (! cardOpen && ! live)
    {
        haveNote = false;
        silentFrames = 0;
        tunerDisplay.setReading (false, 69, 0.0f, 0.0f);
        liveIndicator.setReading (false, 69, 0.0f);
    }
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

    // v0.17: cycfi Q BACF pitch detection (streaming). Feed the newest
    // slice since the last tick; fall back to the old detector if Q has
    // no confident reading yet.
    float freq = 0.0f;
    if (rms > 0.002f)
    {
        if (qDetector == nullptr || std::abs (sr - qSampleRate) > 1.0)
        {
            qSampleRate = sr;
            qDetector = std::make_unique<cycfi::q::pitch_detector> (
                cycfi::q::frequency (50.0f), cycfi::q::frequency (1200.0f),
                (float) sr, cycfi::q::dB (-45.0));
        }
        const int feed = juce::jmin (n, (int) (sr / 12.0) + 64);
        for (int i = n - feed; i < n; ++i)
            (*qDetector) (tunerSamples[(size_t) i]);
        if (qDetector->periodicity() > 0.75f)
            freq = qDetector->get_frequency();
        if (freq <= 0.0f)
            freq = pitchDetector.detect (tunerSamples.data(), n, sr);
    }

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
        const float cents = (smoothedNote - (float) note) * 100.0f;
        tunerDisplay.setReading (true, note, cents, freq);
        liveIndicator.setReading (true, note, cents);
    }
    else if (++silentFrames > 16)                                // ~1.3 s note hold, then blank
    {
        haveNote = false;
        tunerDisplay.setReading (false, 69, 0.0f, 0.0f);
        liveIndicator.setReading (false, 69, 0.0f);
    }
}

void TLMAmpAudioProcessorEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    updateNamDisplay();
    updateRtnDisplay();
}

void TLMAmpAudioProcessorEditor::updateNamDisplay()
{
    auto& nam = processor.getNam();
    const auto text = nam.getDisplayText();
    if (text == lastNamDisplayText)
        return;
    lastNamDisplayText = text;
    const bool failed = text.startsWith ("LOAD FAILED") || text.startsWith ("MISSING:");

    // v0.17.3 (Sam): no status label - loaded state is the gold
    // rim/text on the button, the name/status is its tooltip.
    namLoadButton.setToggleState (nam.isLoaded(), juce::dontSendNotification);
    namLoadButton.setColour (juce::TextButton::textColourOffId,
                             failed ? juce::Colour (0xffff8a7a) : juce::Colour (0xfff5eeda));
    namLoadButton.setTooltip ("NAM: " + text + "\nClick to load a .nam model");
    namLoadButton.repaint();
    namClearButton.setEnabled (nam.isLoaded() || processor.apvts.state.hasProperty ("namPath"));

    // The old label was the only place a load error showed, so a
    // failure now pops a dialog instead (once per distinct error;
    // deferred so it is safe from the constructor / change callback).
    if (failed && text != lastNamErrorShown)
    {
        lastNamErrorShown = text;
        juce::MessageManager::callAsync (
            [safe = juce::Component::SafePointer<TLMAmpAudioProcessorEditor> (this), text]
            {
                if (safe != nullptr)
                    juce::AlertWindow::showAsync (
                        juce::MessageBoxOptions::makeOptionsOk (
                            juce::MessageBoxIconType::WarningIcon, "NAM model not loaded",
                            text + "\n\nThe built-in amp is still playing. "
                                   "Hover LOAD NAM to see this status again.",
                            "OK", safe.getComponent()),
                        nullptr);
            });
    }
    else if (! failed)
    {
        lastNamErrorShown.clear();
    }
}

//==============================================================================
// Presets
void TLMAmpAudioProcessorEditor::refreshPresetList()
{
    entries = processor.getPresets().list();
    presetBox.clear (juce::dontSendNotification);

    // v0.17.13 (Sam): factory presets stay top level; Sam's own saved
    // presets live in a "Mr Thawng" folder (submenu). Item IDs stay
    // entries-index + 1, so prev/next, save, delete and browse are
    // unchanged. User presets arrive alphabetical from PresetManager.
    const auto current = processor.getPresets().getCurrentName();
    juce::PopupMenu mrThawng;
    bool currentIsUser = false;
    for (int i = 0; i < entries.size(); ++i)
    {
        if (entries[i].factory)
            presetBox.addItem (entries[i].name, i + 1);
        else
        {
            mrThawng.addItem (i + 1, entries[i].name);
            if (entries[i].name == current)
                currentIsUser = true;
        }
    }
    if (mrThawng.getNumItems() == 0)
        mrThawng.addItem (0, "(no presets yet)", false, false);   // plain empty state
    presetBox.addSeparator();
    presetBox.getRootMenu()->addSubMenu ("Mr Thawng", mrThawng, true,
                                         juce::Image(), currentIsUser);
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

    // v0.17.13: a factory name saves as "<name> (mine)" - ask before
    // overwriting that file too, not only a same-named user preset.
    const auto effectiveName = pm.isFactoryName (name) ? name + " (mine)" : name;
    if (pm.isUserPreset (effectiveName) && effectiveName != pm.getCurrentName())
    {
        juce::AlertWindow::showAsync (
            juce::MessageBoxOptions::makeOptionsOkCancel (juce::MessageBoxIconType::QuestionIcon, "Overwrite preset?",
                                                          "\"" + effectiveName + "\" already exists.", "Overwrite", "Cancel", this),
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
    if (text == lastIrDisplayText)   // timer polls this at 24 Hz
        return;
    lastIrDisplayText = text;
    const bool failed = text.startsWith ("LOAD FAILED") || text.startsWith ("MISSING:");

    // v0.17.3 (Sam): same as NAM - gold button when an IR is loaded,
    // name/status on the tooltip, error dialog on failure.
    irLoadButton.setToggleState (processor.isIrLoaded(), juce::dontSendNotification);
    irLoadButton.setColour (juce::TextButton::textColourOffId,
                            failed ? juce::Colour (0xffff8a7a) : juce::Colour (0xfff5eeda));
    irLoadButton.setTooltip ("Cab IR: " + text + "\nClick to load a .wav / .aif IR");
    irLoadButton.repaint();
    irClearButton.setEnabled (processor.isIrLoaded() || processor.apvts.state.hasProperty ("irPath"));

    if (failed && text != lastIrErrorShown)
    {
        lastIrErrorShown = text;
        juce::MessageManager::callAsync (
            [safe = juce::Component::SafePointer<TLMAmpAudioProcessorEditor> (this), text]
            {
                if (safe != nullptr)
                    juce::AlertWindow::showAsync (
                        juce::MessageBoxOptions::makeOptionsOk (
                            juce::MessageBoxIconType::WarningIcon, "Cab IR not loaded",
                            text + "\n\nThe built-in cab is still playing. "
                                   "Hover LOAD IR to see this status again.",
                            "OK", safe.getComponent()),
                        nullptr);
            });
    }
    else if (! failed)
    {
        lastIrErrorShown.clear();
    }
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
        if (f.endsWithIgnoreCase (".nam") || f.endsWithIgnoreCase (".aidax")
            || f.endsWithIgnoreCase (".json") || isIrFileName (f))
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
        if (f.endsWithIgnoreCase (".aidax") || f.endsWithIgnoreCase (".json"))
        {
            processor.loadRtnFile (0, juce::File (f));   // drop loads capture A
            updateRtnDisplay();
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

//==============================================================================
// v0.17 A/B compare: two full parameter snapshots. Switching saves the
// current settings into the slot you leave and applies the other slot
// (first visit to B starts from a copy of A).
void TLMAmpAudioProcessorEditor::captureAb (int slot)
{
    abSlot[slot].clear();
    for (auto* prm : processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            abSlot[slot].push_back (rp->getValue());
}

void TLMAmpAudioProcessorEditor::applyAb (int slot)
{
    size_t i = 0;
    for (auto* prm : processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            if (i < abSlot[slot].size())
                rp->setValueNotifyingHost (abSlot[slot][i]);
            ++i;
        }
}

void TLMAmpAudioProcessorEditor::switchAb (int slot)
{
    if (slot == abActive)
    {
        abButtonA.setToggleState (abActive == 0, juce::dontSendNotification);
        abButtonB.setToggleState (abActive == 1, juce::dontSendNotification);
        return;
    }
    captureAb (abActive);
    if (abSlot[slot].empty())
        abSlot[slot] = abSlot[abActive];
    abActive = slot;
    applyAb (slot);
    abButtonA.setToggleState (slot == 0, juce::dontSendNotification);
    abButtonB.setToggleState (slot == 1, juce::dontSendNotification);
}

//==============================================================================
// v0.17 preset browser: search + tag filter + favourites over the same
// preset list as the top-bar combo.
void TLMAmpAudioProcessorEditor::openBrowser (bool open)
{
    browserPanel.setVisible (open);
    browserSearch.setVisible (open);
    browserList.setVisible (open);
    for (auto& b : browserTagButtons)
        b.setVisible (open);
    browserFavButton.setVisible (open);
    browserLoadButton.setVisible (open);
    browserCloseButton.setVisible (open);
    if (open)
    {
        refreshBrowser();
        browserPanel.toFront (false);
        browserSearch.toFront (false);
        browserList.toFront (false);
        for (auto& b : browserTagButtons)
            b.toFront (false);
        browserFavButton.toFront (false);
        browserLoadButton.toFront (false);
        browserCloseButton.toFront (false);
    }
}

void TLMAmpAudioProcessorEditor::refreshBrowser()
{
    const auto all = processor.getPresets().list();
    const auto favs = processor.getPresets().favourites();
    const auto needle = browserSearch.getText().trim().toLowerCase();
    browserEntries.clear();
    for (auto& e : all)
    {
        if (browserTag == "Favourites" && ! favs.contains (e.name))
            continue;
        if (browserTag != "All" && browserTag != "Favourites" && ! e.tags.contains (browserTag))
            continue;
        if (needle.isNotEmpty() && ! e.name.toLowerCase().contains (needle))
            continue;
        browserEntries.add (e);
    }
    browserList.updateContent();
    browserList.repaint();
}

int TLMAmpAudioProcessorEditor::getNumRows()
{
    return browserEntries.size();
}

void TLMAmpAudioProcessorEditor::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= browserEntries.size())
        return;
    const auto& e = browserEntries[row];
    if (selected)
    {
        g.setColour (juce::Colour (0xffd9bc7c).withAlpha (0.35f));
        g.fillRect (0, 0, w, h);
    }
    const bool fav = processor.getPresets().isFavourite (e.name);
    g.setColour (juce::Colour (0xfff5eeda));
    g.setFont (TLMLookAndFeel::makeFont (14.0f, true));
    g.drawText ((fav ? "* " : "") + e.name, 12, 0, w - 190, h,
                juce::Justification::centredLeft, true);
    g.setColour (juce::Colour (0xfff5eeda).withAlpha (0.65f));
    g.setFont (TLMLookAndFeel::makeFont (11.0f, false));
    g.drawText (e.tags.joinIntoString ("  "), w - 178, 0, 166, h,
                juce::Justification::centredRight, true);
}

void TLMAmpAudioProcessorEditor::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    if (row >= 0 && row < browserEntries.size())
    {
        processor.getPresets().load (browserEntries[row]);
        refreshPresetList();
    }
}

//==============================================================================
// v0.17 RTNeural capture loaders (SETTINGS panel)
void TLMAmpAudioProcessorEditor::chooseRtn (int slot)
{
    rtnChooser = std::make_unique<juce::FileChooser> (
        slot == 0 ? "Choose capture model A (.aidax / .json)" : "Choose capture model B (.aidax / .json)",
        processor.getLastRtnFolder(), "*.aidax;*.json");

    rtnChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<TLMAmpAudioProcessorEditor> (this), slot] (const juce::FileChooser& fc)
        {
            if (safe == nullptr)
                return;
            const auto f = fc.getResult();
            if (f.existsAsFile())
            {
                safe->processor.loadRtnFile (slot, f);
                safe->updateRtnDisplay();
            }
        });
}

void TLMAmpAudioProcessorEditor::updateRtnDisplay()
{
    for (int slot = 0; slot < 2; ++slot)
    {
        auto& engine = processor.getRtn (slot);
        const auto text = engine.getDisplayText();
        if (rtnLabel[slot].getText() != text)
            rtnLabel[slot].setText (text, juce::dontSendNotification);
        rtnClearButton[slot].setEnabled (engine.isLoaded()
            || processor.apvts.state.hasProperty (slot == 0 ? "rtnPathA" : "rtnPathB"));
    }
}

//==============================================================================
// v0.17 MIDI Learn: right-click any registered knob.
void TLMAmpAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isRightButtonDown())
        return;
    auto* comp = e.eventComponent;
    if (comp == nullptr)
        return;
    const auto paramId = comp->getProperties().getWithDefault ("paramId", "").toString();
    if (paramId.isEmpty())
        return;

    const int cc = processor.getMidiCcFor (paramId);
    juce::PopupMenu menu;
    menu.addItem (1, processor.getMidiLearnTarget() == paramId
                         ? "MIDI Learn: waiting for CC..."
                         : "MIDI Learn (then move a CC)");
    if (cc >= 0)
        menu.addItem (2, "Clear MIDI CC " + juce::String (cc));
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (comp),
        [safe = juce::Component::SafePointer<TLMAmpAudioProcessorEditor> (this), paramId] (int result)
        {
            if (safe == nullptr)
                return;
            if (result == 1)
                safe->processor.setMidiLearnTarget (paramId);
            else if (result == 2)
                safe->processor.clearMidiLearn (paramId);
        });
}
