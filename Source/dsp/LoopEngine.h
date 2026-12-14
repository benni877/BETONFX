#pragma once

#include "Common.h"
#include <array>
#include <atomic>

namespace beton::dsp
{
/**
    MODULE 01 (buffer + slicer) and MODULE 03 (time) share one read head.

    A ring buffer continuously records the input. The playback position is derived
    from the host's musical position (PPQ): the last N bars are divided into
    8/16/32 slices, and each step of the pattern plays one of these slices
    (optionally reversed, ratcheted or muted).

    The time module changes how the read head moves through the recorded audio:
    half-time slows the step clock by 2, stretch changes the read speed, and the
    tape stop decelerates the head to standstill. Because all of this reads from the
    past, no lookahead is needed: with the identity pattern the engine is a
    zero-latency pass-through.
*/
class LoopEngine
{
public:
    struct StepSpec { int slice = 1; bool reverse = false; int repeat = 1; bool mute = false; bool stop = false; };

    struct Settings
    {
        bool  slicerOn = true, timeOn = true;
        int   bars = 1, steps = 16;
        float xfadeMs = 2.0f;
        bool  halfTime = false;
        float stretch = 1.0f;
        bool  tapeButton = false;
        float tapeMs = 500.0f;
        std::array<StepSpec, 32> step {};
    };

    struct Clock
    {
        double bpm = 120.0;
        double ppq = 0.0;          // musical position at the first sample of the chunk
        double beatsPerBar = 4.0;  // in quarter notes
    };

    /** Emitted whenever a new step (or a forced re-evaluation) starts. The processor
        uses it to schedule the step's pitch and (optionally) analyse the source. */
    struct StepEvent
    {
        int     offset = 0;      // sample index inside the chunk
        int     step = 0;
        int64_t time = 0;        // absolute engine sample index
        double  srcStart = 0.0;  // absolute position of the source slice
        double  srcExtent = 0.0; // samples of source that are read per repeat
        double  speed = 1.0;     // read speed of the time module (for pitch lock)
    };

    static constexpr int maxEvents = 64;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        ring.prepare ((int) (sampleRate * 40.0));
        stretchSmooth.setTime (sr, 0.05);
        reset();
    }

    void reset()
    {
        ring.clear();
        now = 0;
        main = {}; fade = {};
        fadeEnv = 0.0f;
        curKey = INT64_MIN;
        tape = {};
        prevButton = false;
        forceReset = true;
        stretchSmooth.snap (1.0f);
        displayStep.store (0);
    }

    int64_t sampleIndex() const noexcept { return now; }

