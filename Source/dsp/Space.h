#pragma once

#include "Common.h"
#include <array>

namespace beton::dsp
{
/** Tempo-synchronous stereo delay with feedback and ping-pong (MODULE 05, part 1). */
class SyncDelay
{
public:
    struct Params { double beats = 0.75; double bpm = 120.0; float feedback = 0.35f; bool pingPong = true; float mix = 0.0f; };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        ring.prepare ((int) (sampleRate * 10.0));
        delaySmooth.setTime (sr, 0.12);
        fb.setTime (sr, 0.03);
        mix.setTime (sr, 0.03);
        reset();
    }

    void reset()
    {
        ring.clear();
        t = 0;
        lpL = lpR = 0.0f;
        hpL = hpR = 0.0f;
        fbL = fbR = 0.0f;
        delaySmooth.snap (-1.0f);
        fb.snap (0.0f);
        mix.snap (0.0f);
    }

    void process (float* L, float* R, int n, const Params& p) noexcept
    {
        const double maxDelay = ring.capacity() - 8.0;
        const float target = (float) std::clamp (p.beats * 60.0 / std::clamp (p.bpm, 20.0, 999.0) * sr, 16.0, maxDelay);
        if (delaySmooth.value < 0.0f)
            delaySmooth.snap (target);
        delaySmooth.target = target;
        fb.target = std::clamp (p.feedback, 0.0f, 0.95f);
        mix.target = std::clamp (p.mix, 0.0f, 1.0f);

        const float lpCoeff = (float) std::exp (-2.0 * kPi * 7000.0 / sr);
        const float hpCoeff = (float) std::exp (-2.0 * kPi * 60.0 / sr);

        if (mix.value <= 0.0f && mix.target <= 0.0f)
        {
            // keep the line silent but advancing so re-enabling is clean
            for (int i = 0; i < n; ++i) { ring.write (t++, 0.0f, 0.0f); }
            fbL = fbR = 0.0f;
            return;
        }

        for (int i = 0; i < n; ++i)
        {
            const float d = delaySmooth.next();
            const float g = fb.next();
            const float m = mix.next();

            float yl, yr;
            ring.read ((double) t - d, t - 1, yl, yr);

            // tone + DC protection in the feedback path
            lpL = yl + (lpL - yl) * lpCoeff;  lpR = yr + (lpR - yr) * lpCoeff;
            hpL = lpL + (hpL - lpL) * hpCoeff; hpR = lpR + (hpR - lpR) * hpCoeff;
            fbL = std::tanh ((lpL - hpL) * g);
            fbR = std::tanh ((lpR - hpR) * g);

            const float inL = L[i], inR = R[i];
            if (p.pingPong)
                ring.write (t, 0.5f * (inL + inR) + fbR, fbL);
            else
                ring.write (t, inL + fbL, inR + fbR);

            L[i] = inL + yl * m;
            R[i] = inR + yr * m;
            ++t;
        }
    }

private:
    double sr = 44100.0;
    StereoRing ring;
    int64_t t = 0;
    float lpL = 0, lpR = 0, hpL = 0, hpR = 0, fbL = 0, fbR = 0;
    Smooth delaySmooth, fb, mix;
};

