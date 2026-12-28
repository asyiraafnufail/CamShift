#pragma once

#include <array>
#include <atomic>
#include <juce_audio_basics/juce_audio_basics.h>

namespace CamShift
{
    struct KeyCandidate
    {
        int keyIndex { -1 };
        int confidencePercent { 0 };
        float correlation { 0.0f };
    };

    struct KeyDetectionResult
    {
        std::array<KeyCandidate, 3> top3 {};
        bool valid { false };
    };

    class KeyDetector
    {
    public:
        static constexpr int kFftOrder = 13;
        static constexpr int kFftSize = 1 << kFftOrder; // 8192
        static constexpr int kHopSize = kFftSize / 2;    // 4096

        static KeyDetectionResult analyze (const juce::AudioBuffer<float>& buffer,
                                           double sampleRate,
                                           int startSample,
                                           int numSamples,
                                           std::atomic<bool>* cancelFlag = nullptr);
    };
}
