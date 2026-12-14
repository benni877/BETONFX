#include "Parameters.h"

namespace beton
{
namespace
{
    struct GlobalInfo { const char* id; const char* name; };

    // Order MUST match pid::Global.
    constexpr GlobalInfo globalInfo[] =
    {
        { "master_bypass", "Bypass" },
        { "dry_wet",       "Dry/Wet" },
        { "out_gain",      "Output Gain" },
        { "rnd_amount",    "Randomize Amount" },
        { "rnd_trigger",   "Randomize Trigger" },
        { "macro1",        "Macro 1" },
        { "macro2",        "Macro 2" },
        { "macro3",        "Macro 3" },
        { "macro4",        "Macro 4" },
        { "slc_on",        "Slicer On" },
        { "slc_bars",      "Slicer Bars" },
        { "slc_steps",     "Slicer Steps" },
        { "slc_xfade",     "Slicer Crossfade" },
        { "pit_on",        "Pitch On" },
        { "pit_key",       "Pitch Key" },
        { "pit_scale",     "Pitch Scale" },
        { "pit_mode",      "Pitch Snap Mode" },
        { "tim_on",        "Time On" },
        { "tim_half",      "Time Half-Time" },
        { "tim_stretch",   "Time Stretch" },
        { "tim_lock",      "Time Pitch Lock" },
        { "tim_stop",      "Time Tape Stop" },
        { "tim_stopdur",   "Time Tape Stop Duration" },
        { "grn_on",        "Grain On" },
        { "grn_size",      "Grain Size" },
        { "grn_density",   "Grain Density" },
        { "grn_posjit",    "Grain Position Jitter" },
        { "grn_pitjit",    "Grain Pitch Jitter" },
        { "grn_spread",    "Grain Stereo Spread" },
        { "grn_mix",       "Grain Mix" },
        { "grn_quant",     "Grain Scale Quantize" },
        { "spc_on",        "Space On" },
        { "rev_size",      "Reverb Size" },
        { "rev_decay",     "Reverb Decay" },
        { "rev_damp",      "Reverb Damping" },
        { "rev_freeze",    "Reverb Freeze" },
        { "rev_mix",       "Reverb Mix" },
        { "dly_time",      "Delay Time" },
        { "dly_fb",        "Delay Feedback" },
        { "dly_pp",        "Delay Ping-Pong" },
        { "dly_mix",       "Delay Mix" },
    };
    static_assert (sizeof (globalInfo) / sizeof (globalInfo[0]) == pid::numGlobal, "parameter table mismatch");

    constexpr const char* stepFieldIds[]   = { "slice", "rev", "rep", "mute", "pitch", "stop" };
    constexpr const char* stepFieldNames[] = { "Slice", "Reverse", "Repeat", "Mute", "Pitch", "Tape Stop" };

    juce::String stepPrefix (int s) { return "s" + juce::String (s + 1).paddedLeft ('0', 2) + "_"; }

    juce::String percentText (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; }
    juce::String msText (float v, int)      { return v < 100.0f ? juce::String (v, 1) + " ms" : juce::String (juce::roundToInt (v)) + " ms"; }
}

namespace pid
{
    juce::String id (int index)
    {
        if (index >= 0 && index < numGlobal)
            return globalInfo[index].id;
        if (isStepParam (index))
            return stepPrefix (stepOf (index)) + stepFieldIds[fieldOf (index)];
        jassertfalse;
        return {};
    }

    juce::String name (int index)
    {
        if (index >= 0 && index < numGlobal)
            return globalInfo[index].name;
        if (isStepParam (index))
            return "Step " + juce::String (stepOf (index) + 1) + " " + stepFieldNames[fieldOf (index)];
        return {};
    }

