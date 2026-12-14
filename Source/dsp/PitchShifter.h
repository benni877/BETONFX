#pragma once

#include "Common.h"
#include <array>

namespace beton::dsp
{
/**
    MODULE 02 - granular pitch shifter (own implementation, no external code).

    The input is written into a short delay line. Overlapping Hann-windowed grains
    read it back at the pitch ratio. Every grain is centred around a fixed delay
    (the reported plugin latency), so:
      - at ratio 1 the output is exactly the input delayed by 'latency' samples,
      - for any ratio the read heads never overtake the write head.

    Each new grain is aligned to the waveform of the grain it replaces
    (correlation search, WSOLA principle), so grain hops do not add phase jumps
    and the shifted pitch is exact.

    Pitch changes are scheduled with a time stamp so they line up with the slicer's
    step boundaries; on a change the old grains are released with a short
    raised-cosine crossfade into a new grain (no clicks, crisp steps).
*/
class PitchShifter
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        latency = (int) std::lround (0.05 * sr);
        ring.prepare (latency * 4 + 64);
        xfadeLen = std::max (16, (int) std::lround (0.006 * sr));
        maxGrain = std::max (64, (int) std::lround (0.07 * sr));
        decimStep = std::max (1, (int) std::lround (sr / 48000.0));
        alignRange = (int) std::lround (0.008 * sr);
        reset();
    }

    int getLatency() const noexcept { return latency; }

    void reset()
    {
        ring.clear();
        t = 0;
        for (auto& g : grains) g = {};
        qHead = qTail = 0;
        currentSemis = 0.0f;
        ratio = 1.0;
        spawnTimer = 0;
        lastGrain = -1;
    }

    /** 'inputTime' = absolute index of the input sample where the new pitch starts. */
    void schedule (int64_t inputTime, float semis) noexcept
    {
        const int nextTail = (qTail + 1) % (int) queue.size();
        if (nextTail == qHead)            // full: drop the oldest entry
            qHead = (qHead + 1) % (int) queue.size();
        queue[(size_t) qTail] = { inputTime, std::clamp (semis, -36.0f, 36.0f) };
        qTail = nextTail;
    }

    void process (float* L, float* R, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            ring.write (t, L[i], R[i]);

            while (qHead != qTail && queue[(size_t) qHead].time + latency <= t)
            {
                const float s = queue[(size_t) qHead].semis;
                qHead = (qHead + 1) % (int) queue.size();
                if (std::abs (s - currentSemis) > 1.0e-4f)
                    changePitch (s);
            }

            if (--spawnTimer <= 0)
                spawn (false);

            float outL = 0.0f, outR = 0.0f, ampSum = 0.0f;
            for (auto& g : grains)
            {
                if (! g.active) continue;
                const float amp = g.amplitude();
                float a, b;
                ring.read (g.pos, t, a, b);
                outL += a * amp; outR += b * amp;
                ampSum += amp;
                g.pos += g.rate;
                g.advance();
            }
            if (ampSum > 1.0001f)
            {
                const float k = 1.0f / ampSum;
                outL *= k; outR *= k;
            }
            L[i] = outL;
            R[i] = outR;
            ++t;
        }
    }

    float getCurrentSemis() const noexcept { return currentSemis; }

