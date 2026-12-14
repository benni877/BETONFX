#include "PresetGenerator.h"
#include "PluginProcessor.h"
#include "PatternLib.h"

namespace beton
{
namespace
{
    using Values = PresetGenerator::Values;
    using PG = PresetGenerator;

    //==========================================================================
    /** What a building block can touch while it is applied. */
    struct Ctx
    {
        Values& v;
        dsp::Rng& rng;
        int n = 16;   // active steps (set by the slicer block)

        void set (int i, float x) { v[(size_t) i] = x; }
        float get (int i) const   { return v[(size_t) i]; }

        template <typename Fn> void eachStep (int field, Fn&& fn)
        {
            for (int s = 0; s < pid::maxSteps; ++s)
                v[(size_t) pid::step (s, field)] = (float) fn (s % n);
        }
        void slices (const std::vector<int>& pattern)
        {
            for (int s = 0; s < pid::maxSteps; ++s)
                v[(size_t) pid::step (s, pid::fSlice)] = (float) (pattern[(size_t) (s % n)] + 1);
        }
        /** 16-value contour; with 8 steps every other value is used. */
        void contour (const int* c16)
        {
            for (int s = 0; s < pid::maxSteps; ++s)
            {
                const int local = s % n;
                const int idx = n == 8 ? local * 2 : local % 16;
                v[(size_t) pid::step (s, pid::fPitch)] = (float) juce::jlimit (-24, 24, c16[idx]);
            }
        }
        void steps (int choice) { set (pid::slcSteps, (float) choice); n = choices::stepsValue (choice); }
        void stopAt (int local, float ms)
        {
            set (pid::timStopDur, ms);
            for (int s = 0; s < pid::maxSteps; ++s)
                if (s % n == ((local % n) + n) % n)
                    v[(size_t) pid::step (s, pid::fStop)] = 1.0f;
        }
    };

    struct BlockDef { const char* name; int energy; uint32_t tags; void (*apply) (Ctx&); };

    constexpr uint32_t R = PG::tRhythmic, M = PG::tMelodic, D = PG::tDense, H = PG::tHalf, L = PG::tLock,
                       LO = PG::tLow, MU = PG::tMutes, ST = PG::tStops, W = PG::tWet, G = PG::tGlitch, C = PG::tCalm;

    // ---- 01 SLICER ----------------------------------------------------------
    const BlockDef slicerBlocks[PG::blocksPerModule] = {
        { "Straight", 0, C, [] (Ctx&) {} },
        { "Pair Swap", 1, 0, [] (Ctx& c) { c.slices (patterns::slicePattern (1, c.n, c.rng)); } },
        { "Quarter Rotate", 1, 0, [] (Ctx& c) { c.slices (patterns::slicePattern (4, c.n, c.rng)); } },
        { "Half Repeat", 1, R, [] (Ctx& c) { c.slices (patterns::slicePattern (11, c.n, c.rng)); } },
        { "Backwards Bar", 2, 0, [] (Ctx& c) { c.slices (patterns::slicePattern (2, c.n, c.rng)); } },
        { "Interleave", 2, 0, [] (Ctx& c) { c.slices (patterns::slicePattern (3, c.n, c.rng)); } },
        { "Group Mirror", 2, 0, [] (Ctx& c) { c.slices (patterns::slicePattern (5, c.n, c.rng)); } },
        { "Stutter Pairs", 2, R, [] (Ctx& c) { c.slices (patterns::slicePattern (6, c.n, c.rng)); c.set (pid::slcXfade, 1.5f); } },
        { "Ratchet Tail", 2, R, [] (Ctx& c)
            {
                const int n = c.n;
                c.eachStep (pid::fRep, [n] (int s) { return s == n - 1 ? 2 : (s == n - 2 || s == n / 2 - 1 ? 1 : 0); });
            } },
        { "Offbeat Reverse", 2, R, [] (Ctx& c) { c.eachStep (pid::fRev, [] (int s) { return s % 4 == 2 ? 1 : 0; }); } },
        { "Call & Answer", 2, 0, [] (Ctx& c)
            {
                c.set (pid::slcBars, 1.0f);
                std::vector<int> p ((size_t) c.n);
                for (int s = 0; s < c.n; ++s) p[(size_t) s] = s < c.n / 2 ? s : c.n / 2 + ((s - c.n / 2) ^ 1);
                c.slices (p);
            } },
        { "Skip Three", 3, 0, [] (Ctx& c) { c.slices (patterns::slicePattern (7, c.n, c.rng)); } },
        { "Skip Five", 3, 0, [] (Ctx& c) { c.slices (patterns::slicePattern (8, c.n, c.rng)); } },
        { "Euclid Gate", 3, R | MU, [] (Ctx& c)
            {
                const int n = c.n, hits = juce::roundToInt ((float) n * 0.625f);
                c.eachStep (pid::fMute, [n, hits] (int s) { return s == 0 ? 0 : (patterns::euclid (s, hits, n) ? 0 : 1); });
            } },
        { "Sparse Drops", 3, R | MU, [] (Ctx& c)
            {
                std::vector<int> m ((size_t) c.n);
                for (int s = 1; s < c.n; ++s) m[(size_t) s] = c.rng.uni() < 0.18f ? 1 : 0;
                c.eachStep (pid::fMute, [&m] (int s) { return m[(size_t) s]; });
            } },
        { "Long Collage", 3, 0, [] (Ctx& c) { c.set (pid::slcBars, 2.0f); c.slices (patterns::slicePattern (9, c.n, c.rng)); } },
        { "Reverse Swells", 3, R, [] (Ctx& c)
            {
                c.eachStep (pid::fRev, [] (int s) { return s % 4 == 3 ? 1 : 0; });
                c.eachStep (pid::fRep, [] (int s) { return s % 4 == 3 ? 1 : 0; });
            } },
        { "Machine Gun", 5, R | D | G, [] (Ctx& c)
            {
                c.steps (2);
                c.set (pid::slcXfade, 1.0f);
                c.slices (patterns::slicePattern (6, c.n, c.rng));
                std::vector<int> r ((size_t) c.n);
                for (auto& x : r) { const float u = c.rng.uni(); x = u < 0.25f ? 2 : (u < 0.55f ? 1 : 0); }
                c.eachStep (pid::fRep, [&r] (int s) { return r[(size_t) s]; });
            } },
    };

