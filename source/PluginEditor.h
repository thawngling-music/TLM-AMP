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
                                   private juce::ChangeListener,
                                   private juce::Timer
{
public:
    explicit TLMAmpAudioProcessorEditor (TLMAmpAudioProcessor&);
    ~TLMAmpAudioProcessorEditor() override;

    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TLMAmpAudioProcessorEditor)
};
