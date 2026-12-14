#pragma once

#include "dsp/Common.h"
#include <vector>

/** Shared pattern library: slice orders and melodic contours, used by the
    factory presets and by the preset generator. */
namespace beton::patterns
{
inline std::vector<int> slicePattern (int type, int n, dsp::Rng& rng)
{
    std::vector<int> v ((size_t) n);
    for (int s = 0; s < n; ++s)
    {
        int x = s;
        switch (type % 14)
        {
            case 0:  x = s; break;                                         // identity
            case 1:  x = s ^ 1; break;                                     // swap pairs
            case 2:  x = n - 1 - s; break;                                 // whole bar backwards
            case 3:  x = (s % 2 == 0) ? s / 2 : n / 2 + s / 2; break;      // interleave halves
            case 4:  x = (s + n / 4) % n; break;                           // rotate a quarter
            case 5:  x = (s / 4) * 4 + 3 - s % 4; break;                   // groups of 4 backwards
            case 6:  x = s - s % 2; break;                                 // stutter pairs
            case 7:  x = (s * 3) % n; break;                               // skip by 3
            case 8:  x = (s * 5) % n; break;                               // skip by 5
            case 9:  x = s; break;                                         // random permutation below
            case 10: x = rng.range (n); break;                             // free pick
            case 11: x = s % (n / 2); break;                               // first half twice
            case 12: x = (s + n / 2) % n; break;                           // halves swapped
            case 13: x = (s % 4 == 3) ? (s + 5) % n : s; break;            // every 4th steals ahead
            default: break;
        }
        v[(size_t) s] = x;
    }
    if (type % 14 == 9)
        for (int i = n - 1; i > 0; --i)
            std::swap (v[(size_t) i], v[(size_t) rng.range (i + 1)]);
    return v;
}

inline constexpr int contours[][16] = {
    { 0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0 },
    { 0, 2, 4, 5,  7, 9, 11, 12,  12, 11, 9, 7,  5, 4, 2, 0 },
    { 0, 7, 0, 5,  0, 3, 0, 2,  0, 7, 0, 5,  0, 10, 0, 12 },
    { 12, 0, 12, 0,  7, 0, 5, 0,  12, 0, 12, 0,  3, 0, 2, 0 },
    { 0, 0, 3, 3,  5, 5, 7, 7,  10, 10, 7, 7,  5, 5, 3, 3 },
    { 0, -2, -3, -5,  -7, -8, -10, -12,  -12, -10, -8, -7,  -5, -3, -2, 0 },
    { 0, 4, 7, 12,  7, 4, 0, -5,  0, 3, 7, 10,  7, 3, 0, -5 },
    { 0, 0, 0, 12,  0, 0, 7, 0,  0, 0, 0, 12,  0, 5, 7, 0 },
    { 0, 2, 3, 0,  0, 2, 5, 3,  0, -2, -5, -7,  0, 0, 0, 0 },
    { 0, 0, 5, 5,  0, 0, 7, 7,  0, 0, 3, 3,  0, 0, -5, -5 },
    { 7, 5, 3, 2,  0, 2, 3, 5,  7, 9, 10, 12,  10, 9, 7, 5 },
    { 0, 12, 0, 12,  0, -12, 0, -12,  0, 7, 0, 7,  0, -5, 0, -5 },
    { -12, -12, 0, 0,  -12, -12, 0, 0,  -5, -5, 0, 0,  -7, -7, 0, 0 },
    { 0, 3, 0, 7,  0, 10, 0, 15,  0, 10, 0, 7,  0, 3, 0, 0 },
    { 5, 0, 5, 0,  3, 0, 3, 0,  2, 0, 2, 0,  0, 0, -2, 0 },
    { 0, 0, 0, 0,  2, 2, 2, 2,  4, 4, 4, 4,  7, 7, 7, 7 },
};
constexpr int numContours = (int) (sizeof (contours) / sizeof (contours[0]));

/** Euclidean rhythm: true on k evenly spread hits out of n. */
inline bool euclid (int s, int k, int n) { return ((s * k) % n) < k; }
} // namespace beton::patterns
