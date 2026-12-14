#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "dsp/Common.h"

namespace beton
{
class BetonProcessor;

/**
    Preset generator: builds new presets by combining hand-made building blocks
    ("module presets", 18 per module) instead of rolling single parameters.

    - A character (Shuffle, Melodic, Rhythm, Tape & Time, Texture, Space, Surprise)
      picks a focus module that gets a strong block; 1-2 secondary modules get
      medium blocks, the rest stays subtle.
    - WILDNESS shifts the energy ranges and the total energy budget.
    - Compatibility rules reject combinations that destroy each other; a
      post-pass balances effect mixes and moves tape stops off muted steps.
    - Small variations (+-12 %) make every result unique; key and scale are never touched.

    Everything here runs on the message thread.
*/
class PresetGenerator
{
public:
    enum Module { mSlicer = 0, mPitch, mTime, mGrain, mSpace, numModules };
    enum Character { cShuffle = 0, cMelodic, cRhythm, cTape, cTexture, cSpace, cSurprise, numCharacters };
    static constexpr int blocksPerModule = 18;

    using Values = std::array<float, (size_t) pid::numParams>;

    struct Settings
    {
        int character = cSurprise;
        float wildness = 0.5f;
        std::array<bool, numModules> locks {};
    };

    struct Result
    {
        juce::String name;
        std::array<int, numModules> blocks {};   // -1 = module kept (locked)
        Values values {};
        int focus = 0;
    };

    explicit PresetGenerator (BetonProcessor& p);

    Settings settings;

    /** Fixes the random sequence (tests and demo renders). */
    void setSeed (uint64_t s) noexcept { seeder.seed (s); }

    /** Builds a new preset from the current state and applies it. */
    void generate();

    /** Applies one building block to its module (manual choice from the module's nameplate). */
    void applyBlock (int module, int block);

    // history of generated presets (up to 16)
    bool canGoBack() const noexcept    { return historyPos > 0; }
    bool canGoForward() const noexcept { return historyPos + 1 < (int) history.size(); }
    void goBack();
    void goForward();
    int getHistoryPosition() const noexcept { return historyPos; }
    int getHistorySize() const noexcept     { return (int) history.size(); }

    /** "SLICER Skip Three  ·  PITCH Pendulum  ·  ..." for the last result. */
    juce::String getRecipeText() const;
    int getCurrentBlock (int module) const noexcept { return currentBlocks[(size_t) module]; }

    // ---- pure functions (also used by the tests)
    Result build (const Values& current, const Values& defaults, const Settings& s, uint64_t seed) const;
    static bool belongsTo (int module, int paramIndex) noexcept;
    static const char* moduleName (int module);
    static const char* characterName (int character);
    static const char* blockName (int module, int block);
    static int blockEnergy (int module, int block);
    static uint32_t blockTags (int module, int block);

    enum Tags : uint32_t
    {
        tRhythmic = 1u << 0, tMelodic = 1u << 1, tDense = 1u << 2, tHalf = 1u << 3, tLock = 1u << 4,
        tLow = 1u << 5, tMutes = 1u << 6, tStops = 1u << 7, tWet = 1u << 8, tGlitch = 1u << 9, tCalm = 1u << 10
    };

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree&);

private:
    Values readCurrent() const;
    Values readDefaults() const;
    void applyValues (const Values& v, const juce::String& name);

    BetonProcessor& proc;
    std::vector<Result> history;
    int historyPos = -1;
    std::array<int, numModules> currentBlocks { -1, -1, -1, -1, -1 };
    std::vector<uint64_t> recentKeys;
    dsp::Rng seeder;
};
} // namespace beton
