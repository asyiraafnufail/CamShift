#include "WaveformView.h"
#include "CamShiftLookAndFeel.h"

#include <algorithm>
#include <cmath>

bool WaveformView::isSupportedAudioFile (const juce::String& path)
{
    const auto ext = juce::File (path).getFileExtension().toLowerCase();
    return ext == ".wav" || ext == ".flac" || ext == ".mp3";
}

juce::String WaveformView::formatDuration (double seconds)
{
    const int totalSec = std::max (0, static_cast<int> (std::round (seconds)));
    const int mins = totalSec / 60;
    const int secs = totalSec % 60;
    return juce::String (mins) + ":" + juce::String (secs).paddedLeft ('0', 2);
}

void WaveformView::setAudioData (std::shared_ptr<const juce::AudioBuffer<float>> buffer,
                                 const juce::String& fileName,
                                 double originalSampleRate,
                                 double durationSeconds)
{
    audioBuffer = std::move (buffer);
    loadedFileName = fileName;
    loadedSampleRate = originalSampleRate;
    loadedDuration = durationSeconds;
    rebuildWaveformCache();
    repaint();
}

void WaveformView::setTrimRange (float inNorm, float outNorm)
{
    const float nextIn = std::clamp (inNorm, 0.0f, 0.98f);
    const float nextOut = std::clamp (outNorm, nextIn + 0.02f, 1.0f);
    if (std::abs (nextIn - trimIn) > 0.0005f || std::abs (nextOut - trimOut) > 0.0005f)
    {
        trimIn = nextIn;
        trimOut = nextOut;
        rebuildWaveformCache();
        repaint();
    }
}

float WaveformView::xToNorm (int x) const
{
    const int w = std::max (1, getWidth());
    return std::clamp (static_cast<float> (x) / static_cast<float> (w), 0.0f, 1.0f);
}

int WaveformView::normToX (float norm) const
{
    return std::clamp (static_cast<int> (std::round (norm * static_cast<float> (getWidth()))),
                       0,
                       std::max (0, getWidth() - 1));
}

WaveformView::DragTarget WaveformView::hitTestTrimHandle (int x) const
{
    if (audioBuffer == nullptr || audioBuffer->getNumSamples() <= 0)
        return DragTarget::None;

    const int inX = normToX (trimIn);
    const int outX = normToX (trimOut);
    constexpr int hitRadius = 8;

    const int distIn = std::abs (x - inX);
    const int distOut = std::abs (x - outX);

    if (distIn <= hitRadius && distIn <= distOut)
        return DragTarget::TrimIn;
    if (distOut <= hitRadius)
        return DragTarget::TrimOut;
    return DragTarget::None;
}

