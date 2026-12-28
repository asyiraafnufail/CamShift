#include "PluginEditor.h"
#include "Engine/CamelotMap.h"

#include <cmath>

namespace
{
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
    audioProcessor.addChangeListener (this);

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
        audioProcessor.loadAudioFile (file);
    };
    waveformView.onTrimChanged = [this] (float inNorm, float outNorm)
    {
        pendingTrimIn = inNorm;
        pendingTrimOut = outNorm;
        startTimer (150);
    };
    addAndMakeVisible (waveformView);

    // Key Readout Bar (Row 1: Detected + clickable alternatives)
    detectedKeyButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    detectedKeyButton.setWantsKeyboardFocus (true);
    detectedKeyButton.onClick = [this] { openManualKeyMenu(); };
    addAndMakeVisible (detectedKeyButton);

    altPrefixLabel.setText ("Alt:", juce::dontSendNotification);
    altPrefixLabel.setFont (CamShiftLookAndFeel::makeMonoFont (11.0f, false));
    altPrefixLabel.setColour (juce::Label::textColourId, CamShiftColors::textSecondary);
    addAndMakeVisible (altPrefixLabel);

    auto configureAltBtn = [this] (juce::TextButton& btn, int& keySlot)
    {
        btn.setMouseCursor (juce::MouseCursor::PointingHandCursor);
        btn.setWantsKeyboardFocus (true);
        btn.setEnabled (false);
        btn.setButtonText ("--");
        btn.onClick = [this, &keySlot]
        {
            if (keySlot >= 0)
                audioProcessor.setManualDetectedKey (keySlot);
        };
        addAndMakeVisible (btn);
    };
    configureAltBtn (altButton1, altKeyIndex1);
    configureAltBtn (altButton2, altKeyIndex2);

    // Key Readout Bar (Row 2: Target + Shift + Flip Octave)
    targetTitleLabel.setText ("TARGET:", juce::dontSendNotification);
    targetTitleLabel.setFont (CamShiftLookAndFeel::makeUiFont (11.5f, true));
    targetTitleLabel.setColour (juce::Label::textColourId, CamShiftColors::textSecondary);
    addAndMakeVisible (targetTitleLabel);

    for (const auto& info : CamShift::kKeys)
        targetKeyBox.addItem (info.comboLabel, info.index + 1);
    targetKeyBox.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    targetKeyBox.setWantsKeyboardFocus (true);
    targetKeyBox.onChange = [this] { updateShiftReadout(); };
    addAndMakeVisible (targetKeyBox);

    shiftReadoutLabel.setText ("SHIFT: 0 st (0 ct)", juce::dontSendNotification);
    shiftReadoutLabel.setFont (CamShiftLookAndFeel::makeMonoFont (12.5f, true));
    shiftReadoutLabel.setColour (juce::Label::textColourId, CamShiftColors::accentPrimary);
    shiftReadoutLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (shiftReadoutLabel);

    flipOctaveButton.setClickingTogglesState (true);
    flipOctaveButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    flipOctaveButton.setWantsKeyboardFocus (true);
    flipOctaveButton.onClick = [this] { updateShiftReadout(); };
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
    syncFromProcessor();

    // Hover hints (bilingual EN | ID)
    attachHint (loadFileButton, "Open an audio file from disk. | Buka file audio dari komputer.");
    attachHint (waveformView, "Drag In/Out markers to trim analysis & export range. | Geser marker In/Out untuk memotong area analisis & ekspor.");
    attachHint (detectedKeyButton, "Click detected key or alternatives to override manually. | Klik key utama atau kandidat alternatif untuk koreksi manual.");
    attachHint (altButton1, "Click detected key or alternatives to override manually. | Klik key utama atau kandidat alternatif untuk koreksi manual.");
    attachHint (altButton2, "Click detected key or alternatives to override manually. | Klik key utama atau kandidat alternatif untuk koreksi manual.");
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
    stopTimer();
    audioProcessor.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void CamShiftAudioProcessorEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    syncFromProcessor();
}

void CamShiftAudioProcessorEditor::timerCallback()
{
    stopTimer();
    audioProcessor.setTrimRange (pendingTrimIn, pendingTrimOut);
}

void CamShiftAudioProcessorEditor::attachHint (juce::Component& comp, const juce::String& text)
{
    auto listener = std::make_unique<HoverHintListener> (hintBar, text);
    comp.addMouseListener (listener.get(), false);
    hintListeners.push_back (std::move (listener));
}

