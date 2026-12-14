#include "Presets.h"
#include "PluginProcessor.h"
#include <tuple>

namespace beton
{
namespace
{
    /** A factory preset: values in "real" units for the parameters that differ from the defaults. */
    struct Factory
    {
        juce::String name, category;
        std::vector<std::pair<int, float>> values;
        std::vector<std::tuple<int, int, int, float>> macros;   // macro, slot, target, depth

        Factory& set (int index, float v) { values.emplace_back (index, v); return *this; }
        Factory& step (int s, int field, float v) { return set (pid::step (s, field), v); }
        Factory& slices (std::initializer_list<int> l) { int s = 0; for (int v : l) step (s++, pid::fSlice, (float) v); return *this; }
        Factory& pitches (std::initializer_list<int> l) { int s = 0; for (int v : l) step (s++, pid::fPitch, (float) v); return *this; }
        Factory& reps (std::initializer_list<int> l)    { int s = 0; for (int v : l) step (s++, pid::fRep, (float) v); return *this; }
        Factory& revs (std::initializer_list<int> l)    { int s = 0; for (int v : l) step (s++, pid::fRev, (float) v); return *this; }
        Factory& macro (int m, int slot, int target, float depth) { macros.emplace_back (m, slot, target, depth); return *this; }
    };

    // choice indices
    constexpr float bars1 = 0, bars2 = 1, bars4 = 2;
    constexpr float steps8 = 0, steps16 = 1, steps32 = 2;
    constexpr int rep2 = 1, rep4 = 2;
    enum Dly { d32 = 0, d16T, d16, d16D, d8T, d8, d8D, d4T, d4, d4D, d2, d2D, d1 };

    /** Default macro layout used by every factory preset. */
    void defaultMacros (Factory& f)
    {
        f.macro (0, 0, pid::grnMix, 0.6f).macro (0, 1, pid::revMix, 0.45f)      // ATMOSPHERE
         .macro (1, 0, pid::timStretch, 0.5f)                                   // STRETCH
         .macro (2, 0, pid::dlyMix, 0.5f).macro (2, 1, pid::dlyFb, 0.35f)       // ECHO
         .macro (3, 0, pid::grnPitJit, 0.6f).macro (3, 1, pid::grnPosJit, 0.5f); // CHAOS
    }

    int stepCount (float choice) { return choices::stepsValue ((int) choice); }

    //==========================================================================
    // Pattern library
    std::vector<int> slicePattern (int type, int n, dsp::Rng& rng)
    {
        std::vector<int> v ((size_t) n);
        for (int s = 0; s < n; ++s)
        {
            int x = s;
            switch (type % 14)
            {
                case 0:  x = s; break;                                         // identity
                case 1:  x = s ^ 1; break;                                     // swap pairs
                case 2:  x = n - 1 - s; break;                                 // whole bar backwards
                case 3:  x = (s % 2 == 0) ? s / 2 : n / 2 + s / 2; break;      // interleave halves
                case 4:  x = (s + n / 4) % n; break;                           // rotate a quarter
                case 5:  x = (s / 4) * 4 + 3 - s % 4; break;                   // groups of 4 backwards
                case 6:  x = s - s % 2; break;                                 // stutter pairs
                case 7:  x = (s * 3) % n; break;                               // skip by 3
                case 8:  x = (s * 5) % n; break;                               // skip by 5
                case 9:  x = s; break;                                         // random permutation below
                case 10: x = rng.range (n); break;                             // free pick
                case 11: x = s % (n / 2); break;                               // first half twice
                case 12: x = (s + n / 2) % n; break;                           // halves swapped
                case 13: x = (s % 4 == 3) ? (s + 5) % n : s; break;            // every 4th steals ahead
                default: break;
            }
            v[(size_t) s] = x;
        }
        if (type % 14 == 9)
            for (int i = n - 1; i > 0; --i)
                std::swap (v[(size_t) i], v[(size_t) rng.range (i + 1)]);
        return v;
    }

