#pragma once

#include <memory>
#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"
#include "UI/CamShiftLookAndFeel.h"
#include "UI/HintBar.h"
#include "UI/WaveformView.h"

class CamShiftAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     public juce::ChangeListener,
                                     private juce::Timer
{
public:
    explicit CamShiftAudioProcessorEditor (CamShiftAudioProcessor&);
    ~CamShiftAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void changeListenerCallback (juce::ChangeBroadcaster* source) override;

private:
    void timerCallback() override;
    void attachHint (juce::Component& comp, const juce::String& text);
    void syncFromProcessor();
    void updateModeState();
    void updateShiftReadout();
    void openFileChooser();
    void openManualKeyMenu();

    CamShiftAudioProcessor& audioProcessor;
    CamShiftLookAndFeel lookAndFeel;

    // Header
    juce::Label titleLabel;
    juce::TextButton loadFileButton { "Load File" };
    juce::Label statusLabel;

    // Waveform
    WaveformView waveformView;

    // Key Readout Bar
    juce::TextButton detectedKeyButton { "DETECTED: --" };
    juce::Label altPrefixLabel;
    juce::TextButton altButton1;
    juce::TextButton altButton2;
    int altKeyIndex1 { -1 };
    int altKeyIndex2 { -1 };

    juce::Label targetTitleLabel;
    juce::ComboBox targetKeyBox;
    juce::Label shiftReadoutLabel;
    juce::TextButton flipOctaveButton { "Flip Octave" };

    // Controls Row
    juce::TextButton vocalModeButton { "VOCAL" };
    juce::TextButton instrumentModeButton { "INSTRUMENT" };
    juce::Slider formantSlider;
    juce::Label formantTitleLabel;
    juce::Label formantValueLabel;
    juce::Slider fineTuneSlider;
    juce::Label fineTuneTitleLabel;
    juce::Label fineTuneValueLabel;
    juce::TextButton abButton { "A/B: Shifted" };
    juce::TextButton playButton { "Play" };
    juce::TextButton dragButton { "DRAG TO TIMELINE" };

    // Footer Hint Bar
    HintBar hintBar;
    std::vector<std::unique_ptr<HoverHintListener>> hintListeners;

    // APVTS attachments
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> formantAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> fineTuneAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> targetKeyAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> flipOctaveAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> abAttachment;

    std::unique_ptr<juce::FileChooser> fileChooser;
    std::shared_ptr<const juce::AudioBuffer<float>> lastDisplayedBuffer;

    float pendingTrimIn { 0.0f };
    float pendingTrimOut { 1.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CamShiftAudioProcessorEditor)
};