    int indexOf (const juce::String& paramId)
    {
        for (int i = 0; i < numGlobal; ++i)
            if (paramId == globalInfo[i].id)
                return i;

        if (paramId.length() > 4 && paramId[0] == 's' && paramId[3] == '_')
        {
            const int s = paramId.substring (1, 3).getIntValue() - 1;
            const auto field = paramId.substring (4);
            for (int f = 0; f < numStepFields; ++f)
                if (field == stepFieldIds[f] && s >= 0 && s < maxSteps)
                    return step (s, f);
        }
        return -1;
    }
}

namespace choices
{
    const juce::StringArray& bars()      { static const juce::StringArray a { "1 Bar", "2 Bars", "4 Bars" }; return a; }
    const juce::StringArray& steps()     { static const juce::StringArray a { "8", "16", "32" }; return a; }
    const juce::StringArray& repeat()    { static const juce::StringArray a { "1x", "2x", "4x" }; return a; }
    const juce::StringArray& keys()      { static const juce::StringArray a { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; return a; }
    const juce::StringArray& scales()
    {
        static const juce::StringArray a { "Major", "Minor", "Dorian", "Phrygian", "Harmonic Minor",
                                           "Pentatonic Major", "Pentatonic Minor", "Chromatic" };
        return a;
    }
    const juce::StringArray& snapModes() { static const juce::StringArray a { "Interval", "Detect" }; return a; }
    const juce::StringArray& delayTimes()
    {
        static const juce::StringArray a { "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D",
                                           "1/4T", "1/4", "1/4D", "1/2", "1/2D", "1/1" };
        return a;
    }

    int barsValue (int i) noexcept   { static constexpr int v[] = { 1, 2, 4 };  return v[juce::jlimit (0, 2, i)]; }
    int stepsValue (int i) noexcept  { static constexpr int v[] = { 8, 16, 32 }; return v[juce::jlimit (0, 2, i)]; }
    int repeatValue (int i) noexcept { static constexpr int v[] = { 1, 2, 4 };  return v[juce::jlimit (0, 2, i)]; }
    double delayBeats (int i) noexcept
    {
        static constexpr double v[] = { 0.125, 1.0 / 6.0, 0.25, 0.375, 1.0 / 3.0, 0.5, 0.75,
                                        2.0 / 3.0, 1.0, 1.5, 2.0, 3.0, 4.0 };
        return v[juce::jlimit (0, 12, i)];
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> ps;
    ps.reserve ((size_t) pid::numParams);

    auto pidOf = [] (int i) { return ParameterID { pid::id (i), 1 }; };

    auto addFloat = [&] (int i, NormalisableRange<float> r, float def, const String& label,
                         std::function<String (float, int)> toText = nullptr)
    {
        auto attrs = AudioParameterFloatAttributes().withLabel (label);
        if (toText)
            attrs = attrs.withStringFromValueFunction (std::move (toText));
        ps.push_back (std::make_unique<AudioParameterFloat> (pidOf (i), pid::name (i), r, def, attrs));
    };
    auto addBool   = [&] (int i, bool def) { ps.push_back (std::make_unique<AudioParameterBool> (pidOf (i), pid::name (i), def)); };
    auto addChoice = [&] (int i, const StringArray& c, int def) { ps.push_back (std::make_unique<AudioParameterChoice> (pidOf (i), pid::name (i), c, def)); };
    auto addInt    = [&] (int i, int lo, int hi, int def) { ps.push_back (std::make_unique<AudioParameterInt> (pidOf (i), pid::name (i), lo, hi, def)); };

    auto msRange = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    };

    // Global
    addBool  (pid::masterBypass, false);
    addFloat (pid::dryWet, { 0.0f, 100.0f, 0.1f }, 100.0f, "%", percentText);
    addFloat (pid::outGain, { -24.0f, 12.0f, 0.01f }, 0.0f, "dB",
              [] (float v, int) { return String (v, 1) + " dB"; });
    addFloat (pid::rndAmount, { 0.0f, 100.0f, 0.1f }, 50.0f, "%", percentText);
    addBool  (pid::rndTrigger, false);
    for (int m = 0; m < 4; ++m)
        addFloat (pid::macro1 + m, { 0.0f, 1.0f }, 0.0f, "",
                  [] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; });

