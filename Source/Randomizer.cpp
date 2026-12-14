#include "Randomizer.h"
#include "PluginProcessor.h"
#include "dsp/Scale.h"
#include "dsp/Common.h"

namespace beton
{
void Randomizer::apply (BetonProcessor& proc, float strength, uint64_t seed)
{
    strength = juce::jlimit (0.0f, 1.0f, strength);
    if (strength <= 0.0f)
        return;

    dsp::Rng rng;
    rng.seed (seed);

    auto real = [&] (int i) { auto* p = proc.param (i); return p->convertFrom0to1 (p->getValue()); };

    const int steps = choices::stepsValue ((int) std::lround (real (pid::slcSteps)));
    const int scale = (int) std::lround (real (pid::pitScale));

    // Pitch candidates: scale intervals within a range that grows with the strength.
    const int range = juce::jlimit (2, 24, (int) std::lround (2.0f + strength * 22.0f));
    std::vector<int> intervals;
    dsp::Scale::forEachInterval (scale, range, [&] (int iv) { intervals.push_back (iv); });

    // Slice order: start from a shuffled permutation so every slice appears,
    // then mix it with the identity depending on the strength.
    std::vector<int> perm ((size_t) steps);
    for (int i = 0; i < steps; ++i) perm[(size_t) i] = i;
    for (int i = steps - 1; i > 0; --i)
        std::swap (perm[(size_t) i], perm[(size_t) rng.range (i + 1)]);

    for (int s = 0; s < pid::maxSteps; ++s)
    {
        const int local = s % steps;

        if (rng.uni() < strength)
        {
            // mostly permutation, sometimes a free pick (allows repeated slices)
            const int slice = rng.uni() < 0.7f ? perm[(size_t) local] : rng.range (steps);
            proc.setParamValue (pid::step (s, pid::fSlice), (float) (slice + 1));
        }

        if (rng.uni() < strength)
            proc.setParamValue (pid::step (s, pid::fRev), rng.uni() < 0.3f ? 1.0f : 0.0f);

        if (rng.uni() < strength * 0.8f)
        {
            const float r = rng.uni();
            const int rep = r < 0.62f ? 0 : (r < 0.88f ? 1 : 2);
            proc.setParamValue (pid::step (s, pid::fRep), (float) rep);
        }

        if (rng.uni() < strength && ! intervals.empty())
        {
            int semis = 0;
            if (rng.uni() > 0.25f)
            {
                // favour smaller intervals: pick twice, keep the smaller one
                const int a = intervals[(size_t) rng.range ((int) intervals.size())];
                const int b = intervals[(size_t) rng.range ((int) intervals.size())];
                semis = std::abs (a) < std::abs (b) ? a : b;
                if (rng.uni() < strength * 0.5f) semis = std::abs (a) >= std::abs (b) ? a : b;
            }
            proc.setParamValue (pid::step (s, pid::fPitch), (float) dsp::Scale::snapInterval (semis, scale));
        }
    }

    proc.presets.setCurrentName (proc.presets.getCurrentName().upToFirstOccurrenceOf (" *", false, false) + " *");
}
} // namespace beton