    const int contours[][16] = {
        { 0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0 },
        { 0, 2, 4, 5,  7, 9, 11, 12,  12, 11, 9, 7,  5, 4, 2, 0 },
        { 0, 7, 0, 5,  0, 3, 0, 2,  0, 7, 0, 5,  0, 10, 0, 12 },
        { 12, 0, 12, 0,  7, 0, 5, 0,  12, 0, 12, 0,  3, 0, 2, 0 },
        { 0, 0, 3, 3,  5, 5, 7, 7,  10, 10, 7, 7,  5, 5, 3, 3 },
        { 0, -2, -3, -5,  -7, -8, -10, -12,  -12, -10, -8, -7,  -5, -3, -2, 0 },
        { 0, 4, 7, 12,  7, 4, 0, -5,  0, 3, 7, 10,  7, 3, 0, -5 },
        { 0, 0, 0, 12,  0, 0, 7, 0,  0, 0, 0, 12,  0, 5, 7, 0 },
        { 0, 2, 3, 0,  0, 2, 5, 3,  0, -2, -5, -7,  0, 0, 0, 0 },
        { 0, 0, 5, 5,  0, 0, 7, 7,  0, 0, 3, 3,  0, 0, -5, -5 },
        { 7, 5, 3, 2,  0, 2, 3, 5,  7, 9, 10, 12,  10, 9, 7, 5 },
        { 0, 12, 0, 12,  0, -12, 0, -12,  0, 7, 0, 7,  0, -5, 0, -5 },
        { -12, -12, 0, 0,  -12, -12, 0, 0,  -5, -5, 0, 0,  -7, -7, 0, 0 },
        { 0, 3, 0, 7,  0, 10, 0, 15,  0, 10, 0, 7,  0, 3, 0, 0 },
        { 5, 0, 5, 0,  3, 0, 3, 0,  2, 0, 2, 0,  0, 0, -2, 0 },
        { 0, 0, 0, 0,  2, 2, 2, 2,  4, 4, 4, 4,  7, 7, 7, 7 },
    };
    constexpr int numContours = (int) (sizeof (contours) / sizeof (contours[0]));

    void applySlices (Factory& f, const std::vector<int>& v)
    {
        for (int s = 0; s < pid::maxSteps; ++s)
            f.step (s, pid::fSlice, (float) (v[(size_t) (s % (int) v.size())] + 1));
    }
    void applyContour (Factory& f, int c, int n, float scale = 1.0f)
    {
        for (int s = 0; s < pid::maxSteps; ++s)
        {
            const int idx = n == 8 ? (s % 8) * 2 : s % 16;   // 8 steps: every other note of the contour
            f.step (s, pid::fPitch, (float) juce::jlimit (-24, 24, juce::roundToInt (contours[c][idx] * scale)));
        }
    }
    /** Euclidean rhythm: true on k evenly spread hits out of n. */
    bool euclid (int s, int k, int n) { return ((s * k) % n) < k; }

    float lerp (float a, float b, float t) { return a + (b - a) * t; }

