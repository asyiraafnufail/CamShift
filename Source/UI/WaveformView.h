#pragma once

#include <functional>
#include <memory>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>

class WaveformView : public juce::Component,
                     public juce::FileDragAndDropTarget
{
public:
    std::function<void (const juce::File&)> onFileDropped;
    std::function<void (float inNorm, float outNorm)> onTrimChanged;

    WaveformView() = default;

    void setAudioData (std::shared_ptr<const juce::AudioBuffer<float>> buffer,
                       const juce::String& fileName,
                       double originalSampleRate,
                       double durationSeconds);
    void setTrimRange (float inNorm, float outNorm);

    void paint (juce::Graphics& g) override;
    void resized() override;

    void mouseMove (const juce::MouseEvent& event) override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    enum class DragTarget
    {
        None,
        TrimIn,
        TrimOut
    };

    static bool isSupportedAudioFile (const juce::String& path);
    static juce::String formatDuration (double seconds);
    void rebuildWaveformCache();
    DragTarget hitTestTrimHandle (int x) const;
    float xToNorm (int x) const;
    int normToX (float norm) const;

    std::shared_ptr<const juce::AudioBuffer<float>> audioBuffer;
    juce::String loadedFileName;
    double loadedSampleRate { 48000.0 };
    double loadedDuration { 0.0 };

    float trimIn { 0.0f };
    float trimOut { 1.0f };
    DragTarget dragTarget { DragTarget::None };

    juce::Image waveformCache;
    bool isDragOver { false };
};
