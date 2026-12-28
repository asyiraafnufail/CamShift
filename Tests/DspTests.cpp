#include "Engine/CamelotMap.h"
#include "Engine/KeyDetector.h"

#include <array>
#include <cmath>
#include <iostream>
#include <vector>

namespace
{
    int gFailures = 0;

    void expect (bool cond, const char* msg)
    {
        if (! cond)
        {
            std::cerr << "[FAIL] " << msg << "\n";
            ++gFailures;
        }
    }

    juce::AudioBuffer<float> makeChordBuffer (double sampleRate,
                                              double seconds,
                                              const std::vector<int>& midiNotes)
    {
        const int numSamples = static_cast<int> (std::round (sampleRate * seconds));
        juce::AudioBuffer<float> buf (2, numSamples);
        buf.clear();

        constexpr double twoPi = 6.2831853071795864769;
        const float gain = 0.5f / static_cast<float> (midiNotes.size());

        for (int n = 0; n < numSamples; ++n)
        {
            double s = 0.0;
            const double t = static_cast<double> (n) / sampleRate;
            for (int midi : midiNotes)
            {
                const double freq = 440.0 * std::pow (2.0, (midi - 69) / 12.0);
                s += std::sin (twoPi * freq * t);
                s += 0.35 * std::sin (twoPi * (freq * 2.0) * t);
            }
            const float sample = static_cast<float> (s) * gain;
            buf.setSample (0, n, sample);
            buf.setSample (1, n, sample);
        }

        return buf;
    }

    bool inTop3 (const CamShift::KeyDetectionResult& res, int expectedKeyIndex)
    {
        if (! res.valid)
            return false;
        for (const auto& c : res.top3)
            if (c.keyIndex == expectedKeyIndex)
                return true;
        return false;
    }
}

int main()
{
    // 1. Verify CamelotMap bijection & spot checks
    std::array<bool, 24> seen {};
    for (int i = 0; i < 24; ++i)
    {
        const auto& info = CamShift::getKeyInfo (i);
        expect (info.index == i, "KeyInfo.index matches array index");
        const int slot = info.pitchClass + (info.isMajor ? 12 : 0);
        expect (! seen[static_cast<size_t> (slot)], "Unique (pitchClass, isMajor) pair");
        seen[static_cast<size_t> (slot)] = true;
        expect (CamShift::findKeyIndex (info.pitchClass, info.isMajor) == i, "findKeyIndex roundtrip");
    }

    expect (std::string (CamShift::getKeyInfo (CamShift::findKeyIndex (9, false)).camelotCode) == "8A", "A Min is 8A");
    expect (std::string (CamShift::getKeyInfo (CamShift::findKeyIndex (0, true)).camelotCode) == "8B", "C Maj is 8B");
    expect (std::string (CamShift::getKeyInfo (CamShift::findKeyIndex (0, false)).camelotCode) == "5A", "C Min is 5A");
    expect (std::string (CamShift::getKeyInfo (CamShift::findKeyIndex (6, false)).camelotCode) == "11A", "F# Min is 11A");

    // 2. Verify shortest semitones & Flip Octave
    expect (CamShift::shortestSemitones (9, 0) == 3, "A -> C shortest is +3");
    expect (CamShift::applyFlipOctave (3, true) == -9, "Flip +3 is -9");
    expect (CamShift::shortestSemitones (0, 9) == -3, "C -> A shortest is -3");
    expect (CamShift::applyFlipOctave (-3, true) == 9, "Flip -3 is +9");
    expect (CamShift::shortestSemitones (0, 6) == 6, "C -> F# shortest is +6");
    expect (CamShift::applyFlipOctave (6, true) == -6, "Flip +6 is -6");
    expect (CamShift::shortestSemitones (9, 9) == 0, "A -> A shortest is 0");
    expect (CamShift::applyFlipOctave (0, true) == 0, "Flip 0 is 0");

    // 3. Verify KeyDetector on synthetic chords
    constexpr double sr = 48000.0;
    const auto cMaj = makeChordBuffer (sr, 3.0, { 48, 52, 55, 60, 64, 67, 72 });
    const auto cMajRes = CamShift::KeyDetector::analyze (cMaj, sr, 0, cMaj.getNumSamples());
    expect (cMajRes.valid, "C Maj detection valid");
    expect (inTop3 (cMajRes, CamShift::findKeyIndex (0, true)), "C Maj (8B) in Top 3");
    expect (cMajRes.top3[0].confidencePercent >= cMajRes.top3[1].confidencePercent, "Confidence monotonic 0>=1");
    expect (cMajRes.top3[1].confidencePercent >= cMajRes.top3[2].confidencePercent, "Confidence monotonic 1>=2");

    const auto aMin = makeChordBuffer (sr, 3.0, { 45, 48, 52, 57, 60, 64, 69 });
    const auto aMinRes = CamShift::KeyDetector::analyze (aMin, sr, 0, aMin.getNumSamples());
    expect (aMinRes.valid, "A Min detection valid");
    expect (inTop3 (aMinRes, CamShift::findKeyIndex (9, false)), "A Min (8A) in Top 3");

    const auto fsMin = makeChordBuffer (sr, 3.0, { 42, 45, 49, 54, 57, 61, 66 });
    const auto fsMinRes = CamShift::KeyDetector::analyze (fsMin, sr, 0, fsMin.getNumSamples());
    expect (fsMinRes.valid, "F# Min detection valid");
    expect (inTop3 (fsMinRes, CamShift::findKeyIndex (6, false)), "F# Min (11A) in Top 3");

    // 4. Verify silence returns invalid
    juce::AudioBuffer<float> silent (2, 16384);
    silent.clear();
    const auto silentRes = CamShift::KeyDetector::analyze (silent, sr, 0, silent.getNumSamples());
    expect (! silentRes.valid, "Silence returns invalid");

    if (gFailures == 0)
    {
        std::cout << "[PASS] All CamShift DSP tests passed.\n";
        return 0;
    }

    std::cerr << "[FAIL] " << gFailures << " test(s) failed.\n";
    return 1;
}
