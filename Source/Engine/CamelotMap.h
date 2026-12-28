#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace CamShift
{
    struct KeyInfo
    {
        int index;
        int pitchClass; // 0=C, 1=C#, ..., 11=B
        bool isMajor;
        const char* keyName;
        const char* camelotCode;
        const char* comboLabel;
    };

    inline constexpr std::array<KeyInfo, 24> kKeys = {{
        // Minor (A): 0..11 -> 1A..12A
        {  0,  8, false, "Ab Min", "1A",  "1A . Ab Min"  },
        {  1,  3, false, "Eb Min", "2A",  "2A . Eb Min"  },
        {  2, 10, false, "Bb Min", "3A",  "3A . Bb Min"  },
        {  3,  5, false, "F Min",  "4A",  "4A . F Min"   },
        {  4,  0, false, "C Min",  "5A",  "5A . C Min"   },
        {  5,  7, false, "G Min",  "6A",  "6A . G Min"   },
        {  6,  2, false, "D Min",  "7A",  "7A . D Min"   },
        {  7,  9, false, "A Min",  "8A",  "8A . A Min"   },
        {  8,  4, false, "E Min",  "9A",  "9A . E Min"   },
        {  9, 11, false, "B Min",  "10A", "10A . B Min"  },
        { 10,  6, false, "F# Min", "11A", "11A . F# Min" },
        { 11,  1, false, "Db Min", "12A", "12A . Db Min" },

        // Major (B): 12..23 -> 1B..12B
        { 12, 11, true,  "B Maj",  "1B",  "1B . B Maj"   },
        { 13,  6, true,  "F# Maj", "2B",  "2B . F# Maj"  },
        { 14,  1, true,  "Db Maj", "3B",  "3B . Db Maj"  },
        { 15,  8, true,  "Ab Maj", "4B",  "4B . Ab Maj"  },
        { 16,  3, true,  "Eb Maj", "5B",  "5B . Eb Maj"  },
        { 17, 10, true,  "Bb Maj", "6B",  "6B . Bb Maj"  },
        { 18,  5, true,  "F Maj",  "7B",  "7B . F Maj"   },
        { 19,  0, true,  "C Maj",  "8B",  "8B . C Maj"   },
        { 20,  7, true,  "G Maj",  "9B",  "9B . G Maj"   },
        { 21,  2, true,  "D Maj",  "10B", "10B . D Maj"  },
        { 22,  9, true,  "A Maj",  "11B", "11B . A Maj"  },
        { 23,  4, true,  "E Maj",  "12B", "12B . E Maj"  }
    }};

    inline const KeyInfo& getKeyInfo (int keyIndex) noexcept
    {
        const int clamped = std::clamp (keyIndex, 0, static_cast<int> (kKeys.size()) - 1);
        return kKeys[static_cast<size_t> (clamped)];
    }

    inline int findKeyIndex (int pitchClass, bool isMajor) noexcept
    {
        const int pc = ((pitchClass % 12) + 12) % 12;
        for (const auto& info : kKeys)
        {
            if (info.pitchClass == pc && info.isMajor == isMajor)
                return info.index;
        }
        return isMajor ? 19 : 7;
    }

    inline int shortestSemitones (int detectedPitchClass, int targetPitchClass) noexcept
    {
        const int det = ((detectedPitchClass % 12) + 12) % 12;
        const int tgt = ((targetPitchClass % 12) + 12) % 12;
        const int rawDiff = (tgt - det + 12) % 12;
        return (rawDiff > 6) ? (rawDiff - 12) : rawDiff;
    }

    inline int applyFlipOctave (int shortest, bool flipOctave) noexcept
    {
        if (! flipOctave || shortest == 0)
            return shortest;
        return (shortest > 0) ? (shortest - 12) : (shortest + 12);
    }

    inline int computeActiveSemitones (int detectedKeyIndex, int targetKeyIndex, bool flipOctave) noexcept
    {
        if (detectedKeyIndex < 0 || targetKeyIndex < 0)
            return 0;
        const auto& det = getKeyInfo (detectedKeyIndex);
        const auto& tgt = getKeyInfo (targetKeyIndex);
        return applyFlipOctave (shortestSemitones (det.pitchClass, tgt.pitchClass), flipOctave);
    }

    inline float computeTotalCents (int activeSemitones, float fineTuneCents) noexcept
    {
        return static_cast<float> (activeSemitones) * 100.0f + fineTuneCents;
    }
}
