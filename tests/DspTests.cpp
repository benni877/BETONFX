// Offline test runner for BETONFX.
// Feeds synthetic signals through the real processor with a simulated host
// playhead and checks timing, latency, slicing, pitch, scale snapping, presets,
// state round trips and real-time safety (no heap allocation in processBlock).

#include "PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include "dsp/Scale.h"
#include "dsp/PitchDetector.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <new>

//==============================================================================
// Allocation tracking: every operator new while 'trackAllocations' is set counts.
static std::atomic<bool> trackAllocations { false };
static std::atomic<int>  allocationCount { 0 };

void* operator new (std::size_t size)
{
    if (trackAllocations.load (std::memory_order_relaxed))
        allocationCount.fetch_add (1);
    if (void* p = std::malloc (size == 0 ? 1 : size))
        return p;
    throw std::bad_alloc();
}
void* operator new[] (std::size_t size) { return operator new (size); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

//==============================================================================
namespace
{
using namespace beton;

int failures = 0, checks = 0;

void check (bool ok, const char* what, double value = 0.0)
{
    ++checks;
    if (! ok) ++failures;
    std::printf ("  [%s] %s", ok ? " OK " : "FAIL", what);
    if (std::abs (value) > 0.0) std::printf ("  (%.6g)", value);
    std::printf ("\n");
}

struct TestPlayHead : juce::AudioPlayHead
{
    double bpm = 120.0, ppq = 0.0;
    bool playing = true;
    int num = 4, den = 4;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setPpqPosition (ppq);
        info.setIsPlaying (playing);
        info.setTimeSignature (TimeSignature { num, den });
        return info;
    }
};

struct Rig
{
    std::unique_ptr<BetonProcessor> proc;
    TestPlayHead head;
    double sr = 48000.0;
    int block = 512;

    explicit Rig (double sampleRate = 48000.0, int blockSize = 512) : sr (sampleRate), block (blockSize)
    {
        proc = std::make_unique<BetonProcessor>();
        proc->setPlayConfigDetails (2, 2, sr, block);
        proc->setPlayHead (&head);
        proc->prepareToPlay (sr, block);
    }

    void set (int index, float real) { proc->setParamValue (index, real); }

    /** Runs a whole signal through the plugin in host-sized blocks. */
    void run (std::vector<float>& L, std::vector<float>& R, int blockSize = -1, bool countAllocs = false)
    {
        const int bs = blockSize > 0 ? blockSize : block;
        juce::AudioBuffer<float> buf (2, bs);
        juce::MidiBuffer midi;
        for (size_t pos = 0; pos < L.size(); pos += (size_t) bs)
        {
            const int n = (int) std::min ((size_t) bs, L.size() - pos);
            buf.setSize (2, n, false, false, true);
            std::copy (L.begin() + (long) pos, L.begin() + (long) pos + n, buf.getWritePointer (0));
            std::copy (R.begin() + (long) pos, R.begin() + (long) pos + n, buf.getWritePointer (1));
            if (countAllocs) trackAllocations = true;
            proc->processBlock (buf, midi);
            trackAllocations = false;
            std::copy (buf.getReadPointer (0), buf.getReadPointer (0) + n, L.begin() + (long) pos);
            std::copy (buf.getReadPointer (1), buf.getReadPointer (1) + n, R.begin() + (long) pos);
            head.ppq += n / (60.0 / head.bpm * sr);
        }
    }

    /** Sets the plain "transparent" configuration: identity slicer, no effects. */
    void neutral()
    {
        proc->presets.loadFactory (0);
        set (pid::grnMix, 0.0f); set (pid::revMix, 0.0f); set (pid::dlyMix, 0.0f);
        set (pid::pitScale, 7.0f);   // chromatic: KEY mode passes every note untouched
    }
};

std::vector<float> sawRamp (size_t n, int period)
{
    std::vector<float> v (n);
    for (size_t i = 0; i < n; ++i) v[i] = (float) ((int) (i % (size_t) period)) / (float) period - 0.5f;
    return v;
}

std::vector<float> sine (size_t n, double freq, double sr, float amp = 0.5f)
{
    std::vector<float> v (n);
    for (size_t i = 0; i < n; ++i) v[i] = amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * freq * (double) i / sr);
    return v;
}

float detectAt (const std::vector<float>& x, size_t start, double sr)
{
    dsp::PitchDetector d;
    d.prepare (sr);
    std::vector<float> buf ((size_t) d.rawSamplesNeeded());
    std::copy (x.begin() + (long) start, x.begin() + (long) start + (long) buf.size(), buf.begin());
    return d.detect (buf.data());
}

bool allFinite (const std::vector<float>& v, float limit = 8.0f)
{
    for (auto x : v) if (! std::isfinite (x) || std::abs (x) > limit) return false;
    return true;
}