    // ---- 02 PITCH -----------------------------------------------------------
    const int cNeighbour[16]  = { 0, 2, 0, -2, 0, 2, 3, 2, 0, -2, -3, -2, 0, 2, 0, 0 };
    const int cStairUp[16]    = { 0, 2, 4, 5, 7, 9, 11, 12, 0, 2, 4, 5, 7, 9, 11, 12 };
    const int cStairDown[16]  = { 12, 11, 9, 7, 5, 4, 2, 0, 12, 11, 9, 7, 5, 4, 2, 0 };
    const int cFourths[16]    = { 0, 5, 10, 5, 0, 5, 0, -7, 0, 5, 10, 12, 10, 5, 0, -2 };
    const int cLeapFall[16]   = { 12, 11, 9, 7, 5, 4, 2, 0, 12, 9, 7, 4, 2, 0, -1, -5 };

    const BlockDef pitchBlocks[PG::blocksPerModule] = {
        { "Unison", 0, C, [] (Ctx&) {} },
        { "Detect Correct", 1, M | C, [] (Ctx& c) { c.set (pid::pitMode, 1.0f); } },
        { "Sparse Accents", 1, M, [] (Ctx& c)
            {
                const int n = c.n;
                c.eachStep (pid::fPitch, [n] (int s) { return s == 3 ? 7 : (s == n / 2 + 3 ? 5 : (s == n - 2 ? 12 : 0)); });
            } },
        { "Octave Lift", 2, M, [] (Ctx& c) { c.eachStep (pid::fPitch, [] (int s) { return s % 4 == 3 ? 12 : 0; }); } },
        { "Sub Drop", 2, LO, [] (Ctx& c) { c.eachStep (pid::fPitch, [] (int s) { return s % 4 == 0 ? -12 : 0; }); } },
        { "Pedal Fifth", 2, M, [] (Ctx& c) { c.eachStep (pid::fPitch, [] (int s) { return s % 2 ? 7 : 0; }); } },
        { "Neighbour Tones", 2, M, [] (Ctx& c) { c.contour (cNeighbour); } },
        { "Thirds Harmony", 2, M, [] (Ctx& c) { c.eachStep (pid::fPitch, [] (int) { return 3; }); } },
        { "Stairway Up", 3, M, [] (Ctx& c) { c.contour (cStairUp); } },
        { "Stairway Down", 3, M, [] (Ctx& c) { c.contour (cStairDown); } },
        { "Pendulum", 3, M, [] (Ctx& c) { c.contour (patterns::contours[10]); } },
        { "Call & Response", 3, M, [] (Ctx& c) { c.contour (patterns::contours[8]); c.set (pid::pitMode, 1.0f); } },
        { "Fourths Riff", 3, M, [] (Ctx& c) { c.contour (cFourths); } },
        { "Dorian Riff", 3, M, [] (Ctx& c) { c.contour (patterns::contours[4]); } },
        { "Drone Bass", 3, LO, [] (Ctx& c) { c.eachStep (pid::fPitch, [] (int s) { return s % 2 ? -5 : -12; }); } },
        { "Arpeggio", 4, M, [] (Ctx& c) { c.contour (patterns::contours[6]); } },
        { "Leap & Fall", 4, M, [] (Ctx& c) { c.contour (cLeapFall); } },
        { "Octave Jumps", 5, M | G, [] (Ctx& c) { c.contour (patterns::contours[11]); } },
    };