    //==========================================================================
    // Names (no political references - architecture and industry only)
    const char* const shuffleNames[20] = { "Slab Shuffle", "Panel Reverse", "Courtyard", "Formwork", "Prefab Order",
        "Block Swap", "Grid Plan", "Stairwell", "Floor Plan B", "Tower Crane", "Rebar Weave", "Cast Sequence",
        "Load Bearing", "Expansion Joint", "Mezzanine", "Facade Rhythm", "Corridor", "Service Shaft", "Ground Floor", "Annex" };
    const char* const melodicNames[20] = { "Stairway", "Signal Minor", "Dorian Drift", "Elevator", "Octave Lift",
        "Arch Line", "Cantilever", "Bridge Span", "Spiral Ramp", "Skyline", "Overpass", "Steel Hymn", "Pylon Song",
        "Lattice", "Counterweight", "Plumb Line", "Belfry", "Rooftop Call", "Water Tower", "Antenna Mast" };
    const char* const rhythmNames[20] = { "Crane Ratchet", "Steel Stutter", "Rivet Gun", "Jackhammer", "Pile Driver",
        "Conveyor", "Press Line", "Stamping Plant", "Punch Card", "Shift Change", "Morse Relay", "Gate Valve",
        "Spot Weld", "Turbine Gate", "Compressor", "Lathe", "Drop Forge", "Assembly Line", "Signal Box", "Ticker" };
    const char* const tapeNames[20] = { "Half Factory", "Tape Stop Bar", "Slow Pour", "Reel Drag", "Night Shift",
        "Power Cut", "Brake Test", "Long Exposure", "Settling Dust", "Slow Lift", "Wound Down", "Archive Tape",
        "Rewind Room", "Spool End", "Heavy Hour", "Timecode", "Low Voltage", "Turntable Halt", "Gravity", "Inertia" };
    const char* const textureNames[20] = { "Grain Concrete", "Aggregate", "Gravel Bed", "Sandblast", "Cement Dust",
        "Rust Bloom", "Static Field", "Mineral Wool", "Shot Blast", "Porous", "Crushed Stone", "Fibre Mesh",
        "Silo Dust", "Abrasive", "Swarm", "Spray Coat", "Terrazzo", "Hairline Cracks", "Granite Chips", "Quarry" };
    const char* const spaceNames[20] = { "Launch Pad", "Metro Echo", "Bunker Hall", "Car Park", "Silo Reverb",
        "Stairwell Echo", "Underpass", "Cooling Tower", "Dam Wall", "Atrium", "Empty Pool", "Tunnel Vision",
        "Water Tank", "Frozen Hall", "Hangar", "Reservoir", "Steel Nave", "Platform Nine", "Concrete Sky", "Distant Yard" };

    //==========================================================================
    // Category recipes. Each preset i (0..19) gets a deterministic variation.

    Factory shufflePreset (int i)
    {
        dsp::Rng rng; rng.seed (1000u + (uint64_t) i * 7919u);
        Factory f;
        if (i == 0)
        {
            f.slices ({ 1, 3, 2, 4, 9, 11, 6, 8, 5, 7, 10, 12, 13, 2, 15, 14 })
             .pitches ({ 0, 0, 3, 0, 7, 0, -2, 0, 0, 5, 0, 3, 12, 0, 7, 0 })
             .revs ({ 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0 })
             .set (pid::revMix, 12.0f);
            return f;
        }
        if (i == 1)
        {
            f.set (pid::slcBars, bars2).set (pid::slcSteps, steps8)
             .revs ({ 1, 1, 1, 1, 1, 1, 1, 1 }).slices ({ 8, 7, 6, 5, 4, 3, 2, 1 })
             .pitches ({ 0, 0, -12, 0, 0, 0, -12, 0 }).set (pid::revMix, 20.0f);
            return f;
        }
        if (i == 2)
        {
            f.set (pid::slcBars, bars4)
             .slices ({ 1, 2, 9, 10, 5, 6, 13, 14, 3, 4, 11, 12, 7, 8, 15, 16 })
             .pitches ({ 0, 1, 0, -2, 0, 1, 3, 0, 0, 1, 0, -2, 5, 3, 1, 0 })
             .reps ({ 0, 0, 0, 0, 0, 0, 0, rep2, 0, 0, 0, 0, 0, 0, rep2, rep4 })
             .set (pid::grnMix, 10.0f).set (pid::dlyMix, 12.0f).set (pid::dlyTime, d16D);
            return f;
        }
        const float stepsChoice = (i % 5 == 2) ? steps8 : ((i % 5 == 4) ? steps32 : steps16);
        const int n = stepCount (stepsChoice);
        f.set (pid::slcSteps, stepsChoice);
        f.set (pid::slcBars, i % 3 == 2 ? bars2 : (i % 7 == 6 ? bars4 : bars1));
        applySlices (f, slicePattern (i, n, rng));
        const float revProb = 0.06f + 0.05f * (float) (i % 4);
        for (int s = 0; s < pid::maxSteps; ++s)
        {
            if (rng.uni() < revProb) f.step (s, pid::fRev, 1.0f);
            if (i % 3 == 0 && s % 8 == 7 && rng.uni() < 0.6f) f.step (s, pid::fRep, rep2);
        }
        if (i % 4 == 3)
            for (int s = 0; s < pid::maxSteps; ++s)
                if (s % 8 == 6) f.step (s, pid::fPitch, (s / 8) % 2 ? 12.0f : -12.0f);
        f.set (pid::slcXfade, 2.0f + (float) (i % 3) * 0.5f);
        f.set (pid::revMix, 8.0f + (float) (i % 4) * 4.0f);
        if (i % 2 == 1) f.set (pid::dlyMix, 8.0f + (float) (i % 3) * 4.0f).set (pid::dlyTime, i % 4 == 1 ? d8D : d16D);
        return f;
    }

