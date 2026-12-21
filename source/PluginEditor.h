#pragma once
#include "PluginProcessor.h"
#include "PresetManager.h"
#include "PitchDetector.h"
#include "TLMLookAndFeel.h"
#include "TLMWidgets.h"
#include "AmpBackdrop.h"
#include "TunerDisplay.h"
#include <q/pitch/pitch_detector.hpp>   // cycfi Q (MIT) - v0.17 tuner

// v0.16.2: the BRIGHT toggle on the head's silver strip - a small chrome
// slide toggle (up = on), drawn like the strip hardware in Sam's
// approved preview. Bound to the "bright" parameter by the editor.
class BrightSwitch : public juce::Button
{
public:
    BrightSwitch() : juce::Button ("bright") { setClickingTogglesState (true); }

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto b = getLocalBounds().toFloat();
        const auto c = b.getCentre();
        const float w = 15.0f, h = 27.0f;

        // chrome slot
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd8d8dc), c.x - w * 0.5f, c.y,
                                                 juce::Colour (0xff8e8e96), c.x + w * 0.5f, c.y, false));
        g.fillRoundedRectangle (c.x - w * 0.5f, c.y - h * 0.5f, w, h, w * 0.5f);
        g.setColour (juce::Colour (0xff3c3c42));
        g.drawRoundedRectangle (c.x - w * 0.5f, c.y - h * 0.5f, w, h, w * 0.5f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (c.x - w * 0.28f, c.y - h * 0.36f, w * 0.56f, h * 0.72f, w * 0.28f);

        // nub: up while on, down while off
        const float ny = getToggleState() ? c.y - h * 0.21f : c.y + h * 0.21f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffcfcfc), c.x - 4.0f, ny - 4.0f,
                                                 juce::Colour (0xff9a9aa2), c.x + 4.0f, ny + 5.0f, true));
        g.fillEllipse (c.x - 4.6f, ny - 4.6f, 9.2f, 9.2f);
        g.setColour (juce::Colour (0xff2b2b30));
        g.drawEllipse (c.x - 4.6f, ny - 4.6f, 9.2f, 9.2f, 0.8f);
        if (over)
        {
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            g.fillRoundedRectangle (c.x - w * 0.5f, c.y - h * 0.5f, w, h, w * 0.5f);
        }
    }
};

// v0.17: slim stereo level meter (input + output) for the top bar.
class LevelMeters : public juce::Component
{
public:
    void setLevels (float inDb, float outDb)
    {
        if (std::abs (inDb - in) > 0.5f || std::abs (outDb - out) > 0.5f)
        {
            in = inDb; out = outDb;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat();
        auto drawBar = [&g] (juce::Rectangle<float> r, float db, const char* label)
        {
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillRoundedRectangle (r, 2.0f);
            const float frac = juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
            auto fill = r.withWidth (r.getWidth() * frac);
            g.setColour (db > -3.0f ? juce::Colour (0xffff5a46)
                                     : juce::Colour (0xff7fb069));
            if (fill.getWidth() > 1.0f)
                g.fillRoundedRectangle (fill, 2.0f);
            g.setColour (juce::Colour (0xff43301d));
            g.setFont (TLMLookAndFeel::makeFont (8.0f, true, 0.1f));
            g.drawText (label, r.translated (0.0f, -1.0f).toNearestInt(),
                        juce::Justification::centred, false);
        };
        drawBar (area.removeFromTop (area.getHeight() * 0.5f).reduced (1.0f, 1.5f), in, "IN");
        drawBar (area.reduced (1.0f, 1.5f), out, "OUT");
    }

private:
    float in = -60.0f, out = -60.0f;
};

// v0.17: translucent panel behind the SETTINGS side sections.
class SettingsPanel : public juce::Component
{
public:
    explicit SettingsPanel (juce::String titleIn) : title (std::move (titleIn))
    {
        setInterceptsMouseClicks (false, false);
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.38f));
        g.fillRoundedRectangle (b, 12.0f);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawRoundedRectangle (b, 12.0f, 1.0f);
        g.setColour (juce::Colour (0xffd9bc7c));
        g.setFont (TLMLookAndFeel::makeFont (13.0f, true, 0.14f));
        g.drawText (title, getLocalBounds().removeFromTop (34), juce::Justification::centred, false);
    }

private:
    juce::String title;
};