    // ---- 03 TIME ------------------------------------------------------------
    const BlockDef timeBlocks[PG::blocksPerModule] = {
        { "Off", 0, C, [] (Ctx&) {} },
        { "Gentle Stretch", 1, C, [] (Ctx& c) { c.set (pid::timStretch, 1.1f); } },
        { "Slow Drift", 1, L, [] (Ctx& c) { c.set (pid::timStretch, 1.25f); c.set (pid::timLock, 1.0f); } },
        { "Half-Time Lock", 2, H | L, [] (Ctx& c) { c.set (pid::timHalf, 1.0f); c.set (pid::timLock, 1.0f); } },
        { "Lazy Lock", 2, L, [] (Ctx& c) { c.set (pid::timStretch, 1.5f); c.set (pid::timLock, 1.0f); } },
        { "Fast Lock", 2, L, [] (Ctx& c) { c.set (pid::timStretch, 0.8f); c.set (pid::timLock, 1.0f); } },
        { "Bar Brake", 2, ST, [] (Ctx& c) { c.stopAt (c.n - 1, 400.0f); } },
        { "Half-Time", 3, H | LO, [] (Ctx& c) { c.set (pid::timHalf, 1.0f); } },
        { "Heavy Drag", 3, LO, [] (Ctx& c) { c.set (pid::timStretch, 2.0f); } },
        { "Rush", 3, L, [] (Ctx& c) { c.set (pid::timStretch, 0.66f); c.set (pid::timLock, 1.0f); } },
        { "Double Brake", 3, ST, [] (Ctx& c) { c.stopAt (c.n / 2 - 1, 300.0f); c.stopAt (c.n - 1, 300.0f); } },
        { "Short Brakes", 3, ST | R, [] (Ctx& c) { for (int s = 3; s < c.n; s += 4) c.stopAt (s, 120.0f); } },
        { "Long Brake", 3, ST, [] (Ctx& c) { c.stopAt (c.n / 2, 1500.0f); } },
        { "Brake Fill", 3, ST, [] (Ctx& c) { c.stopAt (c.n - 2, 200.0f); c.stopAt (c.n - 1, 200.0f); } },
        { "Stop on One", 3, ST, [] (Ctx& c) { c.stopAt (0, 150.0f); } },
        { "Half Gentle", 3, H | L | ST, [] (Ctx& c) { c.set (pid::timHalf, 1.0f); c.set (pid::timLock, 1.0f); c.stopAt (c.n - 1, 250.0f); } },
        { "Half Drag", 4, H | LO, [] (Ctx& c) { c.set (pid::timHalf, 1.0f); c.set (pid::timStretch, 1.25f); } },
        { "Half + Brake", 4, H | LO | ST, [] (Ctx& c) { c.set (pid::timHalf, 1.0f); c.stopAt (c.n - 1, 600.0f); } },
    };