    Factory melodicPreset (int i)
    {
        dsp::Rng rng; rng.seed (2000u + (uint64_t) i * 104729u);
        Factory f;
        if (i == 0)
        {
            f.set (pid::slcSteps, steps8).slices ({ 1, 1, 2, 2, 3, 3, 4, 4 })
             .pitches ({ 0, 2, 4, 5, 7, 9, 11, 12 }).set (pid::revMix, 22.0f).set (pid::revSize, 60.0f);
            return f;
        }
        if (i == 1)
        {
            f.set (pid::pitMode, 1.0f)
             .slices ({ 1, 5, 2, 6, 3, 7, 4, 8, 9, 13, 10, 14, 11, 15, 12, 16 })
             .pitches ({ 0, -5, 3, 0, 7, 0, -2, 5, 0, 3, 7, 10, 12, 7, 3, 0 })
             .set (pid::dlyMix, 15.0f).set (pid::dlyTime, d8D);
            return f;
        }
        if (i == 2)
        {
            f.set (pid::pitMode, 1.0f).set (pid::timStretch, 1.5f).set (pid::timLock, 1.0f)
             .pitches ({ 0, 0, 2, 0, 5, 0, 3, 0, 7, 0, 5, 0, 10, 0, 7, 0 })
             .set (pid::revMix, 28.0f).set (pid::revDecay, 5.0f).set (pid::grnMix, 12.0f);
            return f;
        }
        const float stepsChoice = (i % 4 == 2) ? steps8 : steps16;
        const int n = stepCount (stepsChoice);
        f.set (pid::slcSteps, stepsChoice);
        f.set (pid::slcBars, i % 5 == 4 ? bars2 : bars1);
        if (i % 3 == 2) applySlices (f, slicePattern (i, n, rng));
        applyContour (f, 1 + (i % (numContours - 1)), n);
        if (i % 3 == 1) f.set (pid::pitMode, 1.0f);
        if (i % 4 == 2) f.set (pid::grnMix, 12.0f + (float) (i % 3) * 4.0f).set (pid::grnPitJit, 5.0f).set (pid::grnQuant, 1.0f);
        if (i % 5 == 3)
            for (int s = 3; s < pid::maxSteps; s += 4) f.step (s, pid::fRep, rep2);
        f.set (pid::revMix, 10.0f + (float) (i % 4) * 5.0f).set (pid::revSize, 40.0f + (float) (i % 5) * 10.0f);
        if (i % 2 == 0) f.set (pid::dlyMix, 10.0f + (float) (i % 3) * 5.0f).set (pid::dlyTime, i % 4 == 0 ? d4 : d8D);
        return f;
    }

