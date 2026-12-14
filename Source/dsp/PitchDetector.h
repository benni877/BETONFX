#pragma once

#include "Common.h"
#include <array>

namespace beton::dsp
{
/**
    Small YIN pitch detector used by the "Detect" snap mode: the source slice of a
    step is analysed, so (detected note + step offset) can be snapped to the key.
    Works on a decimated signal (~24 kHz) to keep the cost per step low.
    Fixed-size buffers: no allocation.
*/
class PitchDetector
{
public:
    static constexpr int maxAnalysis = 1024;    // decimated samples
    static constexpr int maxTauLimit = 512;     // -> lowest pitch ~ 47 Hz at 24 kHz

    /** analysis / tau sizes in decimated samples: the defaults give a robust 64 ms window,
        smaller values give a fast tracker. */
    void prepare (double sampleRate, int analysis = maxAnalysis, int tau = maxTauLimit)
    {
        sr = sampleRate;
        decim = std::max (1, (int) std::lround (sampleRate / 24000.0));
        analysisSize = std::clamp (analysis, 64, maxAnalysis);
        maxTau = std::clamp (tau, 32, maxTauLimit);
    }

    /** Number of raw input samples that detect() wants. */
    int rawSamplesNeeded() const noexcept { return (analysisSize + maxTau) * decim; }

    /** YIN aperiodicity of the last detection (0 = perfectly periodic). */
    float getLastAperiodicity() const noexcept { return lastAperiodicity; }

    /** Returns a fractional MIDI note, or -1 if the signal is unvoiced / too quiet. */
    float detect (const float* raw) noexcept
    {
        const int total = analysisSize + maxTau;
        double energy = 0.0;
        for (int i = 0; i < total; ++i)
        {
            float acc = 0.0f;
            for (int k = 0; k < decim; ++k)
                acc += raw[i * decim + k];
            x[(size_t) i] = acc / (float) decim;
            energy += (double) x[(size_t) i] * x[(size_t) i];
        }
        lastAperiodicity = 1.0f;
        if (energy / total < 1.0e-7)
            return -1.0f;

        const double rate = sr / decim;
        const int minTau = std::max (2, (int) (rate / 1500.0));

        // Difference function + cumulative mean normalisation
        d[0] = 1.0f;
        double running = 0.0;
        for (int tau = 1; tau < maxTau; ++tau)
        {
            double sum = 0.0;
            for (int j = 0; j < analysisSize; ++j)
            {
                const float diff = x[(size_t) j] - x[(size_t) (j + tau)];
                sum += (double) diff * diff;
            }
            running += sum;
            d[(size_t) tau] = running > 0.0 ? (float) (sum * tau / running) : 1.0f;
        }

        int best = -1;
        for (int tau = minTau; tau < maxTau - 1; ++tau)
        {
            if (d[(size_t) tau] < 0.15f)
            {
                while (tau + 1 < maxTau - 1 && d[(size_t) tau + 1] < d[(size_t) tau])
                    ++tau;
                best = tau;
                break;
            }
        }
        if (best < 0)
            return -1.0f;

        // Parabolic interpolation
        const float a = d[(size_t) best - 1], b = d[(size_t) best], c = d[(size_t) best + 1];
        lastAperiodicity = b;
        const float denom = a - 2.0f * b + c;
        const float shift = std::abs (denom) > 1.0e-9f ? 0.5f * (a - c) / denom : 0.0f;
        const double period = best + std::clamp (shift, -1.0f, 1.0f);
        const double freq = rate / period;
        if (freq < 40.0 || freq > 2000.0)
            return -1.0f;
        return (float) (69.0 + 12.0 * std::log2 (freq / 440.0));
    }

private:
    double sr = 44100.0;
    int decim = 2, analysisSize = maxAnalysis, maxTau = maxTauLimit;
    float lastAperiodicity = 1.0f;
    std::array<float, maxAnalysis + maxTauLimit> x {};
    std::array<float, maxTauLimit> d {};
};
} // namespace beton::dsp
