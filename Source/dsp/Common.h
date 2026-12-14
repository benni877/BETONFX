#pragma once

#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>

namespace beton::dsp
{
constexpr double kPi = 3.14159265358979323846;

/** xorshift64* - tiny, allocation free, deterministic. */
struct Rng
{
    uint64_t s = 0x9E3779B97F4A7C15ull;

    void seed (uint64_t x) noexcept { s = x != 0 ? x : 0x2545F4914F6CDD1Dull; }

    uint32_t next() noexcept
    {
        s ^= s >> 12; s ^= s << 25; s ^= s >> 27;
        return (uint32_t) ((s * 0x2545F4914F6CDD1Dull) >> 32);
    }
    float uni() noexcept { return (float) (next() >> 8) * (1.0f / 16777216.0f); } // [0, 1)
    float bi() noexcept  { return uni() * 2.0f - 1.0f; }                           // [-1, 1)
    int   range (int n) noexcept { return n > 0 ? (int) (next() % (uint32_t) n) : 0; }
};

inline int nextPow2 (int v) noexcept
{
    int p = 1;
    while (p < v) p <<= 1;
    return p;
}

/** 4-point, 3rd-order Hermite interpolation. */
inline float hermite (float xm1, float x0, float x1, float x2, float t) noexcept
{
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * t + c2) * t + c1) * t + x0;
}

/** Power-of-two stereo ring buffer addressed by an absolute, ever-increasing
    sample counter. All memory is allocated in prepare(). */
class StereoRing
{
public:
    void prepare (int minSize)
    {
        size = nextPow2 (std::max (minSize, 16));
        mask = size - 1;
        l.assign ((size_t) size, 0.0f);
        r.assign ((size_t) size, 0.0f);
    }
    void clear() noexcept
    {
        std::fill (l.begin(), l.end(), 0.0f);
        std::fill (r.begin(), r.end(), 0.0f);
    }
    int capacity() const noexcept { return size; }

    void write (int64_t index, float a, float b) noexcept
    {
        const auto i = (size_t) (index & mask);
        l[i] = a; r[i] = b;
    }

    float rawL (int64_t index) const noexcept { return l[(size_t) (index & mask)]; }
    float rawR (int64_t index) const noexcept { return r[(size_t) (index & mask)]; }

    /** Interpolated read. Samples newer than 'newest' are never touched
        (they would be stale data from one buffer cycle ago). */
    void read (double pos, int64_t newest, float& outL, float& outR) const noexcept
    {
        auto i = (int64_t) std::floor (pos);
        float t = (float) (pos - (double) i);
        if (t < 1.0e-6f) t = 0.0f;
        if (t > 1.0f - 1.0e-6f) { t = 0.0f; ++i; }

        if (i >= newest)
        {
            outL = rawL (newest); outR = rawR (newest);
            return;
        }
        const int64_t i2 = std::min (i + 2, newest);
        const auto a = (size_t) ((i - 1) & mask), b = (size_t) (i & mask),
                   c = (size_t) ((i + 1) & mask), d = (size_t) (i2 & mask);
        outL = hermite (l[a], l[b], l[c], l[d], t);
        outR = hermite (r[a], r[b], r[c], r[d], t);
    }

private:
    std::vector<float> l, r;
    int size = 0;
    int64_t mask = 0;
};

/** Linear ramp toward a target, used for click-free gains and module bypasses. */
struct Ramp
{
    float value = 0.0f, target = 0.0f, step = 0.001f;

    void setTime (double sampleRate, double seconds) noexcept { step = (float) (1.0 / std::max (1.0, sampleRate * seconds)); }
    void snap (float v) noexcept { value = target = v; }
    float next() noexcept
    {
        if (value < target)      value = std::min (target, value + step);
        else if (value > target) value = std::max (target, value - step);
        return value;
    }
    bool settled() const noexcept { return std::abs (value - target) < 1.0e-9f; }
};

/** One-pole exponential smoother (for continuous parameters). */
struct Smooth
{
    float value = 0.0f, target = 0.0f, coeff = 0.0f;

    void setTime (double sampleRate, double seconds) noexcept
    {
        coeff = (float) std::exp (-1.0 / std::max (1.0, sampleRate * seconds));
    }
    void snap (float v) noexcept { value = target = v; }
    float next() noexcept
    {
        value = target + (value - target) * coeff;
        return value;
    }
};

inline float sanitize (float x) noexcept
{
    return std::isfinite (x) ? std::clamp (x, -8.0f, 8.0f) : 0.0f;
}

/** x mod m in [0, m); values within 1e-9 (relative) below a multiple of m count as that multiple. */
inline double positiveModTolerant (double x, double m) noexcept
{
    const double r = x - m * std::floor (x / m + 1.0e-9);
    return std::clamp (r, 0.0, m);
}
} // namespace beton::dsp
