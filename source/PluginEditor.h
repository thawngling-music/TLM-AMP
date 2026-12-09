#pragma once
#include "PluginProcessor.h"
#include "PresetManager.h"
#include "PitchDetector.h"
#include "TLMLookAndFeel.h"
#include "TLMWidgets.h"
#include "AmpBackdrop.h"
#include "TunerDisplay.h"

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

class TLMAmpAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   public juce::FileDragAndDropTarget,
                                   public PedalDragHandler,
                                   private juce::ChangeListener,
                                   private juce::Timer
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

    // pedals: gate, drive, compressor, chorus, delay, reverb
    std::vector<std::unique_ptr<PedalComponent>> pedals;

    // v0.8: on-screen pedal order (pedalOrder[slot] = pedal index). Visual only;
    // mirrored to/from the processor's "pedalOrder" state property.
    std::array<int, 6> pedalOrder { 0, 1, 2, 3, 4, 5 };
    int draggedPedal = -1;   // index into pedals while a drag is in flight
    void layoutPedals();

    // Views (editor-only state, NOT processor parameters). v0.13 view
    // order follows the signal chain (Sam): PEDALS | AMP | CAB | EQ,
    // switched by the pills centred under the title; SETTINGS is switched
    // by the small button in the bottom bar (all views).
    enum class View { amp, pedals, settings, eq, cab };
    View view = View::amp;
    View lastMainView = View::amp;   // v0.10: SETTINGS toggles back to this view

    // v0.10: the window is resizable (fixed 1280:880 aspect). All child
    // bounds are computed in the 1280x880 design space and passed through
    // sc(); the backdrop paints in design space under the same scale.
    float uiScale = 1.0f;
    juce::Rectangle<int> sc (juce::Rectangle<int> r) const;
    juce::TextButton ampViewButton { "AMP" }, pedalsViewButton { "PEDALS" }, eqViewButton { "EQ" }, cabViewButton { "CAB" };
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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TLMAmpAudioProcessorEditor)
};
