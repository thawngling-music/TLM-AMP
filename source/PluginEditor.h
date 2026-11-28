#pragma once
#include "PluginProcessor.h"
#include "PresetManager.h"
#include "PitchDetector.h"
#include "TLMLookAndFeel.h"
#include "TLMWidgets.h"
#include "AmpBackdrop.h"
#include "TunerDisplay.h"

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

    // Views (editor-only state, NOT processor parameters). AMP, PEDALS and
    // EQ are switched by the pills centred under the title; SETTINGS is
    // switched by the small button in the bottom bar (all views).
    // v0.9 adds the EQ view: four large faders bound to the SAME existing
    // tone parameters (bass / mid / treble / presence) - a second set of
    // attachments, no new parameters, no audio change.
    enum class View { amp, pedals, settings, eq };
    View view = View::amp;
    View lastMainView = View::amp;   // v0.10: SETTINGS toggles back to this view

    // v0.10: the window is resizable (fixed 1280:880 aspect). All child
    // bounds are computed in the 1280x880 design space and passed through
    // sc(); the backdrop paints in design space under the same scale.
    float uiScale = 1.0f;
    juce::Rectangle<int> sc (juce::Rectangle<int> r) const;
    juce::TextButton ampViewButton { "AMP" }, pedalsViewButton { "PEDALS" }, eqViewButton { "EQ" };
    juce::TextButton settingsButton;
    void applyView();

    // EQ view faders (second attachments onto the existing tone parameters)
    juce::Slider eqBass, eqMid, eqTreble, eqPresence;
    std::unique_ptr<SliderAttachment> eqBassAtt, eqMidAtt, eqTrebleAtt, eqPresenceAtt;
    void setupEqFader (juce::Slider& s, const char* paramId, std::unique_ptr<SliderAttachment>& att);

    // v0.11: master high-pass / low-pass faders at the two ends of the EQ
    // view (their own new Hz parameters), with live Hz readouts beneath.
    juce::Slider eqHp, eqLp;
    std::unique_ptr<SliderAttachment> eqHpAtt, eqLpAtt;
    juce::Label eqHpValue, eqLpValue;
    void refreshEqReadouts();

    // v0.11 SETTINGS view: Audio/MIDI device settings. In the standalone
    // app the button opens JUCE's device dialog; inside a DAW the host owns
    // those settings, so the button stays hidden and the note explains.
    juce::TextButton audioSettingsButton { "AUDIO / MIDI SETTINGS" };
    juce::Label audioSettingsNote;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TLMAmpAudioProcessorEditor)
};