//==============================================================================
void testScales()
{
    std::printf ("Scale quantisation\n");
    using dsp::Scale;
    check (Scale::snapInterval (1, 1) == 0,  "minor: +1 snaps to 0");
    check (Scale::snapInterval (6, 0) == 5,  "major: +6 snaps to +5 (towards zero)");
    check (Scale::snapInterval (-1, 0) == -1, "major: -1 (leading tone) stays");
    check (Scale::snapInterval (4, 1) == 3,  "minor: +4 snaps to +3");
    check (Scale::snapInterval (13, 6) == 12, "penta minor: +13 snaps to +12");
    check (Scale::snapInterval (7, 7) == 7,  "chromatic: unchanged");
    check (Scale::snapNote (61.2f, 0, 0) == 60 || Scale::snapNote (61.2f, 0, 0) == 62, "C major: C#4 snaps to C or D");
    check (Scale::snapNote (69.4f, 9, 1) == 69, "A minor: A4+0.4 snaps to A4");
}

void testLatencyAndIdentity()
{
    std::printf ("Latency + transparent pass-through\n");
    Rig rig;
    rig.neutral();
    const int lat = rig.proc->getLatencySamples();
    check (lat == 2400, "latency reported to host = 50 ms @ 48 kHz", lat);

    auto L = sawRamp (96000 * 3, 7919), R = sawRamp (96000 * 3, 6007);
    const auto inL = L, inR = R;
    rig.run (L, R);

    double maxErr = 0.0;
    size_t where = 0;
    for (size_t i = 96000; i < L.size(); ++i)
    {
        const double e = std::max (std::abs (L[i] - inL[i - (size_t) lat]), std::abs (R[i] - inR[i - (size_t) lat]));
        if (e > maxErr) { maxErr = e; where = i; }
    }
    if (maxErr >= 1.0e-3)
        std::printf ("    max error at sample %d (%d into the step)\n", (int) where, (int) ((where - (size_t) lat) % 6000));
    check (maxErr < 1.0e-3, "identity pattern == input delayed by latency", maxErr);
}

void testSlicing()
{
    std::printf ("Slicer: slice selection, reverse, repeat, mute\n");
    Rig rig;  // 120 BPM, 48 kHz -> 1 bar = 96000 samples, 16 steps -> 6000 samples per step
    rig.neutral();
    const int lat = rig.proc->getLatencySamples();
    const size_t stepLen = 6000, loopLen = 96000;

    rig.set (pid::step (0, pid::fSlice), 4.0f);   // step 1 plays slice 4 (taken from the previous bar)
    rig.set (pid::step (5, pid::fRev), 1.0f);     // step 6 reversed (from the previous bar)
    rig.set (pid::step (8, pid::fRep), 2.0f);     // step 9 ratchet 4x
    rig.set (pid::step (10, pid::fMute), 1.0f);   // step 11 muted

    // the input is a slow ramp so every output value identifies its source position
    std::vector<float> L (loopLen * 4), R;
    for (size_t i = 0; i < L.size(); ++i) L[i] = (float) i / (float) L.size();
    R = L;
    const auto in = L;
    rig.run (L, R);

    auto outAt = [&] (size_t t) { return L[t + (size_t) lat]; };
    const size_t bar = 2 * loopLen;   // inspect the third bar

    {
        const size_t t = bar + 0 * stepLen + 1000;
        const float expected = in[bar - loopLen + 3 * stepLen + 1000];
        check (std::abs (outAt (t) - expected) < 1.0e-4f, "step 1 -> slice 4 of the previous bar");
    }
    {
        const size_t t = bar + 5 * stepLen + 1000;
        const float expected = in[bar - loopLen + 5 * stepLen + (stepLen - 1000)];
        check (std::abs (outAt (t) - expected) < 2.0e-4f, "step 6 reversed");
    }
    {
        const size_t sub = stepLen / 4;
        const size_t t = bar + 8 * stepLen + 2 * sub + 300;
        const float expected = in[bar + 8 * stepLen + 300];
        check (std::abs (outAt (t) - expected) < 1.0e-4f, "step 9 ratchet 4x repeats the first quarter");
    }
    {
        float peak = 0.0f;
        for (size_t t = bar + 10 * stepLen + 400; t < bar + 11 * stepLen - 50; ++t)
            peak = std::max (peak, std::abs (outAt (t)));
        check (peak < 1.0e-4f, "step 11 muted", peak);
    }
    {
        // crossfades: largest sample-to-sample jump in a bar must stay small
        // (the ramp itself rises by ~2.6e-6 per sample)
        float maxJump = 0.0f;
        for (size_t t = bar + 10; t < bar + loopLen; ++t)
            maxJump = std::max (maxJump, std::abs (outAt (t) - outAt (t - 1)));
        check (maxJump < 0.02f, "slice boundaries are crossfaded (no hard jumps)", maxJump);
    }
}