// v0.17.1: the noise gate's AMP-view panel (Sam: gate is no longer a
// stompbox - a simple control cluster in the cream/gold language).
// Paints the dark rounded panel + captions; the editor places the real
// knobs and ON toggle on top. Design space 424x80, scaled by bounds.
class GatePanel : public juce::Component
{
public:
    GatePanel() { setInterceptsMouseClicks (false, false); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const float u = b.getWidth() / 424.0f;   // design scale
        g.setColour (juce::Colours::black.withAlpha (0.82f));
        g.fillRoundedRectangle (b.reduced (0.5f), 12.0f * u);
        g.setColour (juce::Colour (0xffd9bc7c).withAlpha (0.65f));
        g.drawRoundedRectangle (b.reduced (0.5f), 12.0f * u, 1.2f);
        g.setColour (juce::Colour (0xffd9bc7c));
        g.setFont (TLMLookAndFeel::makeFont (17.0f * u, true, 0.10f));
        g.drawText ("GATE", juce::Rectangle<int> ((int) (18 * u), 0, (int) (72 * u), getHeight()),
                    juce::Justification::centredLeft, false);
        g.setColour (juce::Colour (0xfff5eeda));
        g.setFont (TLMLookAndFeel::makeFont (10.0f * u, true, 0.08f));
        const struct { float cx; const char* t; } caps[] = {
            { 128.0f, "THRESH" }, { 212.0f, "RELEASE" }, { 292.0f, "DEPTH" } };
        for (auto c : caps)
            g.drawText (c.t, juce::Rectangle<int> ((int) ((c.cx - 42.0f) * u), (int) (62.0f * u),
                                                   (int) (84.0f * u), (int) (16.0f * u)),
                        juce::Justification::centred, false);
    }
};

class TLMAmpAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   public juce::FileDragAndDropTarget,
                                   public PedalDragHandler,
                                   private juce::ChangeListener,
                                   private juce::Timer,
                                   private juce::ListBoxModel
{
public:
    explicit TLMAmpAudioProcessorEditor (TLMAmpAudioProcessor&);
    ~TLMAmpAudioProcessorEditor() override;

    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    // PedalDragHandler (v0.8 drag-to-rearrange; visual order only)
    void pedalDragStarted (PedalComponent& pedal) override;
    void pedalDragEnded   (PedalComponent& pedal) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    void setupAmpKnob (juce::Slider& s, const char* paramId, std::unique_ptr<SliderAttachment>& att);
    void applyAmpHead (int voice);
    void selectHead (int index);
    void updateTuner();

    // presets
    void refreshPresetList();
    void syncPresetSelection();
    void stepPreset (int direction);
    void saveCurrent();
    void saveAs();
    void commitSaveAs (const juce::String& name);
    void deleteCurrent();

    // NAM
    void chooseNam();
    void updateNamDisplay();

    // Cab IR
    void chooseIr();
    void updateIrDisplay();

    TLMAmpAudioProcessor& processor;
    TLMLookAndFeel laf;
    AmpLayout layout;

    AmpBackdrop backdrop;

    // amp head
    juce::Slider inputKnob, gainKnob, bassKnob, midKnob, trebleKnob, presenceKnob, outputKnob, voiceKnob;
    std::unique_ptr<SliderAttachment> inputAtt, gainAtt, bassAtt, midAtt, trebleAtt, presenceAtt, outputAtt, voiceAtt;
    juce::Label ampNameLabel;
    PowerSwitch powerSwitch;
    std::unique_ptr<ButtonAttachment> powerAtt;
    JewelLamp lamp;
    BrightSwitch brightSwitch;   // v0.16.2: bright toggle on the strip (left of the knobs)
    std::unique_ptr<ButtonAttachment> brightAtt;
    int shownVoice = -1;

    // amp-head chooser strip (independent of presets) - 3 heads since v0.6
    std::array<juce::TextButton, TLMParams::numAmpModels> headButtons;
    juce::TextButton lockButton { "LOCK HEAD" };

    // top bar: presets, NAM, tuner, stereo/mono
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "SAVE" }, saveAsButton { "SAVE AS" }, deleteButton { "DELETE" };
    juce::ComboBox presetBox;
    juce::Array<PresetManager::Entry> entries;

    juce::TextButton namLoadButton { "LOAD NAM" }, namClearButton { "X" };
    juce::Label namLabel;
    std::unique_ptr<juce::FileChooser> namChooser;

    juce::TextButton irLoadButton { "LOAD IR" }, irClearButton { "X" };
    juce::Label irLabel;
    std::unique_ptr<juce::FileChooser> irChooser;

    juce::TextButton tunerButton { "TUNER" }, modeButton { "STEREO" };
    std::unique_ptr<ButtonAttachment> modeAtt;

    // tuner
    TunerDisplay tunerDisplay;
    PitchDetector pitchDetector;
    std::vector<float> tunerSamples;
    float smoothedNote = 0.0f;
    bool haveNote = false;
    int silentFrames = 0, tickCount = 0;

    // pedals: drive, compressor, chorus, delay, reverb (v0.17.1 - the
    // gate lives on the AMP view, doubler/env/octaver in the FXS view)
    std::vector<std::unique_ptr<PedalComponent>> pedals;
    std::vector<std::unique_ptr<PedalComponent>> fxsPedals;   // env filter, octaver, doubler

    // v0.17.1 gate cluster (AMP view): THRESH knob + small RELEASE /
    // DEPTH knobs + ON toggle, on the GatePanel. Same parameters the
    // old gate pedal used, so presets/state carry over unchanged.
    GatePanel gatePanel;
    juce::Slider gateThreshKnob, gateReleaseKnob, gateDepthKnob;
    std::unique_ptr<SliderAttachment> gateThreshAtt, gateReleaseAtt, gateDepthAtt;
    juce::TextButton gateOnButton { "ON" };
    std::unique_ptr<ButtonAttachment> gateOnAtt;

    // v0.8: on-screen pedal order (pedalOrder[slot] = pedal index). Visual only;
    // mirrored to/from the processor's "pedalOrder" state property.
    std::array<int, 5> pedalOrder { 0, 1, 2, 3, 4 };
    int draggedPedal = -1;   // index into pedals while a drag is in flight
    void layoutPedals();

    // Views (editor-only state, NOT processor parameters). v0.13 view
    // order follows the signal chain (Sam): PEDALS | AMP | CAB | EQ,
    // switched by the pills centred under the title; SETTINGS is switched
    // by the small button in the bottom bar (all views).
    enum class View { amp, pedals, settings, eq, cab, fxs };
    View view = View::amp;
    View lastMainView = View::amp;   // v0.10: SETTINGS toggles back to this view

    // v0.10: the window is resizable (fixed 1280:880 aspect). All child
    // bounds are computed in the 1280x880 design space and passed through
    // sc(); the backdrop paints in design space under the same scale.
    float uiScale = 1.0f;
    juce::Rectangle<int> sc (juce::Rectangle<int> r) const;
    juce::TextButton ampViewButton { "AMP" }, pedalsViewButton { "PEDALS" }, eqViewButton { "EQ" }, cabViewButton { "CAB" }, fxsViewButton { "FXS" };
    juce::TextButton settingsButton;
    void applyView();

    // EQ view (v0.13): two switchable hardware-style units. The unit
    // switch is editor-only; each unit's knobs bind its own parameters.
    int eqUnit = 0;   // 0 = parametric, 1 = Pultec
    juce::TextButton paraUnitButton { "PARAMETRIC" }, pultUnitButton { "PULTEC" };
    juce::TextButton paraOnButton { "ON" }, pultOnButton { "ON" };
    std::unique_ptr<ButtonAttachment> paraOnAtt, pultOnAtt;
    void setupUnitKnob (juce::Slider& s, const char* paramId, std::unique_ptr<SliderAttachment>& att);

    // Parametric unit: 4 x (FREQ + GAIN) knobs, plus the v0.11 master
    // high-pass / low-pass as the unit's side knobs (same eq_hp / eq_lp
    // parameters, now rotary knobs instead of faders) with Hz readouts.
    juce::Slider paraFreq[4], paraGain[4];
    std::unique_ptr<SliderAttachment> paraFreqAtt[4], paraGainAtt[4];
    juce::Slider eqHp, eqLp;
    std::unique_ptr<SliderAttachment> eqHpAtt, eqLpAtt;
    juce::Label eqHpValue, eqLpValue;
    void refreshEqReadouts();
    void layoutAmpControls();   // v0.14: amp knobs/power/lamp on the head in AMP view, and small on the stacked head in CAB view

    // Pultec unit: BOOST / ATTEN / BOOST / ATTEN knobs + BANDWIDTH, and
    // three stepped selectors (combo boxes on the choice parameters).
    juce::Slider pultLowBoost, pultLowAtten, pultHighBoost, pultBandwidth, pultHighAtten;
    std::unique_ptr<SliderAttachment> pultLowBoostAtt, pultLowAttenAtt, pultHighBoostAtt, pultBandwidthAtt, pultHighAttenAtt;
    juce::ComboBox pultLowFreqBox, pultHighFreqBox, pultAttenSelBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> pultLowFreqAtt, pultHighFreqAtt, pultAttenSelAtt;

    // CAB view (v0.13): two mic columns - type selector + POSITION /
    // DISTANCE / LEVEL knobs each - plus the ROOM SEND knob.
    juce::ComboBox micATypeBox, micBTypeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> micATypeAtt, micBTypeAtt;
    juce::Slider micAPos, micADist, micALevel, micBPos, micBDist, micBLevel, roomSendKnob;
    std::unique_ptr<SliderAttachment> micAPosAtt, micADistAtt, micALevelAtt, micBPosAtt, micBDistAtt, micBLevelAtt, roomSendAtt;

    // v0.11 SETTINGS view: Audio/MIDI device settings. In the standalone
    // app the button opens JUCE's device dialog; inside a DAW the host owns
    // those settings, so the button stays hidden and the note explains.
    juce::TextButton audioSettingsButton { "AUDIO / MIDI SETTINGS" };
    juce::Label audioSettingsNote;

    // --- v0.17 additions ---------------------------------------------------
    LevelMeters meters;
    juce::TextButton abButtonA { "A" }, abButtonB { "B" };
    std::vector<float> abSlot[2];
    int abActive = 0;
    void switchAb (int slot);
    void captureAb (int slot);
    void applyAb (int slot);

    juce::TextButton browseButton { "BROWSE" };
    // Preset browser overlay (search + tags + favourites)
    SettingsPanel browserPanel { "PRESETS" };
    juce::TextEditor browserSearch;
    juce::ListBox browserList;
    std::array<juce::TextButton, 7> browserTagButtons;
    juce::TextButton browserFavButton { "FAVOURITE" }, browserLoadButton { "LOAD" },
                     browserCloseButton { "CLOSE" };
    juce::String browserTag = "All";
    juce::Array<PresetManager::Entry> browserEntries;
    void refreshBrowser();
    void openBrowser (bool open);
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;

    // SETTINGS side panels: capture models (left), amp FX + DI (right)
    SettingsPanel rtnPanel { "CAPTURE MODELS" };
    SettingsPanel fxPanel { "AMP FX" };
    juce::TextButton rtnLoadButton[2] { juce::TextButton ("LOAD A"), juce::TextButton ("LOAD B") };
    juce::TextButton rtnClearButton[2] { juce::TextButton ("X"), juce::TextButton ("X") };
    juce::Label rtnLabel[2], rtnBlendLabel, fxNoteLabel, diLabel;
    juce::Slider rtnBlendKnob;
    std::unique_ptr<SliderAttachment> rtnBlendAtt;
    std::unique_ptr<juce::FileChooser> rtnChooser;
    void chooseRtn (int slot);
    void updateRtnDisplay();

    juce::TextButton tremOnButton { "TREMOLO" }, springOnButton { "SPRING" };
    std::unique_ptr<ButtonAttachment> tremOnAtt, springOnAtt;
    juce::Slider tremRateKnob, tremDepthKnob, springMixKnob, tubeKnob, warmthKnob;
    std::unique_ptr<SliderAttachment> tremRateAtt, tremDepthAtt, springMixAtt, tubeAtt, warmthAtt;
    juce::Label tremRateLabel, tremDepthLabel, springMixLabel, tubeLabel, warmthLabel;
    juce::TextButton diRecordButton { "RECORD DI" };

    // MIDI Learn: right-click any knob
    void mouseDown (const juce::MouseEvent& e) override;
    void registerKnob (juce::Slider& s, const char* paramId);

    // v0.17 Q tuner (cycfi Q BACF); recreated when the sample rate changes
    std::unique_ptr<cycfi::q::pitch_detector> qDetector;
    double qSampleRate = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TLMAmpAudioProcessorEditor)
};
