#pragma once

#include <cstdint>

namespace beton
{
class BetonProcessor;

/** RANDOMIZE: rolls slice order, reverse, repeats and pitches of all steps.
    strength 0..1 = probability and size of each change. Pitches are always
    chosen from the selected key/scale. Runs on the message thread. */
struct Randomizer
{
    static void apply (BetonProcessor& proc, float strength, uint64_t seed);
};
} // namespace beton