    /** Copies a mono mix of the recording; samples newer than the write head read as 0. */
    void readMono (int64_t start, int n, float* dst) const noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const int64_t idx = start + i;
            const bool valid = idx < now && idx > now - ring.capacity() + 2 && idx >= 0;
            dst[i] = valid ? 0.5f * (ring.rawL (idx) + ring.rawR (idx)) : 0.0f;
        }
    }

    /** Processes one chunk. in* and out* may not alias. Returns the number of step events. */
    int process (const float* inL, const float* inR, float* outL, float* outR, int n,
                 const Clock& clock, const Settings& s, StepEvent* events)
    {
        int numEvents = 0;

        const double bpm   = std::clamp (clock.bpm, 20.0, 999.0);
        const double spb   = 60.0 / bpm * sr;                       // samples per beat
        const double clockRate = (s.timeOn && s.halfTime) ? 0.5 : 1.0;
        const int    steps = std::clamp (s.steps, 1, 32);
        const double loopBeats = std::max (0.25, (double) s.bars * clock.beatsPerBar);
        const double stepBeats = loopBeats / steps;
        const float  xstep = (float) (1.0 / std::max (1.0, s.xfadeMs * 0.001 * sr));

        if (s.slicerOn != lastSlicerOn || s.timeOn != lastTimeOn || s.bars != lastBars
            || steps != lastSteps || std::abs (clockRate - lastClockRate) > 1.0e-9)
        {
            forceReset = true;
            lastSlicerOn = s.slicerOn; lastTimeOn = s.timeOn; lastBars = s.bars;
            lastSteps = steps; lastClockRate = clockRate;
        }

        stretchSmooth.target = s.timeOn ? std::clamp (s.stretch, 0.5f, 2.0f) : 1.0f;

        if (! s.timeOn && tape.active)
        {
            tape = {};
            forceReset = true;
        }

        const bool buttonDown = s.timeOn && s.tapeButton;
        const double tapeStep = 1.0 / std::max (1.0, (double) s.tapeMs * 0.001 * sr);

        for (int i = 0; i < n; ++i)
        {
            ring.write (now, inL[i], inR[i]);

            const double ppq = clock.ppq + (double) i / spb;
            const double v = ppq * clockRate;
            // small epsilons keep exact grid positions (e.g. ppq 3.9999999999) on the right side
            const double loopIdx = std::floor (v / loopBeats + 1.0e-9);
            const double lp = std::max (0.0, v - loopIdx * loopBeats);
            const int k = std::clamp ((int) std::floor (lp / stepBeats + 1.0e-9), 0, steps - 1);
            const double p = std::max (0.0, lp - k * stepBeats) / clockRate * spb;   // real samples since step start
            const int64_t key = (int64_t) loopIdx * 64 + k;

            const double speedBase = clockRate / (double) stretchSmooth.next();

            // ---- tape stop button (edge triggered)
            if (buttonDown && ! prevButton && ! tape.active)
                startTape (false, tapeStep);
            if (! buttonDown && prevButton && tape.active && ! tape.fromStep)
            {
                tape = {};
                forceReset = true;
            }
            prevButton = buttonDown;

            // ---- step boundaries
            if (key != curKey || forceReset)
            {
                curKey = key;
                displayStep.store (k, std::memory_order_relaxed);

                const bool decelerating = tape.active && tape.speed > 0.0;
                const bool buttonHold   = tape.active && ! tape.fromStep;

                if (! (decelerating || buttonHold) || forceReset)
                {
                    if (tape.active && ! buttonHold)
                        tape = {};

                    if (! buttonHold)
                    {
                        beginStep (k, p, ppq, spb, loopBeats, stepBeats, clockRate, steps, speedBase, s, xstep);

                        if (numEvents < maxEvents)
                        {
                            auto& e = events[numEvents++];
                            e.offset = i; e.step = k; e.time = now;
                            e.srcStart = cur.src; e.srcExtent = cur.extent; e.speed = speedBase;
                        }

                        if (s.timeOn && s.slicerOn && s.step[(size_t) k].stop)
                            startTape (true, tapeStep);
                    }
                }
                forceReset = false;
            }

            // ---- ratchet sub-divisions
            if (! tape.active && cur.repeat > 1)
            {
                const int sub = std::min (cur.repeat - 1, (int) (p / cur.subLen));
                if (sub != cur.sub)
                {
                    cur.sub = sub;
                    const double q = p - sub * cur.subLen;
                    restartReader (cur.dir > 0 ? cur.src + q * speedBase
                                               : cur.src + cur.extent - q * speedBase,
                                   cur.dir, cur.mute, xstep);
                }
            }

            // ---- tape deceleration
            float tapeGain = 1.0f;
            double speed = speedBase;
            if (tape.active)
            {
                tape.speed = std::max (0.0, tape.speed - tape.rate);
                speed *= tape.speed;
                const float g = (float) std::min (1.0, tape.speed / 0.12);
                tapeGain = g * g * (3.0f - 2.0f * g);
            }

            // ---- read heads
            float l = 0.0f, r = 0.0f;
            {
                clampHead (main.pos);
                float a, b;
                ring.read (main.pos, now, a, b);
                if (main.amp < main.target)      main.amp = std::min (main.target, main.amp + xstep);
                else if (main.amp > main.target) main.amp = std::max (main.target, main.amp - xstep);
                const float g = main.amp * tapeGain;
                l = a * g; r = b * g;
                main.pos += main.dir * speed;
            }
            if (fadeEnv > 0.0f)
            {
                clampHead (fade.pos);
                float a, b;
                ring.read (fade.pos, now, a, b);
                fadeEnv = std::max (0.0f, fadeEnv - xstep);   // complementary to main.amp
                const float g = fade.amp * fadeEnv;
                l += a * g; r += b * g;
                fade.pos += fade.dir * fade.speed;
            }
            main.speed = speed;

            outL[i] = l;
            outR[i] = r;
            ++now;
        }
        displaySpeed.store ((float) (main.dir * main.speed * (main.target > 0.0f ? 1.0 : 0.0)), std::memory_order_relaxed);
        return numEvents;
    }

    std::atomic<int> displayStep { 0 };
    std::atomic<float> displaySpeed { 1.0f };   // signed read speed (reverse < 0), for the GUI reels
    bool tapeActive() const noexcept { return tape.active; }

