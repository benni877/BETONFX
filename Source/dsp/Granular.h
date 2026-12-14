#pragma once

#include "Common.h"
#include "Scale.h"
#include <array>

namespace beton::dsp
{
/**
    MODULE 04 - granular cloud.
    Records its input into a ~4 s ring and sprays Hann-windowed grains read from
    the recent past (position jitter), optionally transposed (pitch jitter, can be
    quantised to the key's scale) and panned (stereo spread).
*/
class Granular
{
public:
    struct Params
    {
        float sizeMs = 80.0f, density = 15.0f, posJitter = 0.2f, pitchJitter = 0.0f, spread = 0.5f;
        float mix = 0.0f;          // 0..1, already 0 when the module is bypassed
        bool  quantize = true;
        int   scale = 0;
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        ring.prepare ((int) (sampleRate * 4.0));
        mix.setTime (sr, 0.03);
        for (int i = 0; i < windowSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * (float) std::cos (2.0 * kPi * i / (windowSize - 1));
        reset();
    }

    void reset()
    {
        ring.clear();
        t = 0;
        for (auto& g : grains) g = {};
        spawnIn = 0.0;
        mix.snap (0.0f);
        rng.seed (0x51A3C0DEull);
    }

    void process (float* L, float* R, int n, const Params& p) noexcept
    {
        mix.target = std::clamp (p.mix, 0.0f, 1.0f);
        const double grainLen = std::clamp ((double) p.sizeMs, 10.0, 500.0) * 0.001 * sr;
        const double density = std::clamp ((double) p.density, 0.5, 200.0);
        const double overlap = density * grainLen / sr;
        const float norm = (float) (1.0 / std::sqrt (std::max (1.0, overlap)));
        const double maxJitter = 1.0 * sr;    // up to 1 s back in time

        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = R[i];
            ring.write (t, inL, inR);
            const float m = mix.next();

            if (m <= 0.0f && mix.target <= 0.0f)
            {
                ++t;
                continue;   // fully dry: input passes untouched
            }

            spawnIn -= 1.0;
            if (spawnIn <= 0.0)
            {
                spawn (grainLen, p, maxJitter);
                spawnIn += sr / density * (0.5 + rng.uni());
            }

            float wl = 0.0f, wr = 0.0f;
            for (auto& g : grains)
            {
                if (! g.active) continue;
                const double ph = g.age / g.len;
                const float w = window[(size_t) std::min (windowSize - 1, (int) (ph * (windowSize - 1)))];
                float a, b;
                ring.read (g.pos, t, a, b);
                const float mono = 0.5f * (a + b);
                // keep some of the original stereo image, pan the rest
                wl += w * (0.5f * a + mono * g.gl);
                wr += w * (0.5f * b + mono * g.gr);
                g.pos += g.rate;
                if (++g.age >= g.len) g.active = false;
            }

            L[i] = inL * (1.0f - m) + wl * norm * m;
            R[i] = inR * (1.0f - m) + wr * norm * m;
            ++t;
        }
    }

private:
    struct Grain
    {
        bool active = false;
        double pos = 0.0, rate = 1.0, len = 1.0;
        double age = 0.0;
        float gl = 0.5f, gr = 0.5f;
    };

    void spawn (double grainLen, const Params& p, double maxJitter) noexcept
    {
        Grain* slot = nullptr;
        for (auto& g : grains)
            if (! g.active) { slot = &g; break; }
        if (slot == nullptr)
            return;

        float semis = p.pitchJitter * rng.bi();
        if (p.quantize && p.pitchJitter >= 0.5f)
        {
            // pick a random scale interval inside the jitter range
            const int range = (int) std::floor (p.pitchJitter);
            int cands[64]; int nc = 0;
            Scale::forEachInterval (p.scale, range, [&] (int iv) { if (nc < 64) cands[nc++] = iv; });
            semis = nc > 0 ? (float) cands[rng.range (nc)] : 0.0f;
        }
        const double rate = std::pow (2.0, semis / 12.0);
        const double len = grainLen * (0.85 + 0.3 * rng.uni());

        // Start far enough back so a faster grain never overtakes the write head.
        const double guard = len * std::max (0.0, rate - 1.0) + 4.0;
        const double delay = guard + p.posJitter * maxJitter * rng.uni();

        const float pan = std::clamp (p.spread * rng.bi(), -1.0f, 1.0f);
        const float angle = (float) ((pan + 1.0f) * 0.25 * kPi);

        slot->active = true;
        slot->pos = (double) t - delay;
        slot->rate = rate;
        slot->len = std::max (16.0, len);
        slot->age = 0.0;
        slot->gl = 0.7071f * std::cos (angle);
        slot->gr = 0.7071f * std::sin (angle);
    }

    static constexpr int windowSize = 2048;
    double sr = 44100.0;
    StereoRing ring;
    int64_t t = 0;
    std::array<Grain, 64> grains {};
    std::array<float, windowSize> window {};
    double spawnIn = 0.0;
    Smooth mix;
    Rng rng;
};
} // namespace beton::dsp