    Factory rhythmPreset (int i)
    {
        dsp::Rng rng; rng.seed (3000u + (uint64_t) i * 15485863u);
        Factory f;
        if (i == 0)
        {
            f.reps ({ 0, 0, 0, rep2, 0, 0, 0, rep2, 0, 0, rep2, 0, 0, rep2, 0, rep4 })
             .slices ({ 1, 2, 3, 3, 5, 6, 7, 7, 9, 10, 11, 12, 13, 13, 15, 16 })
             .pitches ({ 0, 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 12, 12 })
             .set (pid::dlyMix, 18.0f).set (pid::dlyTime, d16).set (pid::dlyFb, 30.0f);
            return f;
        }
        if (i == 1)
        {
            f.set (pid::slcSteps, steps32).set (pid::slcBars, bars2).set (pid::slcXfade, 1.0f);
            for (int s = 0; s < 32; ++s)
            {
                if (s % 8 == 6) f.step (s, pid::fRep, rep4);
                if (s % 4 == 3) f.step (s, pid::fRep, rep2);
                if (s % 16 == 13) f.step (s, pid::fMute, 1.0f);
                if (s % 8 == 7) f.step (s, pid::fSlice, (float) (s - 6));
            }
            return f;
        }
        const float stepsChoice = (i % 3 == 1) ? steps32 : steps16;
        const int n = stepCount (stepsChoice);
        f.set (pid::slcSteps, stepsChoice);
        f.set (pid::slcBars, (i % 4 == 3) ? bars2 : bars1);
        f.set (pid::slcXfade, 1.0f + (float) (i % 3) * 0.5f);
        const int sliceTypes[] = { 0, 6, 11, 10, 0, 13, 6, 0 };
        applySlices (f, slicePattern (sliceTypes[i % 8], n, rng));

        const float p2 = 0.12f + 0.08f * (float) (i % 3);
        const float p4 = 0.04f + 0.04f * (float) (i % 4);
        const int gateMode = i % 5;
        const int hits = juce::jmax (3, (int) (n * (0.55f + 0.08f * (float) (i % 4))));
        for (int s = 0; s < pid::maxSteps; ++s)
        {
            const int local = s % n;
            const float r = rng.uni();
            if (r < p4)            f.step (s, pid::fRep, rep4);
            else if (r < p4 + p2)  f.step (s, pid::fRep, rep2);
            if (r < p4 && rng.uni() < 0.4f) f.step (s, pid::fPitch, 12.0f);

            bool mute = false;
            if (gateMode == 0) mute = (local % 4 == 3) && (local % 8 != 7);
            else if (gateMode == 1) mute = ! euclid (local, hits, n);
            else if (gateMode == 2) mute = rng.uni() < 0.12f;
            if (local == 0) mute = false;
            if (mute) f.step (s, pid::fMute, 1.0f);
        }
        if (i % 2 == 0) f.set (pid::dlyMix, 10.0f + (float) (i % 4) * 3.0f).set (pid::dlyTime, i % 4 == 0 ? d16 : d16D).set (pid::dlyFb, 25.0f);
        f.set (pid::revMix, 6.0f + (float) (i % 3) * 3.0f);
        return f;
    }

