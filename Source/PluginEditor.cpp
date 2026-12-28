#include "PluginEditor.h"

#include <array>
#include <cmath>

namespace
{
    constexpr std::array<const char*, 24> kCamelotKeyLabels = {
        "1A . Ab Min", "2A . Eb Min", "3A . Bb Min", "4A . F Min",
        "5A . C Min",  "6A . G Min",  "7A . D Min",  "8A . A Min",
        "9A . E Min",  "10A . B Min", "11A . F# Min","12A . Db Min",
        "1B . B Maj",  "2B . F# Maj", "3B . Db Maj", "4B . Ab Maj",
        "5B . Eb Maj", "6B . Bb Maj", "7B . F Maj",  "8B . C Maj",
        "9B . G Maj",  "10B . D Maj", "11B . A Maj", "12B . E Maj"
    };

    juce::String formatSigned (float value, int decimals, const juce::String& unit)
    {
        const bool isZero = std::abs (value) < 0.05f;
        const float clean = isZero ? 0.0f : value;
        const juce::String sign = (clean > 0.0f) ? "+" : "";
        return sign + juce::String (clean, decimals) + " " + unit;
    }
}

CamShiftAudioProcessorEditor::CamShiftAudioProcessorEditor (CamShiftAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&lookAndFeel);
    setWantsKeyboardFocus (true);

    // Header
    titleLabel.setText ("CAMSHIFT", juce::dontSendNotification);
    titleLabel.setFont (CamShiftLookAndFeel::makeUiFont (14.0f, true));
    titleLabel.setColour (juce::Label::textColourId, CamShiftColors::textPrimary);
    addAndMakeVisible (titleLabel);

    loadFileButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    loadFileButton.setWantsKeyboardFocus (true);
    loadFileButton.onClick = [this] { openFileChooser(); };
    addAndMakeVisible (loadFileButton);

    statusLabel.setText ("STATUS: IDLE", juce::dontSendNotification);
    statusLabel.setFont (CamShiftLookAndFeel::makeMonoFont (11.5f, true));
    statusLabel.setColour (juce::Label::textColourId, CamShiftColors::textSecondary);
    statusLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (statusLabel);

    // Waveform
    waveformView.onFileDropped = [this] (const juce::File& file)
    {
        hintBar.setHint ("Selected: " + file.getFileName() + " (analysis added in Milestone 2).");
    };
    addAndMakeVisible (waveformView);

    // Key Readout Bar
    detectedLabel.setText ("DETECTED: --", juce::dontSendNotification);
    detectedLabel.setFont (CamShiftLookAndFeel::makeMonoFont (13.0f, true));
    detectedLabel.setColour (juce::Label::textColourId, CamShiftColors::textPrimary);
    addAndMakeVisible (detectedLabel);

    altCandidatesLabel.setText ("Alt: --", juce::dontSendNotification);
    altCandidatesLabel.setFont (CamShiftLookAndFeel::makeMonoFont (11.5f, false));
    altCandidatesLabel.setColour (juce::Label::textColourId, CamShiftColors::textSecondary);
    addAndMakeVisible (altCandidatesLabel);

    targetTitleLabel.setText ("TARGET:", juce::dontSendNotification);
    targetTitleLabel.setFont (CamShiftLookAndFeel::makeUiFont (11.5f, true));
    targetTitleLabel.setColour (juce::Label::textColourId, CamShiftColors::textSecondary);
    addAndMakeVisible (targetTitleLabel);

    for (int i = 0; i < static_cast<int> (kCamelotKeyLabels.size()); ++i)
        targetKeyBox.addItem (kCamelotKeyLabels[static_cast<size_t> (i)], i + 1);
    targetKeyBox.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    targetKeyBox.setWantsKeyboardFocus (true);
    addAndMakeVisible (targetKeyBox);

    shiftReadoutLabel.setText ("SHIFT: 0 st (0 ct)", juce::dontSendNotification);
    shiftReadoutLabel.setFont (CamShiftLookAndFeel::makeMonoFont (12.5f, true));
    shiftReadoutLabel.setColour (juce::Label::textColourId, CamShiftColors::accentPrimary);
    shiftReadoutLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (shiftReadoutLabel);

    flipOctaveButton.setClickingTogglesState (true);
    flipOctaveButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    flipOctaveButton.setWantsKeyboardFocus (true);
    addAndMakeVisible (flipOctaveButton);

    // Controls Row
    vocalModeButton.setClickingTogglesState (false);
    vocalModeButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    vocalModeButton.setWantsKeyboardFocus (true);
    vocalModeButton.onClick = [this]
    {
        if (auto* param = audioProcessor.apvts.getParameter ("mode"))
            param->setValueNotifyingHost (0.0f);
        updateModeState();
    };
    addAndMakeVisible (vocalModeButton);

    instrumentModeButton.setClickingTogglesState (false);
    instrumentModeButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    instrumentModeButton.setWantsKeyboardFocus (true);
    instrumentModeButton.onClick = [this]
    {
        if (auto* param = audioProcessor.apvts.getParameter ("mode"))
            param->setValueNotifyingHost (1.0f);
        updateModeState();
    };
    addAndMakeVisible (instrumentModeButton);

    auto configureKnob = [this] (juce::Slider& slider,
                                 juce::Label& title,
                                 juce::Label& value,
                                 const juce::String& titleText)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setMouseCursor (juce::MouseCursor::PointingHandCursor);
        slider.setWantsKeyboardFocus (true);
        addAndMakeVisible (slider);

        title.setText (titleText, juce::dontSendNotification);
        title.setFont (CamShiftLookAndFeel::makeUiFont (11.0f, true));
        title.setColour (juce::Label::textColourId, CamShiftColors::textSecondary);
        title.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (title);

        value.setFont (CamShiftLookAndFeel::makeMonoFont (11.0f, false));
        value.setColour (juce::Label::textColourId, CamShiftColors::textPrimary);
        value.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (value);
    };

    configureKnob (formantSlider, formantTitleLabel, formantValueLabel, "FORMANT");
    configureKnob (fineTuneSlider, fineTuneTitleLabel, fineTuneValueLabel, "FINE TUNE");

    formantSlider.onValueChange = [this]
    {
        formantValueLabel.setText (formatSigned (static_cast<float> (formantSlider.getValue()), 1, "st"),
                                   juce::dontSendNotification);
    };

    fineTuneSlider.onValueChange = [this]
    {
        fineTuneValueLabel.setText (formatSigned (static_cast<float> (fineTuneSlider.getValue()), 0, "ct"),
                                    juce::dontSendNotification);
        updateShiftReadout();
    };

    abButton.setClickingTogglesState (true);
    abButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    abButton.setWantsKeyboardFocus (true);
    abButton.onClick = [this]
    {
        abButton.setButtonText (abButton.getToggleState() ? "A/B: Shifted" : "A/B: Original");
    };
    addAndMakeVisible (abButton);

    playButton.setEnabled (false);
    playButton.setWantsKeyboardFocus (true);
    addAndMakeVisible (playButton);

    dragButton.setEnabled (false);
    dragButton.setWantsKeyboardFocus (true);
    addAndMakeVisible (dragButton);

    // Footer Hint Bar
    addAndMakeVisible (hintBar);

    // APVTS attachments
    formantAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        audioProcessor.apvts, "formantShift", formantSlider);
    fineTuneAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        audioProcessor.apvts, "fineTune", fineTuneSlider);
    targetKeyAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        audioProcessor.apvts, "targetKey", targetKeyBox);
    flipOctaveAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        audioProcessor.apvts, "flipOctave", flipOctaveButton);
    abAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        audioProcessor.apvts, "abShifted", abButton);

    // Sync initial readouts
    formantValueLabel.setText (formatSigned (static_cast<float> (formantSlider.getValue()), 1, "st"),
                               juce::dontSendNotification);
    fineTuneValueLabel.setText (formatSigned (static_cast<float> (fineTuneSlider.getValue()), 0, "ct"),
                                juce::dontSendNotification);
    abButton.setButtonText (abButton.getToggleState() ? "A/B: Shifted" : "A/B: Original");
    updateModeState();
    updateShiftReadout();

    // Hover hints (bilingual EN | ID)
    attachHint (loadFileButton, "Open an audio file from disk. | Buka file audio dari komputer.");
    attachHint (waveformView, "Drag In/Out markers to trim analysis & export range. | Geser marker In/Out untuk memotong area analisis & ekspor.");
    attachHint (detectedLabel, "Click detected key or alternatives to override manually. | Klik key utama atau kandidat alternatif untuk koreksi manual.");
    attachHint (altCandidatesLabel, "Click detected key or alternatives to override manually. | Klik key utama atau kandidat alternatif untuk koreksi manual.");
    attachHint (targetKeyBox, "Choose target key or Camelot code. | Pilih kunci nada atau kode Camelot tujuan.");
    attachHint (flipOctaveButton, "Switch between shortest shift up or down. | Balik arah geser nada ke atas atau bawah.");
    attachHint (vocalModeButton, "Vocal locks formant; Instrument preserves transients. | Vocal mengunci karakter suara; Instrument menjaga transien.");
    attachHint (instrumentModeButton, "Vocal locks formant; Instrument preserves transients. | Vocal mengunci karakter suara; Instrument menjaga transien.");
    attachHint (formantSlider, "Shift vocal timbre without changing pitch. | Ubah karakter suara vokal tanpa mengubah nada.");
    attachHint (fineTuneSlider, "Adjust pitch offset (-50 to +50 ct) for off-A440 audio. | Geser tuning halus (-50 s/d +50 ct) untuk sumber di luar A440.");
    attachHint (abButton, "Preview original vs shifted audio in plugin. | Dengar perbandingan suara asli vs hasil shift.");
    attachHint (playButton, "Preview original vs shifted audio in plugin. | Dengar perbandingan suara asli vs hasil shift.");
    attachHint (dragButton, "Hold and drag rendered 32-bit WAV to FL Studio Playlist. | Tahan dan tarik file WAV hasil render ke Playlist FL Studio.");

    setSize (760, 440);
}