void testPitch()
{
    std::printf ("Pitch module: granular shifting + scale snapping\n");
    Rig rig;
    rig.neutral();
    rig.set (pid::pitScale, 7.0f);  // chromatic
    for (int s = 0; s < 16; ++s) rig.set (pid::step (s, pid::fPitch), 7.0f);

    auto L = sine (96000 * 2, 220.0, rig.sr), R = L;
    rig.run (L, R);
    const float note = detectAt (L, 96000 + 20000, rig.sr);
    check (std::abs (note - 64.0f) < 0.3f, "A3 (MIDI 57) + 7 semitones -> E4 (MIDI 64)", note);

    // snapping: +1 semitone in A minor (interval mode) snaps to 0
    rig.set (pid::pitKey, 9.0f); rig.set (pid::pitScale, 1.0f); rig.set (pid::pitMode, 0.0f);
    for (int s = 0; s < 16; ++s) rig.set (pid::step (s, pid::fPitch), 1.0f);
    L = sine (96000 * 2, 220.0, rig.sr); R = L;
    rig.run (L, R);
    const float note2 = detectAt (L, 96000 + 20000, rig.sr);
    check (std::abs (note2 - 57.0f) < 0.3f, "interval mode: +1 in A minor snaps to unison", note2);

    // detect mode: input slightly out of tune A (+30 cents), offset +2 -> B (MIDI 59) exactly
    rig.set (pid::pitMode, 1.0f);
    for (int s = 0; s < 16; ++s) rig.set (pid::step (s, pid::fPitch), 2.0f);
    L = sine (96000 * 2, 220.0 * std::pow (2.0, 0.3 / 12.0), rig.sr); R = L;
    rig.run (L, R);
    const float note3 = detectAt (L, 96000 + 30000, rig.sr);
    check (std::abs (note3 - 59.3f) < 0.15f, "KEY mode: A (+30 cents) + 2 -> B, natural intonation kept", note3);

    // KEY mode with a real melody whose notes do NOT line up with the steps:
    // every sounding note must be in the key (A minor)
    {
        Rig r2;
        r2.neutral();
        r2.set (pid::pitKey, 9.0f); r2.set (pid::pitScale, 1.0f); r2.set (pid::pitMode, 1.0f);
        const int offsets[16] = { 0, 2, 4, 5, 7, -2, 3, 12, 0, -5, 2, 9, 5, 0, 7, -3 };
        for (int st = 0; st < 16; ++st) r2.set (pid::step (st, pid::fPitch), (float) offsets[st]);
        const int notes[] = { 69, 72, 76, 74, 72, 71, 69, 67, 64, 65, 67, 69 };   // A natural minor
        const size_t noteLen = 9000;   // 3/16 of a beat-ish: crosses step borders (6000 samples)
        std::vector<float> L2 (96000 * 4);
        double ph = 0.0;
        for (size_t i = 0; i < L2.size(); ++i)
        {
            const int nn = notes[(i / noteLen) % 12];
            ph += 440.0 * std::pow (2.0, (nn - 69) / 12.0) / r2.sr;
            L2[i] = 0.4f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * ph);
        }
        auto R2 = L2;
        r2.run (L2, R2);
        const bool inA[12] = { true, false, true, false, true, true, false, true, false, true, false, true };  // C..B for A minor
        int measured = 0, outside = 0;
        for (size_t pos = 96000 * 2; pos + 4000 < L2.size(); pos += 250)
        {
            // only windows that lie completely inside one note and one step
            // (a window across a border measures a blend of two correct notes)
            const long src = (long) pos - 2400, win = 3072, guard = 400;
            const long inNote = src % (long) noteLen, inStep = src % 6000;
            if (inNote < guard || inNote + win + guard > (long) noteLen || inStep < guard || inStep + win + guard > 6000)
                continue;
            const float m = detectAt (L2, pos, r2.sr);
            if (m < 0.0f) continue;
            ++measured;
            if (! inA[((int) std::lround (m) % 12 + 12) % 12])
            {
                ++outside;
                const long srcPos = (long) pos - 2400;
                if (std::getenv ("BETON_VERBOSE")) std::printf ("      outside: note %.2f at %ld  (into note %ld / %ld, into step %ld / 6000)\n", m, (long) pos,
                             srcPos % (long) noteLen, (long) noteLen, srcPos % 6000);
            }
        }
        char msg[160];
        std::snprintf (msg, sizeof (msg), "KEY mode, melody across step borders: %d measurements, all in A minor", measured);
        check (measured > 40 && outside == 0, msg, outside);
    }
}

