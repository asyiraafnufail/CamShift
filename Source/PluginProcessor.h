#pragma once

#include <atomic>
#include <memory>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "Engine/CamelotMap.h"
#include "Engine/KeyDetector.h"

class CamShiftAudioProcessor : public juce::AudioProcessor,
                               public juce::ChangeBroadcaster
{
public:
    enum class Status
    {
        Idle,
        Analyzing,
        Rendering,
        Ready,
        Error
    };

    CamShiftAudioProcessor();
    ~CamShiftAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Milestone 2 API (message thread / background worker only)
    void loadAudioFile (const juce::File& file);
    void setTrimRange (float inNorm, float outNorm);
    void setManualDetectedKey (int keyIndex);

    Status getStatus() const noexcept { return status.load (std::memory_order_acquire); }
    std::shared_ptr<const juce::AudioBuffer<float>> getSourceBuffer() const;
    CamShift::KeyDetectionResult getKeyDetectionResult() const;
    int getActiveDetectedKeyIndex() const;
    bool isDetectedKeyManual() const;
    juce::String getSourceFileName() const;
    double getDurationSeconds() const;
    double getOriginalSampleRate() const;
    float getTrimInNorm() const;
    float getTrimOutNorm() const;
    juce::String getErrorMessage() const;

    int getActiveSemitoneShift() const;
    float getTotalCentsShift() const;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    enum class JobType
    {
        None,
        LoadFile,
        ReanalyzeTrim
    };

    struct JobRequest
    {
        JobType type { JobType::None };
        juce::File file;
        float trimIn { 0.0f };
        float trimOut { 1.0f };
        double targetSampleRate { 48000.0 };
    };

    class AnalysisThread : public juce::Thread
    {
    public:
        explicit AnalysisThread (CamShiftAudioProcessor& owner);
        void run() override;

    private:
        CamShiftAudioProcessor& processor;
    };

    void runLoadFileJob (const JobRequest& job);
    void runReanalyzeJob (const JobRequest& job);
    void setError (const juce::String& message);

    std::atomic<Status> status { Status::Idle };
    std::atomic<double> hostSampleRate { 48000.0 };
    std::atomic<bool> cancelRequested { false };

    mutable juce::CriticalSection stateLock;
    JobRequest pendingJob;
    std::shared_ptr<const juce::AudioBuffer<float>> sourceBuffer;
    CamShift::KeyDetectionResult keyResult;
    int activeDetectedKeyIndex { -1 };
    bool detectedKeyManual { false };
    juce::String sourceFileName;
    double originalSampleRate { 48000.0 };
    double loadedSampleRate { 48000.0 };
    double durationSeconds { 0.0 };
    float trimInNorm { 0.0f };
    float trimOutNorm { 1.0f };
    juce::String errorMessage;

    juce::AudioFormatManager formatManager;
    AnalysisThread analysisThread;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CamShiftAudioProcessor)
};