private:
    struct Grain
    {
        bool active = false, releasing = false;
        double pos = 0.0, rate = 1.0;
        int age = 0, a = 1, s = 0, r = 1;
        float relFrom = 0.0f;
        int relAge = 0, relLen = 1;

        float amplitude() const noexcept
        {
            if (releasing)
                return relFrom * (0.5f + 0.5f * (float) std::cos (kPi * relAge / relLen));
            if (age < a)      return 0.5f - 0.5f * (float) std::cos (kPi * age / a);
            if (age < a + s)  return 1.0f;
            return 0.5f + 0.5f * (float) std::cos (kPi * (age - a - s) / r);
        }
        void advance() noexcept
        {
            if (releasing) { if (++relAge >= relLen) active = false; return; }
            if (++age >= a + s + r) active = false;
        }
    };

    int grainLength() const noexcept
    {
        const double dev = std::abs (ratio - 1.0);
        double g = (double) maxGrain;
        if (dev > 1.0e-6)
            g = std::min (g, 1.5 * latency / dev);
        return std::max (2 * xfadeLen + 2, (int) g);
    }

    void changePitch (float semis) noexcept
    {
        currentSemis = semis;
        ratio = std::pow (2.0, semis / 12.0);
        for (auto& g : grains)
        {
            if (! g.active || g.releasing) continue;
            g.relFrom = g.amplitude();
            g.releasing = true;
            g.relAge = 0;
            g.relLen = xfadeLen;
        }
        spawn (true);
    }

    /** Mono, linearly interpolated read used by the alignment search. */
    float monoAt (double pos) const noexcept
    {
        const auto i = (int64_t) std::floor (pos);
        const float f = (float) (pos - (double) i);
        const float a = 0.5f * (ring.rawL (i) + ring.rawR (i));
        const float b = 0.5f * (ring.rawL (i + 1) + ring.rawR (i + 1));
        return a + (b - a) * f;
    }

    /** WSOLA-style alignment: shift the new grain's start (within +-alignRange)
        so it continues the waveform of the grain it replaces in phase. Without
        this, every grain hop adds a phase jump that biases the perceived pitch. */
    double alignedStart (double basePos, double rate, const Grain* ref) const noexcept
    {
        if (ref == nullptr || std::abs (rate - 1.0) < 1.0e-6)
            return basePos;

        const double refDelay = (double) t - ref->pos;
        const int stride = decimStep;
        int count = alignLen;
        const double maxSpan = (refDelay - 8.0) / std::max (1.0, ref->rate);
        count = std::min (count, (int) (maxSpan / stride));
        if (count < 16)
            return basePos;

        float refBuf[alignLen];
        double refEnergy = 0.0;
        for (int j = 0; j < count; ++j)
        {
            refBuf[j] = monoAt (ref->pos + ref->rate * (double) (j * stride));
            refEnergy += (double) refBuf[j] * refBuf[j];
        }
        if (refEnergy < 1.0e-9)
            return basePos;

        double bestScore = -1.0e30, bestOffset = 0.0;
        for (int d = -alignRange; d <= alignRange; d += decimStep)
        {
            const double start = basePos + d;
            double corr = 0.0, energy = 1.0e-12;
            for (int j = 0; j < count; ++j)
            {
                const float y = monoAt (start + rate * (double) (j * stride));
                corr += (double) refBuf[j] * y;
                energy += (double) y * y;
            }
            const double score = corr / std::sqrt (energy) * (1.0 - 0.15 * std::abs (d) / alignRange);
            if (score > bestScore) { bestScore = score; bestOffset = d; }
        }
        return basePos + bestOffset;
    }

    void spawn (bool forced) noexcept
    {
        const int G = grainLength();
        const int half = G / 2;
        Grain ng;
        ng.active = true;
        ng.rate = ratio;
        if (forced)
        {
            ng.a = xfadeLen;
            ng.s = std::max (0, half - xfadeLen);
            ng.r = half;
        }
        else
        {
            ng.a = half; ng.s = 0; ng.r = half;
        }
        const int total = ng.a + ng.s + ng.r;
        const double d0 = latency + (ratio - 1.0) * total * 0.5;

        const Grain* ref = (lastGrain >= 0 && grains[(size_t) lastGrain].active) ? &grains[(size_t) lastGrain] : nullptr;
        ng.pos = alignedStart ((double) t - d0, ratio, ref);
        spawnTimer = ng.a + ng.s;

        // Use a free slot, otherwise steal the quietest grain.
        int slot = -1;
        float quietest = 2.0f;
        for (int k = 0; k < (int) grains.size(); ++k)
        {
            if (! grains[(size_t) k].active) { slot = k; break; }
            const float a = grains[(size_t) k].amplitude();
            if (a < quietest) { quietest = a; slot = k; }
        }
        grains[(size_t) slot] = ng;
        lastGrain = slot;
    }

    struct Pending { int64_t time = 0; float semis = 0.0f; };

    double sr = 44100.0;
    int latency = 2205, xfadeLen = 256, maxGrain = 3000;
    StereoRing ring;
    int64_t t = 0;
    std::array<Grain, 16> grains {};
    std::array<Pending, 128> queue {};
    int qHead = 0, qTail = 0;
    float currentSemis = 0.0f;
    double ratio = 1.0;
    int spawnTimer = 0;
    int lastGrain = -1;
    int decimStep = 1, alignRange = 384;
    static constexpr int alignLen = 192;
};
} // namespace beton::dsp