private:
    struct Head { double pos = 0.0; double dir = 1.0; double speed = 1.0; float amp = 0.0f, target = 0.0f; };
    struct Current { double src = 0.0, extent = 0.0, subLen = 1.0; double dir = 1.0; int repeat = 1, sub = 0; bool mute = false; };
    struct Tape { bool active = false, fromStep = false; double speed = 1.0, rate = 0.0; };

    void clampHead (double& pos) const noexcept
    {
        const double newest = (double) now;
        const double oldest = (double) (now - ring.capacity() + 8);
        pos = std::clamp (pos, oldest, newest);
    }

    void startTape (bool fromStep, double rate)
    {
        tape.active = true;
        tape.fromStep = fromStep;
        tape.speed = 1.0;
        tape.rate = rate;
    }

    void restartReader (double pos, double dir, bool mute, float /*xstep*/)
    {
        fade = main;
        fadeEnv = main.amp > 0.0f ? 1.0f : 0.0f;
        fade.amp = 1.0f;
        fadeEnv *= main.amp;
        main.pos = pos;
        main.dir = dir;
        main.amp = 0.0f;
        main.target = mute ? 0.0f : 1.0f;
    }

    void beginStep (int k, double p, double ppq, double spb, double loopBeats, double stepBeats,
                    double clockRate, int steps, double speed, const Settings& s, float xstep)
    {
        StepSpec spec;
        if (s.slicerOn)
            spec = s.step[(size_t) k];
        else
            spec.slice = k + 1;

        const int srcSlice = ((std::max (1, spec.slice) - 1) % steps);
        const int repeat = s.slicerOn ? std::max (1, spec.repeat) : 1;
        const double dir = (s.slicerOn && spec.reverse) ? -1.0 : 1.0;

        const double T0 = (double) now - p;
        const double stepLen = stepBeats / clockRate * spb;  // real duration of this step
        const double subLen = stepLen / repeat;
        const double extent = subLen * speed;                // source samples per repeat
        const double sliceLen = stepBeats * spb;             // slices live on the real-time grid
        const double loopLen = loopBeats * spb;

        const double realPpqAtT0 = ppq - p / spb;
        const double realLoopStart = T0 - positiveModTolerant (realPpqAtT0, loopBeats) * spb;
        double src = realLoopStart + srcSlice * sliceLen;

        // The source must be fully recorded when it is read: otherwise take it
        // from the previous loop cycle.
        for (int tries = 0; tries < 4; ++tries)
        {
            const bool ok = dir > 0 ? (src <= T0 + 0.5 && src + extent <= T0 + subLen + 0.5)
                                    : (src + extent <= T0 + 0.5);
            if (ok) break;
            src -= loopLen;
        }

        // Too old for the ring buffer (very slow tempo + 4 bars), or not recorded yet
        // (right after the start): play the live input instead of silence.
        double dirUsed = dir;
        if ((double) now + stepLen - src > (double) ring.capacity() - 64.0 || src < 0.0)
        {
            src = T0;
            dirUsed = 1.0;
        }

        cur.src = src;
        cur.extent = extent;
        cur.subLen = std::max (1.0, subLen);
        cur.dir = dirUsed;
        cur.repeat = repeat;
        cur.mute = s.slicerOn && spec.mute;
        cur.sub = std::min (repeat - 1, (int) (p / cur.subLen));

        const double q = p - cur.sub * cur.subLen;
        restartReader (dirUsed > 0 ? src + q * speed : src + extent - q * speed, dirUsed, cur.mute, xstep);
    }

    double sr = 44100.0;
    StereoRing ring;
    int64_t now = 0;

    Head main, fade;
    float fadeEnv = 0.0f;
    Current cur;
    Tape tape;
    Smooth stretchSmooth;

    int64_t curKey = INT64_MIN;
    bool forceReset = true, prevButton = false;
    bool lastSlicerOn = true, lastTimeOn = true;
    int lastBars = 1, lastSteps = 16;
    double lastClockRate = 1.0;
};
} // namespace beton::dsp