/**
    Algorithmic reverb (MODULE 05, part 2): input diffusion (4 allpasses per side)
    feeding an 8-line feedback delay network with a Hadamard matrix, per-line
    damping and slow delay modulation. Freeze = unity feedback, no damping, input muted.
*/
class FdnReverb
{
public:
    struct Params { float size = 0.5f, decay = 2.5f, damping = 0.4f; bool freeze = false; float mix = 0.0f; };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const double maxLenMs = 75.0 * 2.0 + 4.0;
        for (auto& line : lines)
            line.prepare ((int) (maxLenMs * 0.001 * sr) + 64);
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < 4; ++k)
            {
                const double ms = allpassMs[k] * (c == 0 ? 1.0 : 1.071);
                ap[c][k].len = std::max (1, (int) (ms * 0.001 * sr));
                ap[c][k].buf.assign ((size_t) ap[c][k].len, 0.0f);
            }
        sizeSmooth.setTime (sr, 0.25);
        mix.setTime (sr, 0.03);
        inGain.setTime (sr, 0.05);
        reset();
    }

    void reset()
    {
        for (auto& line : lines) line.clear();
        for (auto& c : ap) for (auto& a : c) { std::fill (a.buf.begin(), a.buf.end(), 0.0f); a.idx = 0; }
        damp.fill (0.0f);
        t = 0;
        lfo = 0.0;
        sizeSmooth.snap (0.5f);
        mix.snap (0.0f);
        inGain.snap (1.0f);
    }

    void process (float* L, float* R, int n, const Params& p) noexcept
    {
        sizeSmooth.target = 0.25f + 1.75f * std::clamp (p.size, 0.0f, 1.0f);
        mix.target = std::clamp (p.mix, 0.0f, 1.0f);
        inGain.target = p.freeze ? 0.0f : 1.0f;

        if (mix.value <= 0.0f && mix.target <= 0.0f)
        {
            // idle: let the tank ring out silently
            for (auto& line : lines) for (int i = 0; i < n; ++i) line.write (t + i, 0.0f, 0.0f);
            t += n;
            return;
        }

        const float sizeNow = sizeSmooth.value;
        const double decay = std::clamp ((double) p.decay, 0.1, 60.0);
        std::array<float, N> gains {};
        for (int k = 0; k < N; ++k)
        {
            const double len = lineMs[k] * sizeNow * 0.001 * sr;
            gains[(size_t) k] = p.freeze ? 1.0f : (float) std::pow (10.0, -3.0 * len / (decay * sr));
        }
        const float dampCoeff = p.freeze ? 0.0f : 0.05f + 0.9f * std::clamp (p.damping, 0.0f, 1.0f) * 0.9f;
        const double lfoInc = 2.0 * kPi * 0.31 / sr;
        const double modDepth = 0.0012 * sr;

        for (int i = 0; i < n; ++i)
        {
            const float size = sizeSmooth.next();
            const float m = mix.next();
            const float ig = inGain.next();
            lfo += lfoInc;
            if (lfo > 2.0 * kPi) lfo -= 2.0 * kPi;

            float xl = diffuse (0, L[i] * ig);
            float xr = diffuse (1, R[i] * ig);

            std::array<float, N> y {};
            for (int k = 0; k < N; ++k)
            {
                double d = lineMs[k] * size * 0.001 * sr;
                if (k < 4)
                    d += modDepth * std::sin (lfo + k * 1.7);
                float a, b;
                lines[(size_t) k].read ((double) t - d, t - 1, a, b);
                // one-pole damping in the loop
                damp[(size_t) k] = a + (damp[(size_t) k] - a) * dampCoeff;
                y[(size_t) k] = damp[(size_t) k] * gains[(size_t) k];
            }

            hadamard (y);

            for (int k = 0; k < N; ++k)
            {
                const float in = (k & 1) ? xr : xl;
                const float v = y[(size_t) k] + in * 0.5f;
                lines[(size_t) k].write (t, p.freeze ? v : std::clamp (v, -4.0f, 4.0f), 0.0f);
            }

            const float wl = (y[0] - y[2] + y[4] - y[6]) * 0.6f;
            const float wr = (y[1] - y[3] + y[5] - y[7]) * 0.6f;
            L[i] = L[i] + wl * m;
            R[i] = R[i] + wr * m;
            ++t;
        }
    }

private:
    static constexpr int N = 8;
    static constexpr double lineMs[N]   = { 29.7, 37.1, 41.1, 43.7, 53.3, 59.9, 67.7, 73.1 };
    static constexpr double allpassMs[4] = { 4.77, 3.59, 12.73, 9.31 };

    struct Allpass { std::vector<float> buf; int len = 1, idx = 0; };

    float diffuse (int c, float x) noexcept
    {
        for (auto& a : ap[c])
        {
            const float delayed = a.buf[(size_t) a.idx];
            const float v = x + delayed * 0.62f;
            a.buf[(size_t) a.idx] = v;
            x = delayed - v * 0.62f;
            if (++a.idx >= a.len) a.idx = 0;
        }
        return x;
    }

    static void hadamard (std::array<float, N>& v) noexcept
    {
        for (int h = 1; h < N; h <<= 1)
            for (int i = 0; i < N; i += h * 2)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = v[(size_t) j], b = v[(size_t) (j + h)];
                    v[(size_t) j] = a + b;
                    v[(size_t) (j + h)] = a - b;
                }
        const float s = 0.35355339f; // 1/sqrt(8)
        for (auto& x : v) x *= s;
    }

    double sr = 44100.0;
    std::array<StereoRing, N> lines;   // only the left lane is used (mono line)
    Allpass ap[2][4];
    std::array<float, N> damp {};
    int64_t t = 0;
    double lfo = 0.0;
    Smooth sizeSmooth, mix, inGain;
};
} // namespace beton::dsp