    // ---- 04 GRAIN -----------------------------------------------------------
    void grain (Ctx& c, float mix, float size, float density, float pos, float pit, bool quant, float spread)
    {
        c.set (pid::grnMix, mix); c.set (pid::grnSize, size); c.set (pid::grnDensity, density);
        c.set (pid::grnPosJit, pos); c.set (pid::grnPitJit, pit); c.set (pid::grnQuant, quant ? 1.0f : 0.0f);
        c.set (pid::grnSpread, spread);
    }
    const BlockDef grainBlocks[PG::blocksPerModule] = {
        { "Off", 0, C, [] (Ctx&) {} },
        { "Dust", 1, C, [] (Ctx& c) { grain (c, 10, 40, 8, 30, 0, true, 50); } },
        { "Haze", 1, C, [] (Ctx& c) { grain (c, 20, 200, 12, 25, 0, true, 60); } },
        { "Chorus Grains", 1, 0, [] (Ctx& c) { grain (c, 18, 90, 25, 10, 0.3f, false, 80); } },
        { "Octave Halo", 2, M, [] (Ctx& c) { grain (c, 15, 150, 15, 20, 12, true, 70); } },
        { "Wide Air", 2, 0, [] (Ctx& c) { grain (c, 18, 120, 20, 40, 0, true, 100); } },
        { "Gravel", 2, 0, [] (Ctx& c) { grain (c, 25, 60, 25, 30, 0, true, 50); } },
        { "Granite", 2, 0, [] (Ctx& c) { grain (c, 25, 120, 14, 20, 0, true, 20); } },
        { "Underlay", 2, 0, [] (Ctx& c) { grain (c, 30, 350, 8, 15, 0, true, 60); } },
        { "Shimmer Up", 3, M, [] (Ctx& c) { grain (c, 30, 180, 20, 30, 12, true, 80); } },
        { "Cloud", 3, W, [] (Ctx& c) { grain (c, 45, 300, 30, 50, 2, true, 90); } },
        { "Scatter Spray", 3, 0, [] (Ctx& c) { grain (c, 35, 80, 35, 90, 0, true, 70); } },
        { "Pentatonic Rain", 3, M, [] (Ctx& c) { grain (c, 35, 100, 22, 40, 7, true, 80); } },
        { "Smear", 3, W, [] (Ctx& c) { grain (c, 40, 420, 15, 60, 0, true, 70); } },
        { "Swarm", 4, D, [] (Ctx& c) { grain (c, 45, 20, 90, 40, 0, true, 100); } },
        { "Glitch Grains", 4, G, [] (Ctx& c) { grain (c, 40, 25, 10, 80, 5, false, 60); } },
        { "Sparks", 4, G, [] (Ctx& c) { grain (c, 35, 12, 60, 95, 12, true, 90); } },
        { "Thick Fog", 5, W, [] (Ctx& c) { grain (c, 70, 250, 40, 60, 0, true, 100); } },
    };

    // ---- 05 SPACE -----------------------------------------------------------
    enum Dly { d32 = 0, d16T, d16, d16D, d8T, d8, d8D, d4T, d4, d4D, d2, d2D, d1 };
    void reverb (Ctx& c, float size, float decay, float damp, float mix)
    {
        c.set (pid::revSize, size); c.set (pid::revDecay, decay); c.set (pid::revDamp, damp); c.set (pid::revMix, mix);
    }
    void echo (Ctx& c, int time, float fb, bool pp, float mix)
    {
        c.set (pid::dlyTime, (float) time); c.set (pid::dlyFb, fb); c.set (pid::dlyPP, pp ? 1.0f : 0.0f); c.set (pid::dlyMix, mix);
    }
    const BlockDef spaceBlocks[PG::blocksPerModule] = {
        { "Dry", 0, C, [] (Ctx&) {} },
        { "Small Booth", 1, C, [] (Ctx& c) { reverb (c, 15, 0.6f, 50, 15); } },
        { "Concrete Room", 2, 0, [] (Ctx& c) { reverb (c, 40, 1.4f, 40, 20); } },
        { "Slap 1/16", 2, R, [] (Ctx& c) { echo (c, d16, 10, false, 18); } },
        { "Dotted Echo", 2, R, [] (Ctx& c) { echo (c, d8D, 35, true, 22); } },
        { "Room + Slap", 2, 0, [] (Ctx& c) { reverb (c, 30, 1.0f, 45, 15); echo (c, d16, 15, false, 12); } },
        { "Dark Plate", 2, 0, [] (Ctx& c) { reverb (c, 55, 2.5f, 85, 25); } },
        { "Bright Air", 2, 0, [] (Ctx& c) { reverb (c, 60, 2.0f, 10, 22); } },
        { "Bunker Hall", 3, W, [] (Ctx& c) { reverb (c, 75, 4.0f, 45, 30); } },
        { "Ping-Pong 1/8", 3, R, [] (Ctx& c) { echo (c, d8, 45, true, 28); } },
        { "Triplet Echo", 3, R, [] (Ctx& c) { echo (c, d8T, 40, true, 25); } },
        { "Hall + Dotted", 3, W, [] (Ctx& c) { reverb (c, 60, 3.0f, 40, 22); echo (c, d8D, 35, true, 18); } },
        { "Echo Chamber", 3, 0, [] (Ctx& c) { echo (c, d4, 45, false, 22); reverb (c, 45, 2.0f, 45, 18); } },
        { "Silo", 4, W, [] (Ctx& c) { reverb (c, 90, 7.0f, 65, 38); } },
        { "Dub Throw", 4, W, [] (Ctx& c) { echo (c, d4D, 65, true, 30); reverb (c, 50, 2.5f, 50, 12); } },
        { "Long Tunnel", 4, W, [] (Ctx& c) { echo (c, d2, 55, true, 28); reverb (c, 70, 5.0f, 45, 25); } },
        { "Cathedral", 5, W, [] (Ctx& c) { reverb (c, 100, 12.0f, 40, 45); } },
        { "Endless", 5, W, [] (Ctx& c) { reverb (c, 100, 20.0f, 55, 55); } },
    };

