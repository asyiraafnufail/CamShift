#include "WaveformView.h"
#include "CamShiftLookAndFeel.h"

bool WaveformView::isSupportedAudioFile (const juce::String& path)
{
    const auto ext = juce::File (path).getFileExtension().toLowerCase();
    return ext == ".wav" || ext == ".flac" || ext == ".mp3";
}

void WaveformView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

    g.setColour (CamShiftColors::waveBg);
    g.fillRoundedRectangle (bounds, 3.0f);

    if (waveformCache.isValid())
        g.drawImageAt (waveformCache, 0, 0);

    g.setColour (isDragOver ? CamShiftColors::accentPrimary : CamShiftColors::borderSubtle);
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

    g.setFont (CamShiftLookAndFeel::makeUiFont (12.5f, false));
    g.setColour (isDragOver ? CamShiftColors::accentPrimary : CamShiftColors::textSecondary);
    g.drawText (isDragOver ? "Release to load audio file" : "Drop WAV / FLAC / MP3 here",
                getLocalBounds().withTrimmedBottom (18),
                juce::Justification::centred,
                true);

    g.setFont (CamShiftLookAndFeel::makeUiFont (11.0f, false));
    g.setColour (CamShiftColors::textSecondary.withAlpha (0.75f));
    g.drawText ("No file loaded",
                getLocalBounds().withTrimmedTop (24),
                juce::Justification::centred,
                true);
}

void WaveformView::resized()
{
    waveformCache = {};
}

bool WaveformView::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (isSupportedAudioFile (f))
            return true;

    return false;
}

void WaveformView::fileDragEnter (const juce::StringArray&, int, int)
{
    if (! isDragOver)
    {
        isDragOver = true;
        repaint();
    }
}

void WaveformView::fileDragExit (const juce::StringArray&)
{
    if (isDragOver)
    {
        isDragOver = false;
        repaint();
    }
}

void WaveformView::filesDropped (const juce::StringArray& files, int, int)
{
    isDragOver = false;
    repaint();

    for (const auto& path : files)
    {
        if (isSupportedAudioFile (path))
        {
            if (onFileDropped != nullptr)
                onFileDropped (juce::File (path));
            break;
        }
    }
}