CamShiftAudioProcessorEditor::~CamShiftAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void CamShiftAudioProcessorEditor::attachHint (juce::Component& comp, const juce::String& text)
{
    auto listener = std::make_unique<HoverHintListener> (hintBar, text);
    comp.addMouseListener (listener.get(), false);
    hintListeners.push_back (std::move (listener));
}

void CamShiftAudioProcessorEditor::updateModeState()
{
    const auto* rawMode = audioProcessor.apvts.getRawParameterValue ("mode");
    const bool isVocal = (rawMode == nullptr) || (rawMode->load() < 0.5f);

    vocalModeButton.setToggleState (isVocal, juce::dontSendNotification);
    instrumentModeButton.setToggleState (! isVocal, juce::dontSendNotification);

    formantSlider.setEnabled (isVocal);
    formantTitleLabel.setColour (juce::Label::textColourId,
                                 isVocal ? CamShiftColors::textSecondary
                                         : CamShiftColors::textSecondary.withAlpha (0.45f));
    formantValueLabel.setColour (juce::Label::textColourId,
                                 isVocal ? CamShiftColors::textPrimary
                                         : CamShiftColors::textSecondary.withAlpha (0.45f));
}

void CamShiftAudioProcessorEditor::updateShiftReadout()
{
    const int fineCt = static_cast<int> (std::round (fineTuneSlider.getValue()));
    shiftReadoutLabel.setText ("SHIFT: 0 st (" + juce::String (fineCt) + " ct)",
                               juce::dontSendNotification);
}