    Factory tapePreset (int i)
    {
        dsp::Rng rng; rng.seed (4000u + (uint64_t) i * 32452843u);
        Factory f;
        if (i == 0)
        {
            f.set (pid::timHalf, 1.0f).set (pid::revMix, 30.0f).set (pid::revSize, 70.0f).set (pid::revDecay, 4.0f)
             .set (pid::grnMix, 15.0f).set (pid::grnSize, 140.0f);
            return f;
        }
        if (i == 1)
        {
            f.set (pid::slcSteps, steps8).revs ({ 0, 0, 0, 0, 1, 1, 0, 0 })
             .step (7, pid::fStop, 1.0f).set (pid::timStopDur, 380.0f);
            return f;
        }
        const int variant = i % 5;
        const float stepsChoice = (variant == 4 || i % 7 == 0) ? steps8 : steps16;
        const int n = stepCount (stepsChoice);
        f.set (pid::slcSteps, stepsChoice);
        f.set (pid::slcBars, i % 3 == 0 ? bars2 : bars1);
        switch (variant)
        {
            case 0: f.set (pid::timHalf, 1.0f); break;
            case 1: f.set (pid::timHalf, 1.0f).set (pid::timLock, 1.0f); break;
            case 2: f.set (pid::timStretch, lerp (1.4f, 2.0f, (float) (i % 4) / 3.0f)).set (pid::timLock, i % 2 ? 1.0f : 0.0f); break;
            case 3: f.set (pid::timStretch, lerp (0.5f, 0.8f, (float) (i % 3) / 2.0f)).set (pid::timLock, 1.0f); break;
            default: break;
        }
        // tape stops: last step of the bar, sometimes also mid-bar
        f.set (pid::timStopDur, 120.0f + (float) ((i * 137) % 800));
        if (variant == 4 || i % 2 == 0)
        {
            f.step (n - 1, pid::fStop, 1.0f);
            if (n == 16 && i % 3 == 1) f.step (7, pid::fStop, 1.0f);
            if (n == 16) f.step (n - 1 + 16, pid::fStop, 1.0f);
        }
        if (i % 3 == 2)
            applySlices (f, slicePattern (i % 4 == 2 ? 2 : 12, n, rng));
        for (int s = 0; s < pid::maxSteps; ++s)
            if (rng.uni() < 0.1f + 0.05f * (float) (i % 3)) f.step (s, pid::fRev, 1.0f);
        f.set (pid::revMix, 14.0f + (float) (i % 4) * 5.0f).set (pid::revDecay, 2.0f + (float) (i % 5));
        if (i % 4 == 1) f.set (pid::grnMix, 12.0f).set (pid::grnSize, 180.0f);
        return f;
    }

    Factory texturePreset (int i)
    {
        dsp::Rng rng; rng.seed (5000u + (uint64_t) i * 49979687u);
        Factory f;
        if (i == 0)
        {
            f.set (pid::grnMix, 60.0f).set (pid::grnSize, 120.0f).set (pid::grnDensity, 30.0f)
             .set (pid::grnPitJit, 7.0f).set (pid::grnQuant, 1.0f).set (pid::grnSpread, 90.0f)
             .set (pid::grnPosJit, 45.0f).set (pid::revMix, 25.0f);
            return f;
        }
        const float t = (float) i / 19.0f;
        const float sizes[] = { 25.0f, 60.0f, 110.0f, 200.0f, 380.0f };
        f.set (pid::grnMix, 35.0f + (float) ((i * 23) % 50));
        f.set (pid::grnSize, sizes[i % 5]);
        f.set (pid::grnDensity, 5.0f + (float) ((i * 17) % 55));
        f.set (pid::grnPosJit, 10.0f + (float) ((i * 29) % 80));
        f.set (pid::grnPitJit, (float) ((i * 5) % 13));
        f.set (pid::grnQuant, i % 4 == 3 ? 0.0f : 1.0f);
        f.set (pid::grnSpread, 40.0f + (float) ((i * 13) % 60));
        if (i % 3 == 1) applySlices (f, slicePattern (i % 2 ? 9 : 1, 16, rng));
        if (i % 6 == 5) f.set (pid::timHalf, 1.0f);
        if (i % 4 == 2) applyContour (f, 3, 16, 1.0f);
        f.set (pid::revMix, 15.0f + 20.0f * t).set (pid::revSize, 50.0f + (float) (i % 4) * 10.0f);
        if (i % 5 == 1) f.set (pid::dlyMix, 15.0f).set (pid::dlyTime, d8T).set (pid::dlyFb, 40.0f);
        return f;
    }