void WaveformView::rebuildWaveformCache()
{
    const int w = getWidth();
    const int h = getHeight();
    if (w <= 2 || h <= 2 || audioBuffer == nullptr || audioBuffer->getNumSamples() <= 0)
    {
        waveformCache = {};
        return;
    }

    waveformCache = juce::Image (juce::Image::ARGB, w, h, true);
    juce::Graphics g (waveformCache);

    const int numSamples = audioBuffer->getNumSamples();
    const int numChannels = audioBuffer->getNumChannels();
    const float* chL = audioBuffer->getReadPointer (0);
    const float* chR = (numChannels >= 2) ? audioBuffer->getReadPointer (1) : chL;

    const float topPad = 24.0f;
    const float bottomPad = 8.0f;
    const float usableH = std::max (10.0f, static_cast<float> (h) - topPad - bottomPad);
    const float midY = topPad + usableH * 0.5f;
    const float halfH = usableH * 0.46f;

    const int inX = normToX (trimIn);
    const int outX = normToX (trimOut);

    // Subtle center line
    g.setColour (CamShiftColors::borderSubtle.withAlpha (0.6f));
    g.drawHorizontalLine (static_cast<int> (midY), 0.0f, static_cast<float> (w));

    const double samplesPerPixel = static_cast<double> (numSamples) / static_cast<double> (w);
    for (int x = 0; x < w; ++x)
    {
        const int s0 = std::clamp (static_cast<int> (std::floor (x * samplesPerPixel)), 0, numSamples - 1);
        const int s1 = std::clamp (static_cast<int> (std::ceil ((x + 1) * samplesPerPixel)), s0 + 1, numSamples);
        const int step = std::max (1, (s1 - s0) / 64);

        float peak = 0.0f;
        for (int s = s0; s < s1; s += step)
        {
            const float v = 0.5f * (std::abs (chL[s]) + std::abs (chR[s]));
            if (v > peak)
                peak = v;
        }

        peak = std::min (1.0f, peak);
        const float barH = std::max (1.0f, peak * halfH);
        const bool insideTrim = (x >= inX && x <= outX);
        g.setColour (insideTrim ? CamShiftColors::waveFill : CamShiftColors::waveDim);
        g.drawVerticalLine (x, midY - barH, midY + barH);
    }

    // Dim outside regions lightly
    g.setColour (CamShiftColors::bgMain.withAlpha (0.40f));
    if (inX > 0)
        g.fillRect (0, 0, inX, h);
    if (outX < w - 1)
        g.fillRect (outX + 1, 0, w - (outX + 1), h);

    // Trim lines and flat top handles
    g.setColour (CamShiftColors::accentPrimary);
    g.drawVerticalLine (inX, 0.0f, static_cast<float> (h));
    g.drawVerticalLine (outX, 0.0f, static_cast<float> (h));
    g.fillRect (inX, 0, 8, 12);
    g.fillRect (std::max (0, outX - 7), 0, 8, 12);

    // Compact file info strip
    const juce::String infoText = loadedFileName
                                + "  |  " + formatDuration (loadedDuration)
                                + "  |  " + juce::String (loadedSampleRate / 1000.0, 1) + " kHz";
    g.setColour (CamShiftColors::bgMain.withAlpha (0.72f));
    g.fillRect (12, 3, std::min (w - 24, 420), 17);
    g.setColour (CamShiftColors::textPrimary);
    g.setFont (CamShiftLookAndFeel::makeMonoFont (10.5f, false));
    g.drawText (infoText, 16, 3, std::min (w - 32, 412), 17, juce::Justification::centredLeft, true);
}

void WaveformView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

    g.setColour (CamShiftColors::waveBg);
    g.fillRoundedRectangle (bounds, 3.0f);

    if (audioBuffer != nullptr && audioBuffer->getNumSamples() > 0)
    {
        if (! waveformCache.isValid())
            rebuildWaveformCache();
        if (waveformCache.isValid())
            g.drawImageAt (waveformCache, 0, 0);
    }
    else
    {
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

    g.setColour (isDragOver ? CamShiftColors::accentPrimary : CamShiftColors::borderSubtle);
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);
}

void WaveformView::resized()
{
    waveformCache = {};
}

void WaveformView::mouseMove (const juce::MouseEvent& event)
{
    if (hitTestTrimHandle (event.x) != DragTarget::None)
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    else
        setMouseCursor (juce::MouseCursor::NormalCursor);
}

void WaveformView::mouseDown (const juce::MouseEvent& event)
{
    dragTarget = hitTestTrimHandle (event.x);
}

void WaveformView::mouseDrag (const juce::MouseEvent& event)
{
    if (dragTarget == DragTarget::None)
        return;

    const float norm = xToNorm (event.x);
    if (dragTarget == DragTarget::TrimIn)
        trimIn = std::clamp (norm, 0.0f, trimOut - 0.02f);
    else if (dragTarget == DragTarget::TrimOut)
        trimOut = std::clamp (norm, trimIn + 0.02f, 1.0f);

    rebuildWaveformCache();
    repaint();
}

void WaveformView::mouseUp (const juce::MouseEvent&)
{
    if (dragTarget != DragTarget::None)
    {
        dragTarget = DragTarget::None;
        if (onTrimChanged != nullptr)
            onTrimChanged (trimIn, trimOut);
    }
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