    const BlockDef* blockTables[PG::numModules] = { slicerBlocks, pitchBlocks, timeBlocks, grainBlocks, spaceBlocks };

    // which module defines the identity of a character, and which ones support it
    struct CharacterDef { int focus; int secondary[2]; uint32_t focusTagsRequired; uint32_t focusTagsExcluded; };
    const CharacterDef characterDefs[PG::cSurprise] = {
        { PG::mSlicer, { PG::mSpace, PG::mPitch }, 0, D | MU },          // Shuffle
        { PG::mPitch,  { PG::mSpace, PG::mGrain }, M, 0 },               // Melodic
        { PG::mSlicer, { PG::mSpace, PG::mTime },  R, 0 },               // Rhythm
        { PG::mTime,   { PG::mSlicer, PG::mSpace }, 0, 0 },              // Tape & Time
        { PG::mGrain,  { PG::mSpace, PG::mPitch }, 0, 0 },               // Texture
        { PG::mSpace,  { PG::mGrain, PG::mTime },  0, 0 },               // Space
    };

    const char* adjectives[] = { "Grey", "Raw", "Wet", "Cold", "Heavy", "Silent", "Rusty", "Hollow", "Dense", "Pale",
                                 "Low", "Deep", "Burnt", "Sharp", "Slow", "Dusty", "Iron", "Cast", "Bare", "Night" };
    const char* nouns[] = { "Silo", "Rebar", "Slab", "Pylon", "Bunker", "Tower", "Gantry", "Kiln", "Crane", "Vault",
                            "Shaft", "Ramp", "Dam", "Pier", "Beam", "Foundry", "Hangar", "Depot", "Turbine", "Arch" };