void CamShiftAudioProcessorEditor::syncFromProcessor()
{
    const auto st = audioProcessor.getStatus();
    switch (st)
    {
        case CamShiftAudioProcessor::Status::Idle:
            statusLabel.setText ("STATUS: IDLE", juce::dontSendNotification);
            statusLabel.setColour (juce::Label::textColourId, CamShiftColors::textSecondary);
            break;
        case CamShiftAudioProcessor::Status::Analyzing:
            statusLabel.setText ("STATUS: ANALYZING", juce::dontSendNotification);
            statusLabel.setColour (juce::Label::textColourId, CamShiftColors::statusBusy);
            break;
        case CamShiftAudioProcessor::Status::Rendering:
            statusLabel.setText ("STATUS: RENDERING", juce::dontSendNotification);
            statusLabel.setColour (juce::Label::textColourId, CamShiftColors::statusBusy);
            break;
        case CamShiftAudioProcessor::Status::Ready:
            statusLabel.setText ("STATUS: READY", juce::dontSendNotification);
            statusLabel.setColour (juce::Label::textColourId, CamShiftColors::accentPrimary);
            break;
        case CamShiftAudioProcessor::Status::Error:
            statusLabel.setText ("STATUS: ERROR", juce::dontSendNotification);
            statusLabel.setColour (juce::Label::textColourId, CamShiftColors::statusError);
            hintBar.setHint (audioProcessor.getErrorMessage());
            break;
    }

    auto buf = audioProcessor.getSourceBuffer();
    if (buf != lastDisplayedBuffer)
    {
        lastDisplayedBuffer = buf;
        waveformView.setAudioData (buf,
                                   audioProcessor.getSourceFileName(),
                                   audioProcessor.getOriginalSampleRate(),
                                   audioProcessor.getDurationSeconds());
        waveformView.setTrimRange (audioProcessor.getTrimInNorm(), audioProcessor.getTrimOutNorm());
    }

    const auto keyRes = audioProcessor.getKeyDetectionResult();
    const int activeKey = audioProcessor.getActiveDetectedKeyIndex();
    const bool manual = audioProcessor.isDetectedKeyManual();

    if (activeKey >= 0)
    {
        const auto& info = CamShift::getKeyInfo (activeKey);
        if (manual)
        {
            detectedKeyButton.setButtonText (juce::String ("DETECTED: ") + info.keyName
                                             + " (" + info.camelotCode + ")  MAN");
        }
        else if (keyRes.valid)
        {
            detectedKeyButton.setButtonText (juce::String ("DETECTED: ") + info.keyName
                                             + " (" + info.camelotCode + ")  "
                                             + juce::String (keyRes.top3[0].confidencePercent) + "%");
        }
        else
        {
            detectedKeyButton.setButtonText (juce::String ("DETECTED: ") + info.keyName
                                             + " (" + info.camelotCode + ")");
        }
    }
    else
    {
        detectedKeyButton.setButtonText ("DETECTED: --");
    }

    auto updateAlt = [] (juce::TextButton& btn, int& slot, const CamShift::KeyCandidate& cand, bool valid)
    {
        if (valid && cand.keyIndex >= 0)
        {
            const auto& info = CamShift::getKeyInfo (cand.keyIndex);
            slot = cand.keyIndex;
            btn.setButtonText (juce::String (info.keyName) + " (" + info.camelotCode + ") "
                               + juce::String (cand.confidencePercent) + "%");
            btn.setEnabled (true);
        }
        else
        {
            slot = -1;
            btn.setButtonText ("--");
            btn.setEnabled (false);
        }
    };

    updateAlt (altButton1, altKeyIndex1, keyRes.top3[1], keyRes.valid);
    updateAlt (altButton2, altKeyIndex2, keyRes.top3[2], keyRes.valid);

    updateShiftReadout();
}

void CamShiftAudioProcessorEditor::openManualKeyMenu()
{
    juce::PopupMenu menu;
    const int current = audioProcessor.getActiveDetectedKeyIndex();

    for (const auto& info : CamShift::kKeys)
        menu.addItem (info.index + 1, info.comboLabel, true, info.index == current);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&detectedKeyButton),
                        [this] (int result)
                        {
                            if (result > 0)
                                audioProcessor.setManualDetectedKey (result - 1);
                        });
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
    const int st = audioProcessor.getActiveSemitoneShift();
    const int totalCt = static_cast<int> (std::round (audioProcessor.getTotalCentsShift()));
    const juce::String stSign = (st > 0) ? "+" : "";
    const juce::String ctSign = (totalCt > 0) ? "+" : "";
    shiftReadoutLabel.setText ("SHIFT: " + stSign + juce::String (st) + " st ("
                               + ctSign + juce::String (totalCt) + " ct)",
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
            audioProcessor.loadAudioFile (file);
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
    statusLabel.setBounds (header.removeFromRight (150));
    header.removeFromRight (12);
    loadFileButton.setBounds (header.removeFromRight (96));

    // 2. Waveform Zone (44..209, height 165)
    auto waveArea = juce::Rectangle<int> (0, 44, getWidth(), 165).reduced (padX, 12);
    waveformView.setBounds (waveArea);

    // 3. Key Readout Bar (209..277, height 68)
    auto keyBar = juce::Rectangle<int> (0, 209, getWidth(), 68).reduced (padX, 8);
    auto row1 = keyBar.removeFromTop (24);
    detectedKeyButton.setBounds (row1.removeFromLeft (236));
    row1.removeFromLeft (16);
    altPrefixLabel.setBounds (row1.removeFromLeft (32));
    altButton1.setBounds (row1.removeFromLeft (160));
    row1.removeFromLeft (8);
    altButton2.setBounds (row1.removeFromLeft (160));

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