    Factory spacePreset (int i)
    {
        dsp::Rng rng; rng.seed (6000u + (uint64_t) i * 86028121u);
        Factory f;
        if (i == 0)
        {
            f.set (pid::timHalf, 1.0f).set (pid::timLock, 1.0f)
             .set (pid::revSize, 95.0f).set (pid::revDecay, 12.0f).set (pid::revMix, 45.0f).set (pid::revDamp, 25.0f)
             .set (pid::dlyTime, d4D).set (pid::dlyPP, 1.0f).set (pid::dlyFb, 55.0f).set (pid::dlyMix, 30.0f)
             .set (pid::grnMix, 25.0f).set (pid::grnPitJit, 12.0f).set (pid::grnSize, 220.0f);
            return f;
        }
        if (i == 1)
        {
            f.revs ({ 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 1 })
             .set (pid::dlyTime, d8D).set (pid::dlyPP, 1.0f).set (pid::dlyFb, 60.0f).set (pid::dlyMix, 35.0f)
             .set (pid::revMix, 15.0f);
            return f;
        }
        if (i == 13)   // Frozen Hall: very long, dark tail
        {
            f.set (pid::revSize, 100.0f).set (pid::revDecay, 20.0f).set (pid::revDamp, 60.0f).set (pid::revMix, 60.0f)
             .set (pid::grnMix, 20.0f).set (pid::grnSize, 300.0f).set (pid::grnDensity, 12.0f);
            return f;
        }
        const int delays[] = { d8D, d4, d4D, d16D, d2, d8, d4T, d8T };
        f.set (pid::revSize, 50.0f + (float) ((i * 11) % 50));
        f.set (pid::revDecay, 2.0f + (float) ((i * 7) % 13));
        f.set (pid::revDamp, 10.0f + (float) ((i * 19) % 60));
        f.set (pid::revMix, 25.0f + (float) ((i * 9) % 35));
        f.set (pid::dlyTime, (float) delays[i % 8]);
        f.set (pid::dlyFb, 30.0f + (float) ((i * 13) % 45));
        f.set (pid::dlyPP, i % 4 == 3 ? 0.0f : 1.0f);
        f.set (pid::dlyMix, 15.0f + (float) ((i * 7) % 30));
        if (i % 4 == 2) f.set (pid::timHalf, 1.0f).set (pid::timLock, i % 8 == 2 ? 1.0f : 0.0f);
        if (i % 3 == 0) f.set (pid::grnMix, 10.0f + (float) (i % 4) * 5.0f).set (pid::grnSize, 250.0f).set (pid::grnSpread, 100.0f);
        if (i % 5 == 4) applySlices (f, slicePattern (i % 2 ? 5 : 3, 16, rng));
        return f;
    }

    struct CategoryDef { const char* name; const char* const* names; Factory (*make) (int); };
    const CategoryDef categoryDefs[] = {
        { "Shuffle",     shuffleNames, shufflePreset },
        { "Melodic",     melodicNames, melodicPreset },
        { "Rhythm",      rhythmNames,  rhythmPreset },
        { "Tape & Time", tapeNames,    tapePreset },
        { "Texture",     textureNames, texturePreset },
        { "Space",       spaceNames,   spacePreset },
    };

    const std::vector<Factory>& factoryPresets()
    {
        static const std::vector<Factory> presets = []
        {
            std::vector<Factory> v;
            { Factory f; f.name = "Init"; f.category = {}; defaultMacros (f); v.push_back (f); }
            for (const auto& cat : categoryDefs)
                for (int i = 0; i < PresetManager::presetsPerCategory; ++i)
                {
                    Factory f = cat.make (i);
                    f.name = cat.names[i];
                    f.category = cat.name;
                    defaultMacros (f);
                    v.push_back (std::move (f));
                }
            return v;
        }();
        return presets;
    }
}

PresetManager::PresetManager (BetonProcessor& p) : proc (p) {}

int PresetManager::numFactory() const noexcept { return (int) factoryPresets().size(); }

juce::String PresetManager::factoryName (int index) const
{
    const auto& f = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) f.size()) ? f[(size_t) index].name : juce::String();
}

juce::String PresetManager::factoryCategory (int index) const
{
    const auto& f = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) f.size()) ? f[(size_t) index].category : juce::String();
}

juce::String PresetManager::factoryProgramName (int index) const
{
    const auto cat = factoryCategory (index);
    return cat.isEmpty() ? factoryName (index) : cat + " - " + factoryName (index);
}