void CamShiftAudioProcessorEditor::openFileChooser()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        "Load Audio File",
        juce::File(),
        "*.wav;*.flac;*.mp3");

    const auto chooserFlags = juce::FileBrowserComponent::openMode
                            | juce::FileBrowserComponent::canSelectFiles;

    fileChooser->launchAsync (chooserFlags, [this] (const juce::FileChooser& chooser)
    {
        const auto file = chooser.getResult();
        if (file.existsAsFile())
            hintBar.setHint ("Selected: " + file.getFileName() + " (analysis added in Milestone 2).");
    });
}

void CamShiftAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (CamShiftColors::bgMain);

    const float w = static_cast<float> (getWidth());

    // Header surface
    g.setColour (CamShiftColors::bgSurface);
    g.fillRect (0, 0, getWidth(), 44);
    g.setColour (CamShiftColors::borderSubtle);
    g.drawHorizontalLine (43, 0.0f, w);

    // Key readout bar surface (y = 209..277)
    g.setColour (CamShiftColors::bgSurface);
    g.fillRect (0, 209, getWidth(), 68);
    g.setColour (CamShiftColors::borderSubtle);
    g.drawHorizontalLine (209, 0.0f, w);
    g.drawHorizontalLine (276, 0.0f, w);
}

void CamShiftAudioProcessorEditor::resized()
{
    constexpr int padX = 14;

    // 1. Header (0..44)
    auto header = getLocalBounds().removeFromTop (44).reduced (padX, 8);
    titleLabel.setBounds (header.removeFromLeft (140));
    statusLabel.setBounds (header.removeFromRight (130));
    header.removeFromRight (12);
    loadFileButton.setBounds (header.removeFromRight (96));

    // 2. Waveform Zone (44..209, height 165)
    auto waveArea = juce::Rectangle<int> (0, 44, getWidth(), 165).reduced (padX, 12);
    waveformView.setBounds (waveArea);

    // 3. Key Readout Bar (209..277, height 68)
    auto keyBar = juce::Rectangle<int> (0, 209, getWidth(), 68).reduced (padX, 8);
    auto row1 = keyBar.removeFromTop (24);
    detectedLabel.setBounds (row1.removeFromLeft (220));
    altCandidatesLabel.setBounds (row1);

    keyBar.removeFromTop (4);
    auto row2 = keyBar;
    targetTitleLabel.setBounds (row2.removeFromLeft (64));
    targetKeyBox.setBounds (row2.removeFromLeft (156));
    row2.removeFromLeft (20);
    flipOctaveButton.setBounds (row2.removeFromRight (104));
    row2.removeFromRight (12);
    shiftReadoutLabel.setBounds (row2);

    // 4. Controls Row (277..402, height 125)
    auto controls = juce::Rectangle<int> (0, 277, getWidth(), 125).reduced (padX, 16);

    auto modeArea = controls.removeFromLeft (188).withSizeKeepingCentre (188, 34);
    vocalModeButton.setBounds (modeArea.removeFromLeft (90));
    modeArea.removeFromLeft (4);
    instrumentModeButton.setBounds (modeArea);

    controls.removeFromLeft (16);

    auto layoutKnob = [] (juce::Rectangle<int> area,
                          juce::Slider& slider,
                          juce::Label& title,
                          juce::Label& value)
    {
        title.setBounds (area.removeFromTop (16));
        value.setBounds (area.removeFromBottom (16));
        slider.setBounds (area.withSizeKeepingCentre (58, 58));
    };

    layoutKnob (controls.removeFromLeft (86), formantSlider, formantTitleLabel, formantValueLabel);
    controls.removeFromLeft (10);
    layoutKnob (controls.removeFromLeft (86), fineTuneSlider, fineTuneTitleLabel, fineTuneValueLabel);

    controls.removeFromLeft (18);
    auto actions = controls.withSizeKeepingCentre (controls.getWidth(), 34);
    dragButton.setBounds (actions.removeFromRight (146));
    actions.removeFromRight (8);
    playButton.setBounds (actions.removeFromRight (64));
    actions.removeFromRight (8);
    abButton.setBounds (actions.removeFromRight (104));

    // 5. Hint Footer (402..440, height 38)
    hintBar.setBounds (0, getHeight() - 38, getWidth(), 38);
}