void testTime()
{
    std::printf ("Time module: half-time, stretch lock, tape stop\n");
    {
        Rig rig;
        rig.neutral();
        rig.set (pid::timHalf, 1.0f);
        auto L = sine (96000 * 3, 440.0, rig.sr), R = L;
        rig.run (L, R);
        const float note = detectAt (L, 96000 * 2 + 10000, rig.sr);
        check (std::abs (note - 57.0f) < 0.3f, "half-time (tape style) drops one octave", note);
    }
    {
        Rig rig;
        rig.neutral();
        rig.set (pid::timHalf, 1.0f);
        rig.set (pid::timLock, 1.0f);
        auto L = sine (96000 * 3, 440.0, rig.sr), R = L;
        rig.run (L, R);
        const float note = detectAt (L, 96000 * 2 + 10000, rig.sr);
        check (std::abs (note - 69.0f) < 0.3f, "half-time + pitch lock keeps the pitch", note);
    }
    {
        Rig rig;
        rig.neutral();
        rig.set (pid::timStopDur, 200.0f);
        auto L = sine (96000, 440.0, rig.sr), R = L;
        rig.run (L, R);
        rig.set (pid::timStop, 1.0f);
        L = sine (48000, 440.0, rig.sr); R = L;
        rig.run (L, R);
        float peak = 0.0f;
        for (size_t i = 24000; i < L.size(); ++i) peak = std::max (peak, std::abs (L[i]));
        check (peak < 1.0e-3f, "tape stop button: silent after the stop duration", peak);
        rig.set (pid::timStop, 0.0f);
        L = sine (96000, 440.0, rig.sr); R = L;
        rig.run (L, R);
        float peak2 = 0.0f;
        for (size_t i = 48000; i < L.size(); ++i) peak2 = std::max (peak2, std::abs (L[i]));
        check (peak2 > 0.4f, "audio resumes after releasing the button", peak2);
    }
}

void testRealtimeSafety()
{
    std::printf ("Real-time safety + stability\n");
    Rig rig;
    juce::Random rnd (1234);

    for (int round = 0; round < 6; ++round)
    {
        rig.proc->presets.loadFactory (round % rig.proc->presets.numFactory());
        rig.set (pid::grnMix, 50.0f); rig.set (pid::revMix, 40.0f); rig.set (pid::dlyMix, 40.0f);
        rig.set (pid::revFreeze, round == 3 ? 1.0f : 0.0f);
        rig.set (pid::pitMode, (float) (round & 1));
        rig.set (pid::grnPitJit, 12.0f);
        rig.set (pid::timStretch, round % 2 ? 0.5f : 2.0f);
        rig.set (pid::timHalf, round % 3 == 0 ? 1.0f : 0.0f);
        rig.set (pid::slcSteps, (float) (round % 3));
        rig.set (pid::slcBars, (float) ((round + 1) % 3));
        rig.set (pid::step (3, pid::fStop), 1.0f);
        rig.proc->macros.setSlot (0, 0, pid::step (2, pid::fPitch), 1.0f);
        rig.set (pid::macro1, 0.7f);

        std::vector<float> L (48000 * 2), R (48000 * 2);
        for (size_t i = 0; i < L.size(); ++i) { L[i] = rnd.nextFloat() * 2 - 1; R[i] = std::sin ((float) i * 0.05f) * 0.8f; }

        allocationCount = 0;
        const int bs = 1 + rnd.nextInt (2047);   // odd block sizes, bigger than the internal chunk
        rig.run (L, R, bs, true);
        char msg[160];
        std::snprintf (msg, sizeof (msg), "round %d (block %d): no heap allocation inside processBlock", round, bs);
        check (allocationCount.load() == 0, msg, allocationCount.load());
        std::snprintf (msg, sizeof (msg), "round %d: output finite and bounded", round);
        check (allFinite (L) && allFinite (R), msg);
    }

    // tempo / transport jumps, stopped transport (internal clock)
    rig.head.playing = false;
    std::vector<float> L (48000), R (48000, 0.1f);
    for (auto& x : L) x = rnd.nextFloat() - 0.5f;
    rig.run (L, R, 256, true);
    check (allocationCount.load() == 0 && allFinite (L), "stopped transport: pass-through, no allocation");
    rig.head.playing = true; rig.head.ppq = 1000.37; rig.head.bpm = 173.0;
    rig.run (L, R, 333, true);
    check (allocationCount.load() == 0 && allFinite (L), "transport jump + tempo change");
}