    /** Continuous parameters that get a little variation (+-12 %). */
    constexpr int variedParams[] = { pid::slcXfade, pid::timStopDur,
                                     pid::grnSize, pid::grnDensity, pid::grnPosJit, pid::grnSpread, pid::grnMix,
                                     pid::revSize, pid::revDecay, pid::revDamp, pid::revMix, pid::dlyFb, pid::dlyMix };
}

//==============================================================================
PresetGenerator::PresetGenerator (BetonProcessor& p) : proc (p)
{
    seeder.seed ((uint64_t) juce::Time::getHighResolutionTicks() ^ 0xB37A0F17ull);
}

bool PresetGenerator::belongsTo (int module, int i) noexcept
{
    if (pid::isStepParam (i))
    {
        const int f = pid::fieldOf (i);
        switch (module)
        {
            case mSlicer: return f == pid::fSlice || f == pid::fRev || f == pid::fRep || f == pid::fMute;
            case mPitch:  return f == pid::fPitch;
            case mTime:   return f == pid::fStop;
            default:      return false;
        }
    }
    switch (module)
    {
        case mSlicer: return i == pid::slcOn || i == pid::slcBars || i == pid::slcSteps || i == pid::slcXfade;
        case mPitch:  return i == pid::pitOn || i == pid::pitMode;   // key + scale are the user's
        case mTime:   return i >= pid::timOn && i <= pid::timStopDur && i != pid::timStop;
        case mGrain:  return i >= pid::grnOn && i <= pid::grnQuant;
        case mSpace:  return i >= pid::spcOn && i <= pid::dlyMix;
        default:      return false;
    }
}

const char* PresetGenerator::moduleName (int m)
{
    static const char* names[] = { "SLICER", "PITCH", "TIME", "GRAIN", "SPACE" };
    return names[juce::jlimit (0, numModules - 1, m)];
}

const char* PresetGenerator::characterName (int c)
{
    static const char* names[] = { "SHUFFLE", "MELODIC", "RHYTHM", "TAPE & TIME", "TEXTURE", "SPACE", "SURPRISE" };
    return names[juce::jlimit (0, numCharacters - 1, c)];
}

const char* PresetGenerator::blockName (int m, int b)  { return blockTables[juce::jlimit (0, numModules - 1, m)][juce::jlimit (0, blocksPerModule - 1, b)].name; }
int PresetGenerator::blockEnergy (int m, int b)        { return blockTables[juce::jlimit (0, numModules - 1, m)][juce::jlimit (0, blocksPerModule - 1, b)].energy; }
uint32_t PresetGenerator::blockTags (int m, int b)     { return blockTables[juce::jlimit (0, numModules - 1, m)][juce::jlimit (0, blocksPerModule - 1, b)].tags; }

//==============================================================================
PresetGenerator::Result PresetGenerator::build (const Values& current, const Values& defaults,
                                                const Settings& s, uint64_t seed) const
{
    dsp::Rng rng;
    rng.seed (seed);
    const float w = juce::jlimit (0.0f, 1.0f, s.wildness);

    int character = s.character;
    if (character < 0 || character >= cSurprise)
        character = rng.range (cSurprise);
    const auto& cd = characterDefs[character];

    // ---- 1. energy ranges per module (focus / secondary / rest)
    struct Range { int lo, hi; };
    std::array<Range, numModules> ranges {};
    const int restHi = w > 0.6f ? 1 : 0;
    for (auto& r : ranges) r = { 0, restHi };
    ranges[(size_t) cd.focus] = { w > 0.33f ? 3 : 2, 3 + juce::roundToInt (2.0f * w) };
    const int numSecondary = 1 + (rng.uni() < w ? 1 : 0);
    for (int k = 0; k < numSecondary; ++k)
        ranges[(size_t) cd.secondary[k]] = { 1, 2 + juce::roundToInt (w) };
    const int budget = 6 + juce::roundToInt (8.0f * w);

    auto candidates = [&] (int module, Range r, bool focus)
    {
        std::vector<int> c;
        for (int widen = 0; widen < 4 && c.empty(); ++widen)
            for (int b = 0; b < blocksPerModule; ++b)
            {
                const auto& def = blockTables[module][b];
                if (def.energy < r.lo - widen || def.energy > r.hi + widen) continue;
                if (focus && cd.focusTagsRequired != 0 && (def.tags & cd.focusTagsRequired) == 0) continue;
                if (focus && (def.tags & cd.focusTagsExcluded) != 0) continue;
                c.push_back (b);
            }
        return c;
    };

    // ---- 2. pick blocks until the combination passes all rules
    std::array<int, numModules> pick {};
    auto key = [&] { uint64_t k = 0; for (int b : pick) k = k * 32 + (uint64_t) (b + 1); return k; };
    auto passes = [&] (bool checkRecent)
    {
        auto e = [&] (int m) { return pick[(size_t) m] < 0 ? 2 : blockEnergy (m, pick[(size_t) m]); };
        auto t = [&] (int m) { return pick[(size_t) m] < 0 ? 0u : blockTags (m, pick[(size_t) m]); };
        int total = 0;
        for (int m = 0; m < numModules; ++m) total += pick[(size_t) m] < 0 ? 0 : e (m);
        if (total > budget) return false;
        if ((t (mTime) & tHalf) && (t (mSlicer) & tDense)) return false;                     // only one time distortion
        if (e (mPitch) >= 4 && e (mSlicer) > 2) return false;                                // melody must stay recognisable
        if (e (mSlicer) >= 4 && e (mPitch) > 2) return false;
        if ((t (mTime) & (tHalf | tLow)) && ! (t (mTime) & tLock) && (t (mPitch) & tLow)) return false;   // not twice as low
        if ((t (mTime) & tLow) && (t (mPitch) & tLow)) return false;
        if (e (mGrain) >= 5 && e (mSpace) >= 4) return false;                                // not two walls of wet sound
        if (e (mSpace) >= 5 && e (mGrain) >= 4) return false;
        if (checkRecent)
            for (auto k : recentKeys) if (k == key()) return false;
        return true;
    };

    for (int attempt = 0; attempt < 400; ++attempt)
    {
        for (int m = 0; m < numModules; ++m)
        {
            if (s.locks[(size_t) m]) { pick[(size_t) m] = -1; continue; }
            const auto c = candidates (m, ranges[(size_t) m], m == cd.focus);
            pick[(size_t) m] = c.empty() ? 0 : c[(size_t) rng.range ((int) c.size())];
        }
        if (passes (attempt < 300))
            break;
    }

    // ---- 3. build the values: locked modules keep their state, the rest starts from defaults
    Result res;
    res.blocks = pick;
    res.focus = cd.focus;
    Values v = current;
    for (int i = 0; i < pid::numParams; ++i)
    {
        bool owned = false;
        for (int m = 0; m < numModules; ++m)
            if (! s.locks[(size_t) m] && belongsTo (m, i)) owned = true;
        if (owned) v[(size_t) i] = defaults[(size_t) i];
    }
    v[(size_t) pid::dryWet] = 100.0f;

    Ctx ctx { v, rng };
    ctx.n = choices::stepsValue ((int) std::lround (v[(size_t) pid::slcSteps]));
    for (int m = 0; m < numModules; ++m)
    {
        if (pick[(size_t) m] < 0) continue;
        if (m == mSlicer) ctx.n = choices::stepsValue ((int) std::lround (v[(size_t) pid::slcSteps]));
        blockTables[m][pick[(size_t) m]].apply (ctx);
        if (m == mSlicer) ctx.n = choices::stepsValue ((int) std::lround (v[(size_t) pid::slcSteps]));
    }
    const int n = ctx.n;

    // ---- 4. variation: every result is unique, patterns stay musical
    for (int i : variedParams)
    {
        bool mine = false;
        for (int m = 0; m < numModules; ++m)
            if (pick[(size_t) m] > 0 && belongsTo (m, i)) mine = true;
        if (mine && v[(size_t) i] > 0.0f)
            v[(size_t) i] *= 1.0f + 0.12f * rng.bi();
    }
    if (pick[mTime] > 0 && std::abs (v[(size_t) pid::timStretch] - 1.0f) > 0.01f)
        v[(size_t) pid::timStretch] = juce::jlimit (0.5f, 2.0f, v[(size_t) pid::timStretch] * (1.0f + 0.04f * rng.bi()));
    if (pick[mSlicer] > 0 && rng.uni() < 0.35f)
    {
        // swap two slices inside the pattern
        const int a = rng.range (n), b = rng.range (n);
        for (int s0 = 0; s0 < pid::maxSteps; s0 += n)
            if (s0 + a < pid::maxSteps && s0 + b < pid::maxSteps)
                std::swap (v[(size_t) pid::step (s0 + a, pid::fSlice)], v[(size_t) pid::step (s0 + b, pid::fSlice)]);
    }
    if (pick[mPitch] > 1 && rng.uni() < 0.35f)
    {
        // rotate the melody by one step
        std::vector<float> pv ((size_t) n);
        for (int k = 0; k < n; ++k) pv[(size_t) k] = v[(size_t) pid::step (k, pid::fPitch)];
        for (int s0 = 0; s0 < pid::maxSteps; ++s0)
            v[(size_t) pid::step (s0, pid::fPitch)] = pv[(size_t) ((s0 % n + 1) % n)];
    }

    // ---- 5. balancing rules
    // tape stops never sit on muted steps
    for (int s0 = 0; s0 < pid::maxSteps; ++s0)
    {
        if (v[(size_t) pid::step (s0, pid::fStop)] < 0.5f || v[(size_t) pid::step (s0, pid::fMute)] < 0.5f) continue;
        v[(size_t) pid::step (s0, pid::fStop)] = 0.0f;
        for (int k = 1; k < n; ++k)
        {
            const int t = (s0 / n) * n + (s0 % n + k) % n;
            if (t < pid::maxSteps && v[(size_t) pid::step (t, pid::fMute)] < 0.5f) { v[(size_t) pid::step (t, pid::fStop)] = 1.0f; break; }
        }
    }
    // effect sum: the original material stays audible
    {
        float& gm = v[(size_t) pid::grnMix];
        float& rm = v[(size_t) pid::revMix];
        float& dm = v[(size_t) pid::dlyMix];
        const float total = gm + rm + dm, limit = 110.0f;
        if (total > limit)
        {
            const bool grainFocus = cd.focus == mGrain, spaceFocus = cd.focus == mSpace;
            const float keep = grainFocus ? gm : (spaceFocus ? rm + dm : 0.0f);
            const float scale = juce::jmax (0.2f, (limit - keep) / juce::jmax (1.0f, total - keep));
            if (! grainFocus) gm *= scale;
            if (! spaceFocus) { rm *= scale; dm *= scale; }
        }
    }
    // no feedback mush under long reverbs
    if (v[(size_t) pid::revDecay] > 8.0f)
        v[(size_t) pid::dlyFb] = juce::jmin (v[(size_t) pid::dlyFb], 45.0f);

    // ---- 6. name
    res.name = juce::String (adjectives[rng.range ((int) std::size (adjectives))]) + " "
             + nouns[rng.range ((int) std::size (nouns))] + " "
             + juce::String (1 + rng.range (99)).paddedLeft ('0', 2);
    res.values = v;
    return res;
}

//==============================================================================
PresetGenerator::Values PresetGenerator::readCurrent() const
{
    Values v {};
    for (int i = 0; i < pid::numParams; ++i)
    {
        auto* p = proc.param (i);
        v[(size_t) i] = p->convertFrom0to1 (p->getValue());
    }
    return v;
}

PresetGenerator::Values PresetGenerator::readDefaults() const
{
    Values v {};
    for (int i = 0; i < pid::numParams; ++i)
    {
        auto* p = proc.param (i);
        v[(size_t) i] = p->convertFrom0to1 (p->getDefaultValue());
    }
    return v;
}

void PresetGenerator::applyValues (const Values& v, const juce::String& name)
{
    for (int i = 0; i < pid::numParams; ++i)
    {
        if (i == pid::masterBypass || i == pid::rndTrigger || i == pid::pitKey || i == pid::pitScale || i == pid::outGain)
            continue;
        auto* p = proc.param (i);
        const float norm = p->convertTo0to1 (v[(size_t) i]);
        if (std::abs (p->getValue() - norm) > 1.0e-6f)
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (norm);
            p->endChangeGesture();
        }
    }
    proc.presets.setCurrentName (name + " *");
}

