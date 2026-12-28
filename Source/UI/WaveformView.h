#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>

class WaveformView : public juce::Component,
                     public juce::FileDragAndDropTarget
{
public:
    std::function<void (const juce::File&)> onFileDropped;

    WaveformView() = default;

    void paint (juce::Graphics& g) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    static bool isSupportedAudioFile (const juce::String& path);

    juce::Image waveformCache;
    bool isDragOver { false };
};
