#include "KeyDetector.h"
#include "CamelotMap.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <vector>
#include <juce_dsp/juce_dsp.h>

namespace
{
    // Krumhansl-Schmuckler tonal profiles (C..B)
    constexpr std::array<double, 12> kMajorProfile = {
        6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88
    };

    constexpr std::array<double, 12> kMinorProfile = {
        6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17
    };

    double pearsonCorrelation (const std::array<double, 12>& x,
                               const std::array<double, 12>& y,
                               int rotation) noexcept
    {
        double meanX = 0.0;
        double meanY = 0.0;
        for (int i = 0; i < 12; ++i)
        {
            meanX += x[static_cast<size_t> (i)];
            meanY += y[static_cast<size_t> ((i - rotation + 12) % 12)];
        }
        meanX /= 12.0;
        meanY /= 12.0;

        double num = 0.0;
        double denX = 0.0;
        double denY = 0.0;
        for (int i = 0; i < 12; ++i)
        {
            const double dx = x[static_cast<size_t> (i)] - meanX;
            const double dy = y[static_cast<size_t> ((i - rotation + 12) % 12)] - meanY;
            num += dx * dy;
            denX += dx * dx;
            denY += dy * dy;
        }

        const double denom = std::sqrt (denX * denY);
        if (denom <= 1e-12)
            return 0.0;
        return num / denom;
    }
}

namespace CamShift
{
    KeyDetectionResult KeyDetector::analyze (const juce::AudioBuffer<float>& buffer,
                                             double sampleRate,
                                             int startSample,
                                             int numSamples,
                                             std::atomic<bool>* cancelFlag)
    {
        KeyDetectionResult result;

        const int totalSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();
        if (totalSamples <= 0 || numChannels <= 0 || sampleRate <= 0.0)
            return result;

        int segStart = std::clamp (startSample, 0, totalSamples - 1);
        int segLen = std::clamp (numSamples, 0, totalSamples - segStart);
        if (segLen < 256)
            return result;

        // Limit analysis to ~90 seconds around the center for very long files
        const int maxAnalysisSamples = static_cast<int> (std::round (sampleRate * 90.0));
        if (segLen > maxAnalysisSamples)
        {
            segStart += (segLen - maxAnalysisSamples) / 2;
            segLen = maxAnalysisSamples;
        }

        std::vector<float> mono (static_cast<size_t> (segLen), 0.0f);
        const float* chL = buffer.getReadPointer (0, segStart);
        if (numChannels >= 2)
        {
            const float* chR = buffer.getReadPointer (1, segStart);
            for (int i = 0; i < segLen; ++i)
                mono[static_cast<size_t> (i)] = 0.5f * (chL[i] + chR[i]);
        }
        else
        {
            std::copy_n (chL, segLen, mono.begin());
        }

        juce::dsp::FFT fft (kFftOrder);
        juce::dsp::WindowingFunction<float> window (kFftSize, juce::dsp::WindowingFunction<float>::hann);
        std::vector<float> fftData (static_cast<size_t> (2 * kFftSize), 0.0f);

        std::array<double, 12> chroma {};
        const int numBins = kFftSize / 2;
        const double freqPerBin = sampleRate / static_cast<double> (kFftSize);

        // Process at least 1 frame even if the clip is shorter than kFftSize
        int pos = 0;
        do
        {
            if (cancelFlag != nullptr && cancelFlag->load (std::memory_order_acquire))
                return result;

            std::fill (fftData.begin(), fftData.end(), 0.0f);
            const int toCopy = std::min (kFftSize, segLen - pos);
            std::copy_n (mono.data() + pos, toCopy, fftData.data());

            window.multiplyWithWindowingTable (fftData.data(), kFftSize);
            fft.performFrequencyOnlyForwardTransform (fftData.data());

            for (int bin = 1; bin < numBins; ++bin)
            {
                const double freq = static_cast<double> (bin) * freqPerBin;
                if (freq < 55.0 || freq > 4186.0)
                    continue;

                const double mag = static_cast<double> (fftData[static_cast<size_t> (bin)]);
                if (mag <= 1e-6)
                    continue;

                const double midi = 69.0 + 12.0 * std::log2 (freq / 440.0);
                const int pc = (static_cast<int> (std::round (midi)) % 12 + 12) % 12;
                chroma[static_cast<size_t> (pc)] += mag;
            }

            pos += kHopSize;
        }
        while (pos + kFftSize <= segLen);

        const double maxChroma = *std::max_element (chroma.begin(), chroma.end());
        if (maxChroma <= 1e-9)
            return result;

        for (auto& c : chroma)
            c /= maxChroma;

        struct ScoredKey
        {
            int keyIndex;
            double corr;
        };

        std::array<ScoredKey, 24> scores {};
        for (size_t i = 0; i < kKeys.size(); ++i)
        {
            const auto& info = kKeys[i];
            const auto& profile = info.isMajor ? kMajorProfile : kMinorProfile;
            scores[i] = { info.index, pearsonCorrelation (chroma, profile, info.pitchClass) };
        }

        std::sort (scores.begin(), scores.end(), [] (const ScoredKey& a, const ScoredKey& b)
        {
            return a.corr > b.corr;
        });

        // Confidence blends correlation strength with relative margin across the top 3
        const double best = std::max (0.0, scores[0].corr);
        const double refSum = std::max (1e-6,
            std::max (0.0, scores[0].corr)
            + std::max (0.0, scores[1].corr)
            + std::max (0.0, scores[2].corr));

        int prevConf = 99;
        for (size_t i = 0; i < 3; ++i)
        {
            const double posCorr = std::max (0.0, scores[i].corr);
            const double relative = posCorr / refSum;
            const double scaled = (best > 0.0) ? (posCorr * 0.65 + relative * 0.90) : 0.0;
            int pct = std::clamp (static_cast<int> (std::round (scaled * 99.0)), 1, prevConf);
            if (posCorr <= 1e-6)
                pct = 1;
            prevConf = pct;

            result.top3[i] = {
                scores[i].keyIndex,
                pct,
                static_cast<float> (scores[i].corr)
            };
        }

        result.valid = true;
        return result;
    }
}