void PresetGenerator::generate()
{
    auto current = readCurrent();
    // macros go back to their standard layout and zero position
    for (int m = 0; m < 4; ++m)
        current[(size_t) (pid::macro1 + m)] = 0.0f;
    auto result = build (current, readDefaults(), settings, ((uint64_t) seeder.next() << 32) ^ seeder.next());

    proc.presets.applyDefaultMacros();
    applyValues (result.values, result.name);

    for (int m = 0; m < numModules; ++m)
        if (result.blocks[(size_t) m] >= 0)
            currentBlocks[(size_t) m] = result.blocks[(size_t) m];
    result.blocks = currentBlocks;

    uint64_t k = 0;
    for (int b : result.blocks) k = k * 32 + (uint64_t) (b + 1);
    recentKeys.push_back (k);
    if (recentKeys.size() > 16) recentKeys.erase (recentKeys.begin());

    // history: drop everything after the current position, then append
    if (historyPos + 1 < (int) history.size())
        history.erase (history.begin() + historyPos + 1, history.end());
    history.push_back (result);
    if (history.size() > 16) history.erase (history.begin());
    historyPos = (int) history.size() - 1;
}

void PresetGenerator::applyBlock (int module, int block)
{
    if (module < 0 || module >= numModules || block < 0 || block >= blocksPerModule)
        return;
    auto v = readCurrent();
    const auto defaults = readDefaults();
    for (int i = 0; i < pid::numParams; ++i)
        if (belongsTo (module, i))
            v[(size_t) i] = defaults[(size_t) i];
    dsp::Rng rng;
    rng.seed (seeder.next() | 1u);
    Ctx ctx { v, rng };
    ctx.n = choices::stepsValue ((int) std::lround (v[(size_t) pid::slcSteps]));
    blockTables[module][block].apply (ctx);
    currentBlocks[(size_t) module] = block;
    applyValues (v, proc.presets.getCurrentName().upToFirstOccurrenceOf (" *", false, false));
}

