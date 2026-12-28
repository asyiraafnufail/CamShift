#include "KeyDetector.h"
#include "CamelotMap.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include <juce_dsp/juce_dsp.h>

namespace
{
    // Shaath (Pop/EDM/DJ) tonal profiles (C..B) used in KeyFinder / Mixxx
    constexpr std::array<double, 12> kMajorProfile = {
        6.6, 2.0, 3.5, 2.3, 4.6, 4.0, 2.5, 5.2, 2.4, 3.7, 2.3, 3.4
    };

    constexpr std::array<double, 12> kMinorProfile = {
        6.5, 2.7, 3.5, 5.4, 2.6, 3.5, 2.5, 5.2, 4.0, 2.7, 4.3, 3.2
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

        std::array<double, 12> totalChroma {};
        std::array<double, 12> bassChroma {};
        int activeFrames = 0;
        int bassFrames = 0;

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

            std::array<double, 128> frameMidiMag {};
            double bestBassMag = 0.0;
            int bestBassPc = -1;
            double frameMaxMag = 0.0;

            for (int bin = 2; bin < numBins - 1; ++bin)
            {
                const double c = static_cast<double> (fftData[static_cast<size_t> (bin)]);
                if (c <= 1e-4)
                    continue;

                const double l = static_cast<double> (fftData[static_cast<size_t> (bin - 1)]);
                const double r = static_cast<double> (fftData[static_cast<size_t> (bin + 1)]);

                // Spectral peak picking suppresses broadband drum/hi-hat noise
                if (! (c > l && c >= r))
                    continue;

                // Parabolic interpolation for sub-bin frequency accuracy
                const double denom = (l - 2.0 * c + r);
                double delta = (std::abs (denom) > 1e-12) ? (0.5 * (l - r) / denom) : 0.0;
                delta = std::clamp (delta, -0.5, 0.5);

                const double freq = (static_cast<double> (bin) + delta) * freqPerBin;
                if (freq < 55.0 || freq > 1320.0)
                    continue;

                const double midiFloat = 69.0 + 12.0 * std::log2 (freq / 440.0);
                const int midiNote = static_cast<int> (std::round (midiFloat));
                if (midiNote < 33 || midiNote > 88)
                    continue;

                const int pc = ((midiNote % 12) + 12) % 12;

                // Keep only the strongest peak per MIDI note inside this frame
                // (removes high-octave bin count bias without losing temporal duration)
                if (freq >= 65.0 && midiNote >= 36 && midiNote <= 88)
                {
                    if (c > frameMidiMag[static_cast<size_t> (midiNote)])
                        frameMidiMag[static_cast<size_t> (midiNote)] = c;
                    if (c > frameMaxMag)
                        frameMaxMag = c;
                }

                // Track dominant bass fundamental inside 55..200 Hz
                if (freq <= 200.0 && c > bestBassMag)
                {
                    bestBassMag = c;
                    bestBassPc = pc;
                }
            }

            if (frameMaxMag > 1e-3)
            {
                std::array<double, 12> frameChroma {};
                for (size_t m = 36; m <= 88; ++m)
                {
                    if (frameMidiMag[m] > 0.0)
                    {
                        const double normMag = frameMidiMag[m] / frameMaxMag;
                        frameChroma[m % 12] += std::log1p (5.0 * normMag);
                    }
                }

                double normSq = 0.0;
                for (double v : frameChroma)
                    normSq += v * v;

                const double l2 = std::sqrt (normSq);
                if (l2 > 1e-9)
                {
                    for (size_t pc = 0; pc < 12; ++pc)
                        totalChroma[pc] += frameChroma[pc] / l2;
                    ++activeFrames;
                }
            }

            if (bestBassPc >= 0 && bestBassMag > frameMaxMag * 0.15)
            {
                bassChroma[static_cast<size_t> (bestBassPc)] += bestBassMag;
                ++bassFrames;
            }

            pos += kHopSize;
        }
        while (pos + kFftSize <= segLen);

        if (activeFrames <= 0)
            return result;

        const double maxChroma = *std::max_element (totalChroma.begin(), totalChroma.end());
        if (maxChroma <= 1e-9)
            return result;

        for (auto& v : totalChroma)
            v /= maxChroma;

        const double maxBass = *std::max_element (bassChroma.begin(), bassChroma.end());
        const bool hasReliableBass = (maxBass > 1e-9) && (bassFrames >= std::max (1, activeFrames / 5));
        if (hasReliableBass)
        {
            for (auto& b : bassChroma)
                b /= maxBass;
        }

        struct ScoredKey
        {
            int keyIndex;
            double score;
            double corr;
        };

        std::array<ScoredKey, 24> scores {};
        for (size_t i = 0; i < kKeys.size(); ++i)
        {
            const auto& info = kKeys[i];
            const auto& profile = info.isMajor ? kMajorProfile : kMinorProfile;
            const double corr = pearsonCorrelation (totalChroma, profile, info.pitchClass);

            double finalScore = corr;
            if (hasReliableBass)
            {
                const double bassRoot = bassChroma[static_cast<size_t> (info.pitchClass)];
                const double bassFifth = bassChroma[static_cast<size_t> ((info.pitchClass + 7) % 12)];
                const double bassScore = 0.75 * bassRoot + 0.25 * bassFifth;
                finalScore = 0.75 * corr + 0.25 * bassScore;
            }

            scores[i] = { info.index, finalScore, corr };
        }

        std::sort (scores.begin(), scores.end(), [] (const ScoredKey& a, const ScoredKey& b)
        {
            return a.score > b.score;
        });

        const double best = std::max (0.0, scores[0].score);
        const double refSum = std::max (1e-6,
            std::max (0.0, scores[0].score)
            + std::max (0.0, scores[1].score)
            + std::max (0.0, scores[2].score));

        int prevConf = 99;
        for (size_t i = 0; i < 3; ++i)
        {
            const double posScore = std::max (0.0, scores[i].score);
            const double relative = posScore / refSum;
            const double scaled = (best > 0.0) ? (posScore * 0.65 + relative * 0.90) : 0.0;
            int pct = std::clamp (static_cast<int> (std::round (scaled * 99.0)), 1, prevConf);
            if (posScore <= 1e-6)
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