void testStateAndPresets()
{
    std::printf ("State + presets + randomize\n");
    Rig rig;
    check (rig.proc->presets.numFactory() == 121, "Init + 6 categories x 20 factory presets", rig.proc->presets.numFactory());
    {
        auto cats = PresetManager::categories();
        bool ok = cats.size() == 6;
        for (int c = 0; c < cats.size(); ++c)
        {
            int count = 0;
            for (int i = 0; i < rig.proc->presets.numFactory(); ++i)
                if (rig.proc->presets.factoryCategory (i) == cats[c]) ++count;
            ok = ok && count == 20;
        }
        check (ok, "each of the 6 categories holds 20 presets");
    }
    {
        // every preset: finite, audible, bounded output; key + scale stay untouched
        rig.set (pid::pitKey, 9.0f); rig.set (pid::pitScale, 2.0f);
        bool allOk = true, keyKept = true;
        juce::String bad;
        juce::StringArray signatures;
        for (int i = 0; i < rig.proc->presets.numFactory(); ++i)
        {
            rig.proc->selectFactoryPreset (i);
            if (std::abs (rig.proc->param (pid::pitKey)->convertFrom0to1 (rig.proc->param (pid::pitKey)->getValue()) - 9.0f) > 0.01f
                || std::abs (rig.proc->param (pid::pitScale)->convertFrom0to1 (rig.proc->param (pid::pitScale)->getValue()) - 2.0f) > 0.01f)
                keyKept = false;
            juce::String sig;
            for (int k = 0; k < pid::numParams; ++k) sig << juce::String (rig.proc->param (k)->getValue(), 3) << ",";
            signatures.add (sig);
            auto L = sine (96000, 330.0, rig.sr, 0.3f), R = L;
            rig.run (L, R);
            double e = 0.0;
            for (size_t k = 48000; k < L.size(); ++k) e += (double) L[k] * L[k] + (double) R[k] * R[k];
            const double rms = std::sqrt (e / 96000.0);
            if (! allFinite (L, 4.0f) || ! allFinite (R, 4.0f) || rms < 0.01)
            {
                allOk = false;
                bad << rig.proc->presets.factoryProgramName (i) << " (rms " << rms << ") ";
            }
        }
        if (! allOk) std::printf ("    problems: %s\n", bad.toRawUTF8());
        check (allOk, "all factory presets give finite, audible, bounded output");
        check (keyKept, "loading factory presets keeps the user's key and scale");
        const int total = signatures.size();
        signatures.removeDuplicates (false);
        check (signatures.size() == total, "all factory presets are different", signatures.size());
    }

    rig.proc->presets.loadFactory (8);
    rig.proc->macros.setSlot (2, 3, pid::revDecay, -0.4f);
    rig.set (pid::step (31, pid::fPitch), -7.0f);
    juce::MemoryBlock state;
    rig.proc->getStateInformation (state);

    Rig other;
    other.proc->setStateInformation (state.getData(), (int) state.getSize());
    bool same = true;
    for (int i = 0; i < pid::numParams; ++i)
        if (std::abs (rig.proc->param (i)->getValue() - other.proc->param (i)->getValue()) > 1.0e-6f)
            same = false;
    check (same, "all parameters survive a state round trip");
    check (other.proc->macros.getTarget (2, 3) == pid::revDecay
           && std::abs (other.proc->macros.getDepth (2, 3) + 0.4f) < 1.0e-6f, "macro assignments survive a state round trip");

    // user preset file round trip
    const auto name = juce::String ("zz_test_preset_") + juce::String (juce::Random::getSystemRandom().nextInt (100000));
    check (rig.proc->presets.saveUser (name), "user preset saved");
    auto file = rig.proc->presets.userFolder().getChildFile (name + PresetManager::fileExtension);
    other.proc->presets.loadFactory (0);
    check (other.proc->presets.loadUser (file), "user preset loaded");
    check (std::abs (other.proc->param (pid::step (31, pid::fPitch))->getValue()
                     - rig.proc->param (pid::step (31, pid::fPitch))->getValue()) < 1.0e-6f, "user preset restores values");
    rig.proc->presets.deleteUser (file);

    // randomize stays in key
    rig.set (pid::pitScale, 6.0f); // minor pentatonic
    rig.set (pid::rndAmount, 100.0f);
    rig.proc->randomize();
    bool inKey = true, changed = false;
    for (int s = 0; s < 32; ++s)
    {
        const int semis = (int) std::lround (rig.proc->param (pid::step (s, pid::fPitch))->convertFrom0to1 (
                                                 rig.proc->param (pid::step (s, pid::fPitch))->getValue()));
        if (! dsp::Scale::contains (6, semis)) inKey = false;
        if (semis != 0) changed = true;
    }
    check (inKey, "randomize: all pitches are in the selected scale");
    check (changed, "randomize at 100 %: pattern changed");
}