void PresetGenerator::goBack()
{
    if (! canGoBack()) return;
    --historyPos;
    currentBlocks = history[(size_t) historyPos].blocks;
    proc.presets.applyDefaultMacros();
    applyValues (history[(size_t) historyPos].values, history[(size_t) historyPos].name);
}

void PresetGenerator::goForward()
{
    if (! canGoForward()) return;
    ++historyPos;
    currentBlocks = history[(size_t) historyPos].blocks;
    proc.presets.applyDefaultMacros();
    applyValues (history[(size_t) historyPos].values, history[(size_t) historyPos].name);
}

juce::String PresetGenerator::getRecipeText() const
{
    juce::StringArray parts;
    for (int m = 0; m < numModules; ++m)
        parts.add (juce::String (moduleName (m)) + " " + (currentBlocks[(size_t) m] >= 0 ? blockName (m, currentBlocks[(size_t) m]) : "-"));
    return parts.joinIntoString ("  /  ");
}

juce::ValueTree PresetGenerator::toValueTree() const
{
    juce::ValueTree t ("GENERATOR");
    t.setProperty ("character", settings.character, nullptr);
    t.setProperty ("wildness", settings.wildness, nullptr);
    int mask = 0;
    for (int m = 0; m < numModules; ++m) if (settings.locks[(size_t) m]) mask |= 1 << m;
    t.setProperty ("locks", mask, nullptr);
    return t;
}

void PresetGenerator::fromValueTree (const juce::ValueTree& t)
{
    if (! t.isValid()) return;
    settings.character = juce::jlimit (0, numCharacters - 1, (int) t.getProperty ("character", cSurprise));
    settings.wildness = juce::jlimit (0.0f, 1.0f, (float) t.getProperty ("wildness", 0.5f));
    const int mask = t.getProperty ("locks", 0);
    for (int m = 0; m < numModules; ++m) settings.locks[(size_t) m] = (mask >> m) & 1;
}
} // namespace beton
