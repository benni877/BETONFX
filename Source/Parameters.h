#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace beton
{
/** Parameter indices. Every parameter has a fixed index so the audio thread can
    read a flat snapshot array instead of looking parameters up by string. */
namespace pid
{
    enum Global : int
    {
        masterBypass = 0, dryWet, outGain, rndAmount, rndTrigger,
        macro1, macro2, macro3, macro4,
        // MODULE 01 - slicer
        slcOn, slcBars, slcSteps, slcXfade,
        // MODULE 02 - pitch
        pitOn, pitKey, pitScale, pitMode,
        // MODULE 03 - time
        timOn, timHalf, timStretch, timLock, timStop, timStopDur,
        // MODULE 04 - granular
        grnOn, grnSize, grnDensity, grnPosJit, grnPitJit, grnSpread, grnMix, grnQuant,
        // MODULE 05 - space
        spcOn, revSize, revDecay, revDamp, revFreeze, revMix, dlyTime, dlyFb, dlyPP, dlyMix,
        numGlobal
    };

    enum StepField : int { fSlice = 0, fRev, fRep, fMute, fPitch, fStop, numStepFields };

    constexpr int maxSteps  = 32;
    constexpr int numParams = numGlobal + maxSteps * numStepFields;

    constexpr int step (int s, int field) noexcept { return numGlobal + s * numStepFields + field; }
    constexpr bool isStepParam (int index) noexcept { return index >= numGlobal && index < numParams; }
    constexpr int stepOf (int index) noexcept  { return (index - numGlobal) / numStepFields; }
    constexpr int fieldOf (int index) noexcept { return (index - numGlobal) % numStepFields; }

    juce::String id (int index);
    juce::String name (int index);
    int indexOf (const juce::String& paramId);   // -1 if unknown
}

namespace choices
{
    const juce::StringArray& bars();      // 1, 2, 4
    const juce::StringArray& steps();     // 8, 16, 32
    const juce::StringArray& repeat();    // 1x, 2x, 4x
    const juce::StringArray& keys();      // C .. B
    const juce::StringArray& scales();
    const juce::StringArray& snapModes(); // interval / detect
    const juce::StringArray& delayTimes();

    int barsValue (int index) noexcept;
    int stepsValue (int index) noexcept;
    int repeatValue (int index) noexcept;
    double delayBeats (int index) noexcept;
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** A per-block copy of all parameter values (after macro modulation),
    in "real" units: floats as shown, ints/choices as numbers, bools as 0/1. */
struct ParamSnapshot
{
    std::array<float, pid::numParams> v {};

    float f (int i) const noexcept  { return v[(size_t) i]; }
    bool  b (int i) const noexcept  { return v[(size_t) i] > 0.5f; }
    int   n (int i) const noexcept  { return (int) std::lround (v[(size_t) i]); }
};
} // namespace beton