void testGenerator()
{
    std::printf ("Preset generator\n");
    Rig rig;
    auto& gen = rig.proc->generator;
    rig.set (pid::pitKey, 4.0f);
    rig.set (pid::pitScale, 3.0f);

    PresetGenerator::Values current {}, defaults {};
    for (int i = 0; i < pid::numParams; ++i)
    {
        auto* p = rig.proc->param (i);
        current[(size_t) i] = p->convertFrom0to1 (p->getValue());
        defaults[(size_t) i] = p->convertFrom0to1 (p->getDefaultValue());
    }

    int built = 0, ruleBreaks = 0, keyChanged = 0, stopsOnMutes = 0, mixTooHigh = 0, overBudget = 0;
    juce::StringArray sigs;
    std::array<int, PresetGenerator::numModules * PresetGenerator::blocksPerModule> used {};
    for (int ch = 0; ch < PresetGenerator::numCharacters; ++ch)
        for (int wi = 0; wi <= 4; ++wi)
            for (int k = 0; k < 58; ++k)
            {
                PresetGenerator::Settings st;
                st.character = ch;
                st.wildness = (float) wi / 4.0f;
                auto r = gen.build (current, defaults, st, (uint64_t) (ch * 100000 + wi * 1000 + k + 1));
                ++built;
                const auto& v = r.values;
                if (std::abs (v[(size_t) pid::pitKey] - 4.0f) > 0.01f || std::abs (v[(size_t) pid::pitScale] - 3.0f) > 0.01f) ++keyChanged;
                if (v[(size_t) pid::grnMix] + v[(size_t) pid::revMix] + v[(size_t) pid::dlyMix] > 110.5f) ++mixTooHigh;
                for (int s = 0; s < pid::maxSteps; ++s)
                    if (v[(size_t) pid::step (s, pid::fStop)] > 0.5f && v[(size_t) pid::step (s, pid::fMute)] > 0.5f) ++stopsOnMutes;
                int energy = 0;
                for (int m = 0; m < PresetGenerator::numModules; ++m)
                {
                    energy += PresetGenerator::blockEnergy (m, r.blocks[(size_t) m]);
                    used[(size_t) (m * PresetGenerator::blocksPerModule + r.blocks[(size_t) m])]++;
                }
                if (energy > 6 + juce::roundToInt (8.0f * st.wildness) + 2) ++overBudget;
                const auto tPitch = PresetGenerator::blockTags (PresetGenerator::mPitch, r.blocks[1]);
                const auto tSlicer = PresetGenerator::blockTags (PresetGenerator::mSlicer, r.blocks[0]);
                const auto tTime = PresetGenerator::blockTags (PresetGenerator::mTime, r.blocks[2]);
                if ((tTime & PresetGenerator::tHalf) && (tSlicer & PresetGenerator::tDense)) ++ruleBreaks;
                if (PresetGenerator::blockEnergy (1, r.blocks[1]) >= 4 && PresetGenerator::blockEnergy (0, r.blocks[0]) > 2) ++ruleBreaks;
                if ((tTime & PresetGenerator::tLow) && (tPitch & PresetGenerator::tLow)) ++ruleBreaks;
                juce::String sig;
                for (int i = 0; i < pid::numParams; ++i) sig << juce::String (v[(size_t) i], 2) << ",";
                sigs.add (sig);
            }
    char msg[200];
    std::snprintf (msg, sizeof (msg), "%d generated presets: key and scale never touched", built);
    check (keyChanged == 0, msg, keyChanged);
    check (ruleBreaks == 0, "compatibility rules hold (half-time vs dense, melody vs chaos, not twice as low)", ruleBreaks);
    check (overBudget == 0, "energy budget respected", overBudget);
    check (mixTooHigh == 0, "grain + reverb + delay mix stays <= 110 %", mixTooHigh);
    check (stopsOnMutes == 0, "tape stops never sit on muted steps", stopsOnMutes);
    const int total = sigs.size();
    sigs.removeDuplicates (false);
    check (sigs.size() >= total * 98 / 100, "generated presets are (almost) all different", sigs.size());
    int unused = 0;
    for (auto u : used) if (u == 0) ++unused;
    check (unused == 0, "every one of the 90 building blocks gets used", unused);

    // apply real results and listen to them
    bool audible = true;
    juce::String bad;
    for (int k = 0; k < 120; ++k)
    {
        gen.settings.character = k % PresetGenerator::numCharacters;
        gen.settings.wildness = (float) (k % 5) / 4.0f;
        gen.generate();
        auto L = sine (72000, 330.0, rig.sr, 0.3f), R = L;
        rig.run (L, R);
        double e = 0.0;
        float peak = 0.0f;
        for (size_t i = 24000; i < L.size(); ++i) { e += (double) L[i] * L[i]; peak = std::max (peak, std::abs (L[i])); }
        const double rms = std::sqrt (e / 48000.0);
        if (! allFinite (L, 4.0f) || ! allFinite (R, 4.0f) || rms < 0.01 || peak > 2.0f)
        {
            audible = false;
            bad << rig.proc->presets.getCurrentName() << " [" << gen.getRecipeText() << "] rms " << rms << " peak " << peak << "\n";
        }
    }
    if (! audible) std::printf ("    %s", bad.toRawUTF8());
    check (audible, "120 applied generator presets: audible, finite, peak < +6 dB");

    // locks keep a module untouched
    gen.settings.locks[PresetGenerator::mSpace] = true;
    rig.set (pid::revMix, 33.0f); rig.set (pid::dlyTime, 11.0f);
    gen.generate();
    const float rm = rig.proc->param (pid::revMix)->convertFrom0to1 (rig.proc->param (pid::revMix)->getValue());
    const float dt = rig.proc->param (pid::dlyTime)->convertFrom0to1 (rig.proc->param (pid::dlyTime)->getValue());
    check (std::abs (rm - 33.0f) < 0.2f && std::abs (dt - 11.0f) < 0.01f, "LOCK keeps a module's settings");
    gen.settings.locks[PresetGenerator::mSpace] = false;

    // history
    check (gen.getHistorySize() == 16, "history keeps the last 16 results", gen.getHistorySize());
    const auto name = rig.proc->presets.getCurrentName();
    gen.goBack();
    const auto prevName = rig.proc->presets.getCurrentName();
    gen.goForward();
    check (prevName != name && rig.proc->presets.getCurrentName() == name, "history back / forward restores presets");

    // manual block choice
    gen.applyBlock (PresetGenerator::mTime, 7);   // Half-Time
    check (rig.proc->param (pid::timHalf)->getValue() > 0.5f, "module preset applied from the nameplate menu");

    // state round trip of the generator settings
    gen.settings.character = PresetGenerator::cTexture; gen.settings.wildness = 0.8f; gen.settings.locks[PresetGenerator::mPitch] = true;
    juce::MemoryBlock state;
    rig.proc->getStateInformation (state);
    Rig other;
    other.proc->setStateInformation (state.getData(), (int) state.getSize());
    check (other.proc->generator.settings.character == PresetGenerator::cTexture
           && std::abs (other.proc->generator.settings.wildness - 0.8f) < 1.0e-4f
           && other.proc->generator.settings.locks[PresetGenerator::mPitch], "generator settings are saved with the project");
}