juce::StringArray PresetManager::categories()
{
    juce::StringArray a;
    for (const auto& c : categoryDefs) a.add (c.name);
    return a;
}

void PresetManager::loadFactory (int index)
{
    const auto& all = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) all.size()))
        return;
    const auto& f = all[(size_t) index];

    std::array<float, (size_t) pid::numParams> values {};
    for (int i = 0; i < pid::numParams; ++i)
    {
        auto* p = proc.param (i);
        values[(size_t) i] = p->convertFrom0to1 (p->getDefaultValue());
    }
    for (const auto& [i, val] : f.values)
        values[(size_t) i] = val;

    for (int i = 0; i < pid::numParams; ++i)
    {
        // Key and scale belong to the user's song: factory presets never change them.
        if (i == pid::masterBypass || i == pid::rndTrigger || i == pid::pitKey || i == pid::pitScale)
            continue;
        auto* p = proc.param (i);
        const float norm = p->convertTo0to1 (values[(size_t) i]);
        if (std::abs (p->getValue() - norm) > 1.0e-6f)
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (norm);
            p->endChangeGesture();
        }
    }

    proc.macros.clearAll();
    for (const auto& [m, s, target, depth] : f.macros)
        proc.macros.setSlot (m, s, target, depth);

    setCurrentName (f.name);
}

//==============================================================================
juce::File PresetManager::userFolder() const
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("BETONFX").getChildFile ("Presets");
}

juce::Array<juce::File> PresetManager::userPresets() const
{
    auto files = userFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
    files.sort();
    return files;
}

juce::ValueTree PresetManager::capture() const
{
    juce::ValueTree preset ("BETONFX_PRESET");
    for (int i = 0; i < pid::numParams; ++i)
    {
        if (i == pid::masterBypass || i == pid::rndTrigger)
            continue;
        auto* p = proc.param (i);
        juce::ValueTree v ("PARAM");
        v.setProperty ("id", pid::id (i), nullptr);
        v.setProperty ("value", p->convertFrom0to1 (p->getValue()), nullptr);
        preset.appendChild (v, nullptr);
    }
    preset.appendChild (proc.macros.toValueTree(), nullptr);
    return preset;
}

void PresetManager::apply (const juce::ValueTree& preset)
{
    std::array<float, (size_t) pid::numParams> values {};
    for (int i = 0; i < pid::numParams; ++i)
    {
        auto* p = proc.param (i);
        values[(size_t) i] = p->convertFrom0to1 (p->getDefaultValue());
    }
    for (const auto& child : preset)
        if (child.hasType ("PARAM"))
        {
            const int i = pid::indexOf (child.getProperty ("id").toString());
            if (i >= 0)
                values[(size_t) i] = (float) child.getProperty ("value");
        }

    for (int i = 0; i < pid::numParams; ++i)
    {
        if (i == pid::masterBypass || i == pid::rndTrigger)
            continue;
        auto* p = proc.param (i);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (values[(size_t) i]));
        p->endChangeGesture();
    }
    proc.macros.fromValueTree (preset.getChildWithName (MacroManager::treeType));
}

bool PresetManager::saveUser (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty())
        return false;
    auto folder = userFolder();
    if (! folder.createDirectory())
        return false;

    auto tree = capture();
    tree.setProperty ("name", rawName.trim(), nullptr);
    auto xml = tree.createXml();
    if (xml == nullptr || ! xml->writeTo (folder.getChildFile (name + fileExtension)))
        return false;
    setCurrentName (rawName.trim());
    return true;
}

bool PresetManager::loadUser (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName ("BETONFX_PRESET"))
        return false;
    auto tree = juce::ValueTree::fromXml (*xml);
    apply (tree);
    setCurrentName (tree.getProperty ("name", file.getFileNameWithoutExtension()).toString());
    return true;
}

bool PresetManager::deleteUser (const juce::File& file)
{
    return file.existsAsFile() && file.getParentDirectory() == userFolder() && file.deleteFile();
}
} // namespace beton
