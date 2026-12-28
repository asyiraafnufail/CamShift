#include "Engine/CamelotMap.h"
#include "Engine/KeyDetector.h"

#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <vector>
#include <juce_audio_formats/juce_audio_formats.h>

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

    juce::AudioBuffer<float> makeProgressionBuffer (double sampleRate,
                                                    double secondsPerChord,
                                                    const std::vector<std::vector<int>>& chords)
    {
        const int chordSamples = static_cast<int> (std::round (sampleRate * secondsPerChord));
        const int totalSamples = chordSamples * static_cast<int> (chords.size());
        juce::AudioBuffer<float> buf (2, totalSamples);
        buf.clear();

        constexpr double twoPi = 6.2831853071795864769;
        for (size_t c = 0; c < chords.size(); ++c)
        {
            const auto& notes = chords[c];
            const float gain = 0.5f / static_cast<float> (notes.size());
            const int offset = static_cast<int> (c) * chordSamples;

            for (int n = 0; n < chordSamples; ++n)
            {
                double s = 0.0;
                const double t = static_cast<double> (n) / sampleRate;
                for (size_t idx = 0; idx < notes.size(); ++idx)
                {
                    const int midi = notes[idx];
                    const double weight = (idx == 0) ? 1.6 : 1.0; // Bass root slightly stronger
                    const double freq = 440.0 * std::pow (2.0, (midi - 69) / 12.0);
                    s += weight * std::sin (twoPi * freq * t);
                    s += weight * 0.30 * std::sin (twoPi * (freq * 2.0) * t);
                }
                const float sample = static_cast<float> (s) * gain;
                buf.setSample (0, offset + n, sample);
                buf.setSample (1, offset + n, sample);
            }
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

    int runAnalyzeCli (const juce::String& pathStr)
    {
        juce::File target (pathStr);
        if (! target.exists())
        {
            std::cerr << "[ERROR] Path not found: " << pathStr.toStdString() << "\n";
            return 2;
        }

        juce::Array<juce::File> files;
        if (target.isDirectory())
        {
            target.findChildFiles (files, juce::File::findFiles, false, "*.flac;*.wav;*.mp3");
            files.sort();
        }
        else
        {
            files.add (target);
        }

        juce::AudioFormatManager fm;
        fm.registerBasicFormats();

        std::cout << std::fixed << std::setprecision (3);
        for (const auto& f : files)
        {
            std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (f));
            if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
            {
                std::cout << f.getFileName().toStdString() << " => [UNREADABLE]\n";
                continue;
            }

            const int64_t maxCap = static_cast<int64_t> (reader->sampleRate * 600.0);
            const int numSamples = static_cast<int> (std::min<int64_t> (reader->lengthInSamples, maxCap));
            juce::AudioBuffer<float> buf (2, numSamples);
            buf.clear();
            if (reader->numChannels == 1)
            {
                reader->read (&buf, 0, numSamples, 0, true, false);
                buf.copyFrom (1, 0, buf, 0, 0, numSamples);
            }
            else
            {
                reader->read (&buf, 0, numSamples, 0, true, true);
            }

            const auto res = CamShift::KeyDetector::analyze (buf, reader->sampleRate, 0, numSamples);
            std::cout << f.getFileName().toStdString() << " => ";
            if (! res.valid)
            {
                std::cout << "[INVALID]\n";
                continue;
            }

            for (size_t i = 0; i < 3; ++i)
            {
                const auto& c = res.top3[i];
                const auto& info = CamShift::getKeyInfo (c.keyIndex);
                if (i > 0)
                    std::cout << " | ";
                std::cout << "#" << (i + 1) << ": " << info.keyName
                          << " (" << info.camelotCode << ") "
                          << c.confidencePercent << "% (r=" << c.correlation << ")";
            }
            std::cout << "\n";
        }
        return 0;
    }
}

int main (int argc, char* argv[])
{
    if (argc >= 3 && std::string (argv[1]) == "--analyze")
        return runAnalyzeCli (juce::String::fromUTF8 (argv[2]));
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

    // 4. Verify Relative Minor vs Relative Major disambiguation (7A D Min vs 7B F Maj)
    // D Minor progression: Dm -> Bb -> C -> Dm (bass D2=38, Bb1=34, C2=36, D2=38)
    const auto dMinProg = makeProgressionBuffer (sr, 1.0, {
        { 38, 50, 53, 57, 62 }, // Dm
        { 34, 46, 50, 53, 58 }, // Bb
        { 36, 48, 52, 55, 60 }, // C
        { 38, 50, 53, 57, 62 }  // Dm
    });
    const auto dMinProgRes = CamShift::KeyDetector::analyze (dMinProg, sr, 0, dMinProg.getNumSamples());
    expect (dMinProgRes.valid, "D Min progression valid");
    expect (dMinProgRes.top3[0].keyIndex == CamShift::findKeyIndex (2, false),
            "D Min progression ranks 7A (D Min) #1 over 7B (F Maj)");

    // F Major progression: F -> C -> Dm -> F (bass F2=41, C2=36, D2=38, F2=41)
    const auto fMajProg = makeProgressionBuffer (sr, 1.0, {
        { 41, 53, 57, 60, 65 }, // F
        { 36, 48, 52, 55, 60 }, // C
        { 38, 50, 53, 57, 62 }, // Dm
        { 41, 53, 57, 60, 65 }  // F
    });
    const auto fMajProgRes = CamShift::KeyDetector::analyze (fMajProg, sr, 0, fMajProg.getNumSamples());
    expect (fMajProgRes.valid, "F Maj progression valid");
    expect (fMajProgRes.top3[0].keyIndex == CamShift::findKeyIndex (5, true),
            "F Maj progression ranks 7B (F Maj) #1 over 7A (D Min)");

    // Pop minor progression without F chord root: Bb -> C -> Am -> Dm
    const auto popDMinProg = makeProgressionBuffer (sr, 1.0, {
        { 34, 46, 50, 53, 58 }, // Bb
        { 36, 48, 52, 55, 60 }, // C
        { 33, 45, 48, 52, 57 }, // Am
        { 38, 50, 53, 57, 62 }  // Dm
    });
    const auto popDMinRes = CamShift::KeyDetector::analyze (popDMinProg, sr, 0, popDMinProg.getNumSamples());
    expect (popDMinRes.valid, "Pop D Min progression valid");
    expect (popDMinRes.top3[0].keyIndex == CamShift::findKeyIndex (2, false),
            "Pop D Min (Bb-C-Am-Dm) ranks 7A (D Min) #1 over 7B (F Maj)");

    // 5. Verify silence returns invalid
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