void testPause()
{
    std::printf ("Transport pause\n");
    Rig rig;
    rig.proc->selectFactoryPreset (1);                     // Slab Shuffle: reordered + reversed slices
    rig.set (pid::revMix, 0.0f); rig.set (pid::dlyMix, 0.0f); rig.set (pid::grnMix, 40.0f);
    auto L = sine (96000 * 2, 330.0, rig.sr, 0.4f), R = L;
    rig.run (L, R);

    // pause: the input goes silent - nothing may keep playing from the buffer
    rig.head.playing = false;
    std::vector<float> L2 (48000, 0.0f), R2 (48000, 0.0f);
    rig.run (L2, R2);
    float tail = 0.0f;
    for (size_t i = 4800 + 2400 + 6000; i < L2.size(); ++i)    // 100 ms + latency + grain release
        tail = std::max (tail, std::max (std::abs (L2[i]), std::abs (R2[i])));
    check (tail < 1.0e-3f, "after pause the slicer stops (no buffered material keeps playing)", tail);

    // stopped transport passes the input through (only delayed by the latency)
    rig.set (pid::grnMix, 0.0f);
    auto L3 = sawRamp (48000, 4001), R3 = L3;
    const auto in3 = L3;
    rig.run (L3, R3);
    double err = 0.0;
    for (size_t i = 12000; i < L3.size(); ++i)
        err = std::max (err, (double) std::abs (L3[i] - in3[i - 2400]));
    check (err < 1.0e-3, "stopped transport: input passes through unchanged", err);

    // play again: slicing resumes
    rig.head.playing = true;
    auto L4 = sine (96000, 330.0, rig.sr, 0.4f), R4 = L4;
    rig.run (L4, R4);
    check (allFinite (L4) && allFinite (R4), "playback resumes cleanly after pause");
}

