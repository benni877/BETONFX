#pragma once

#include <array>
#include <cmath>
#include <cstdlib>

namespace beton::dsp
{
/** Scale tables and snapping. Index order matches choices::scales(). */
struct Scale
{
    static constexpr int numScales = 8;

    static const std::array<bool, 12>& mask (int scaleIndex) noexcept
    {
        static const std::array<std::array<bool, 12>, numScales> masks = []
        {
            const int defs[numScales][8] = {
                { 0, 2, 4, 5, 7, 9, 11, -1 },   // Major
                { 0, 2, 3, 5, 7, 8, 10, -1 },   // Natural minor
                { 0, 2, 3, 5, 7, 9, 10, -1 },   // Dorian
                { 0, 1, 3, 5, 7, 8, 10, -1 },   // Phrygian
                { 0, 2, 3, 5, 7, 8, 11, -1 },   // Harmonic minor
                { 0, 2, 4, 7, 9, -1, -1, -1 },  // Pentatonic major
                { 0, 3, 5, 7, 10, -1, -1, -1 }, // Pentatonic minor
                { 0, 1, 2, 3, 4, 5, 6, 7 },     // Chromatic (filled below)
            };
            std::array<std::array<bool, 12>, numScales> m {};
            for (int s = 0; s < numScales; ++s)
                for (int k = 0; k < 8; ++k)
                    if (defs[s][k] >= 0)
                        m[(size_t) s][(size_t) defs[s][k]] = true;
            m[numScales - 1].fill (true);
            return m;
        }();
        return masks[(size_t) (scaleIndex >= 0 && scaleIndex < numScales ? scaleIndex : numScales - 1)];
    }

    static bool contains (int scaleIndex, int semitoneFromRoot) noexcept
    {
        return mask (scaleIndex)[(size_t) (((semitoneFromRoot % 12) + 12) % 12)];
    }

    /** Snap an interval (semitones relative to the key's root) to the nearest
        scale member. Ties go towards zero so small offsets stay small. */
    static int snapInterval (int semis, int scaleIndex) noexcept
    {
        if (contains (scaleIndex, semis))
            return semis;
        for (int d = 1; d < 12; ++d)
        {
            const int towardZero = semis > 0 ? semis - d : semis + d;
            const int awayZero   = semis > 0 ? semis + d : semis - d;
            if (contains (scaleIndex, towardZero)) return towardZero;
            if (contains (scaleIndex, awayZero))   return awayZero;
        }
        return semis;
    }

    /** Snap an absolute (fractional) MIDI note to the nearest note of key+scale. */
    static int snapNote (float midiNote, int key, int scaleIndex) noexcept
    {
        const int base = (int) std::lround (midiNote);
        int best = base;
        float bestDist = 1.0e9f;
        for (int d = -6; d <= 6; ++d)
        {
            const int cand = base + d;
            if (! contains (scaleIndex, cand - key))
                continue;
            const float dist = std::abs ((float) cand - midiNote);
            if (dist < bestDist) { bestDist = dist; best = cand; }
        }
        return best;
    }

    /** All scale intervals within [-range, range] (used by the randomizer / grain quantizer). */
    template <typename Fn>
    static void forEachInterval (int scaleIndex, int range, Fn&& fn)
    {
        for (int i = -range; i <= range; ++i)
            if (contains (scaleIndex, i))
                fn (i);
    }
};
} // namespace beton::dsp