    // MODULE 01 - slicer
    addBool   (pid::slcOn, true);
    addChoice (pid::slcBars, choices::bars(), 0);
    addChoice (pid::slcSteps, choices::steps(), 1);
    addFloat  (pid::slcXfade, { 1.0f, 5.0f, 0.01f }, 2.0f, "ms", msText);

    // MODULE 02 - pitch
    addBool   (pid::pitOn, true);
    addChoice (pid::pitKey, choices::keys(), 0);
    addChoice (pid::pitScale, choices::scales(), 1);
    addChoice (pid::pitMode, choices::snapModes(), 1);   // detect / KEY mode: results always land in the key

    // MODULE 03 - time
    addBool  (pid::timOn, true);
    addBool  (pid::timHalf, false);
    {
        NormalisableRange<float> r (0.5f, 2.0f, 0.001f);
        r.setSkewForCentre (1.0f);
        addFloat (pid::timStretch, r, 1.0f, "x", [] (float v, int) { return String (v, 2) + "x"; });
    }
    addBool  (pid::timLock, false);
    addBool  (pid::timStop, false);
    addFloat (pid::timStopDur, msRange (20.0f, 2000.0f, 400.0f), 500.0f, "ms", msText);

    // MODULE 04 - granular
    addBool  (pid::grnOn, true);
    addFloat (pid::grnSize, msRange (10.0f, 500.0f, 100.0f), 80.0f, "ms", msText);
    addFloat (pid::grnDensity, msRange (1.0f, 100.0f, 20.0f), 15.0f, "/s",
              [] (float v, int) { return String (v, 1) + " /s"; });
    addFloat (pid::grnPosJit, { 0.0f, 100.0f, 0.1f }, 20.0f, "%", percentText);
    addFloat (pid::grnPitJit, { 0.0f, 12.0f, 0.01f }, 0.0f, "st",
              [] (float v, int) { return String (v, 1) + " st"; });
    addFloat (pid::grnSpread, { 0.0f, 100.0f, 0.1f }, 50.0f, "%", percentText);
    addFloat (pid::grnMix, { 0.0f, 100.0f, 0.1f }, 0.0f, "%", percentText);
    addBool  (pid::grnQuant, true);

    // MODULE 05 - space
    addBool  (pid::spcOn, true);
    addFloat (pid::revSize, { 0.0f, 100.0f, 0.1f }, 50.0f, "%", percentText);
    addFloat (pid::revDecay, msRange (0.2f, 20.0f, 2.5f), 2.5f, "s",
              [] (float v, int) { return String (v, 2) + " s"; });
    addFloat (pid::revDamp, { 0.0f, 100.0f, 0.1f }, 40.0f, "%", percentText);
    addBool  (pid::revFreeze, false);
    addFloat (pid::revMix, { 0.0f, 100.0f, 0.1f }, 0.0f, "%", percentText);
    addChoice (pid::dlyTime, choices::delayTimes(), 6);
    addFloat (pid::dlyFb, { 0.0f, 95.0f, 0.1f }, 35.0f, "%", percentText);
    addBool  (pid::dlyPP, true);
    addFloat (pid::dlyMix, { 0.0f, 100.0f, 0.1f }, 0.0f, "%", percentText);

    // Steps
    for (int s = 0; s < pid::maxSteps; ++s)
    {
        addInt    (pid::step (s, pid::fSlice), 1, pid::maxSteps, s + 1);
        addBool   (pid::step (s, pid::fRev), false);
        addChoice (pid::step (s, pid::fRep), choices::repeat(), 0);
        addBool   (pid::step (s, pid::fMute), false);
        addInt    (pid::step (s, pid::fPitch), -24, 24, 0);
        addBool   (pid::step (s, pid::fStop), false);
    }

    jassert ((int) ps.size() == pid::numParams);
    return { ps.begin(), ps.end() };
}
} // namespace beton