/** Renders audible demos: a simple A-minor lead melody through several factory presets. */
void renderDemos (const juce::File& dir)
{
    dir.createDirectory();
    const double sr = 48000.0, bpm = 120.0;
    const int bars = 8;
    const size_t eighth = (size_t) (60.0 / bpm * sr / 2.0);
    const int notes[] = { 69, 72, 76, 74, 72, 71, 69, 67,   69, 76, 74, 72, 71, 72, 74, 76 };

    std::vector<float> melody (eighth * 16 * (size_t) bars / 2);
    double phase = 0.0, lp = 0.0;
    for (size_t i = 0; i < melody.size(); ++i)
    {
        const size_t n = (i / eighth) % 16;
        const size_t pos = i % eighth;
        const double f = 440.0 * std::pow (2.0, (notes[n] - 69) / 12.0);
        phase += f / sr;
        phase -= std::floor (phase);
        const double saw = 2.0 * phase - 1.0;
        const double env = std::min (1.0, (double) pos / 200.0) * std::exp (-(double) pos / (sr * 0.35))
                         * std::min (1.0, (double) (eighth - pos) / 300.0);
        lp += (saw - lp) * 0.18;
        melody[i] = (float) (lp * env * 0.35);
    }

    struct Demo { int program; const char* file; };
    const Demo demos[] = { { 0, "00_dry_init" }, { 1, "shuffle_slab_shuffle" }, { 7, "shuffle_grid_plan" },
                           { 21, "melodic_stairway" }, { 22, "melodic_signal_minor" }, { 26, "melodic_arch_line" },
                           { 41, "rhythm_crane_ratchet" }, { 42, "rhythm_steel_stutter" }, { 46, "rhythm_conveyor" },
                           { 61, "tape_half_factory" }, { 62, "tape_tape_stop_bar" }, { 67, "tape_brake_test" },
                           { 81, "texture_grain_concrete" }, { 86, "texture_rust_bloom" },
                           { 101, "space_launch_pad" }, { 102, "space_metro_echo" }, { 114, "space_frozen_hall" } };

    if (std::getenv ("BETON_GRAIN_CHECK"))
    {
        const char* names[] = { "grain_key", "grain_interval", "grain_free" };
        for (int v = 0; v < 3; ++v)
        {
            Rig rig (sr, 512);
            rig.proc->selectFactoryPreset (0);
            rig.set (pid::pitKey, 9.0f); rig.set (pid::pitScale, 1.0f);
            rig.set (pid::pitMode, v == 0 ? 1.0f : 0.0f);
            rig.set (pid::grnQuant, v == 2 ? 0.0f : 1.0f);
            rig.set (pid::grnMix, 100.0f); rig.set (pid::grnSize, 120.0f); rig.set (pid::grnDensity, 30.0f);
            rig.set (pid::grnPitJit, 7.0f); rig.set (pid::grnPosJit, 45.0f);
            auto L = melody;
            if (auto* held = std::getenv ("BETON_GRAIN_NOTE"))
                L = sine (melody.size(), 440.0 * std::pow (2.0, (std::atoi (held) - 69) / 12.0), sr, 0.3f);
            auto R = L;
            rig.run (L, R);
            juce::AudioBuffer<float> out (2, (int) L.size());
            std::copy (L.begin(), L.end(), out.getWritePointer (0));
            std::copy (R.begin(), R.end(), out.getWritePointer (1));
            const auto file = dir.getChildFile (juce::String (names[v]) + ".wav");
            file.deleteFile();
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (file), sr, 2, 24, {}, 0));
            if (writer != nullptr) writer->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
        }
        return;
    }

    // generated presets: two per character, same seed sequence every time
    {
        Rig rig (sr, 512);
        rig.proc->selectFactoryPreset (0);
        rig.set (pid::pitKey, 9.0f); rig.set (pid::pitScale, 1.0f);   // the demo melody is in A minor
        rig.proc->generator.setSeed (20261214);
        for (int ch = 0; ch < PresetGenerator::numCharacters - 1; ++ch)
            for (int k = 0; k < 2; ++k)
            {
                rig.proc->generator.settings.character = ch;
                rig.proc->generator.settings.wildness = k == 0 ? 0.35f : 0.75f;
                rig.proc->generator.generate();
                auto L = melody, R = melody;
                rig.run (L, R);
                juce::AudioBuffer<float> out (2, (int) L.size());
                std::copy (L.begin(), L.end(), out.getWritePointer (0));
                std::copy (R.begin(), R.end(), out.getWritePointer (1));
                const auto name = juce::String ("gen_") + juce::String (PresetGenerator::characterName (ch)).replace (" & ", "_").toLowerCase()
                                + "_" + rig.proc->presets.getCurrentName().upToFirstOccurrenceOf (" *", false, false).replaceCharacter (' ', '_');
                const auto file = dir.getChildFile (name + ".wav");
                file.deleteFile();
                juce::WavAudioFormat wav;
                std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (file), sr, 2, 24, {}, 0));
                if (writer != nullptr)
                    writer->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
                std::printf ("rendered %s  [%s]\n", file.getFileName().toRawUTF8(), rig.proc->generator.getRecipeText().toRawUTF8());
            }
    }

    for (const auto& d : demos)
    {
        Rig rig (sr, 512);
        rig.set (pid::pitKey, 9.0f); rig.set (pid::pitScale, 1.0f);   // the demo melody is in A minor
        rig.proc->selectFactoryPreset (d.program);
        if (d.program == 0)
            rig.set (pid::dryWet, 0.0f);
        auto L = melody, R = melody;
        rig.run (L, R);

        juce::AudioBuffer<float> out (2, (int) L.size());
        std::copy (L.begin(), L.end(), out.getWritePointer (0));
        std::copy (R.begin(), R.end(), out.getWritePointer (1));
        const auto file = dir.getChildFile (juce::String (d.file) + ".wav");
        file.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (file), sr, 2, 24, {}, 0));
        if (writer != nullptr)
            writer->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
        std::printf ("rendered %s  (%s)\n", file.getFullPathName().toRawUTF8(), rig.proc->presets.getCurrentName().toRawUTF8());
    }
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 2 && juce::String (argv[1]) == "--render")
    {
        renderDemos (juce::File (juce::String (argv[2])));
        return 0;
    }
    testScales();
    testLatencyAndIdentity();
    testSlicing();
    testPitch();
    testTime();
    testRealtimeSafety();
    testStateAndPresets();
    testGenerator();
    testPause();
    std::printf ("\n%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
