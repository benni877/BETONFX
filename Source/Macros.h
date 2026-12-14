#pragma once

#include "Parameters.h"
#include <atomic>

namespace beton
{
/**
    4 macro knobs, each with up to 4 freely assignable targets. A target receives
    (macro value * depth) as an offset on top of its own (normalised) value.
    The assignments live in atomics so the audio thread reads them lock-free;
    they are stored in the plugin state and in presets.
*/
class MacroManager : public juce::ChangeBroadcaster
{
public:
    static constexpr int numMacros = 4;
    static constexpr int slotsPerMacro = 4;
    static constexpr int numSlots = numMacros * slotsPerMacro;

    MacroManager();

    void setSlot (int macro, int slot, int targetIndex, float depth);
    int  getTarget (int macro, int slot) const noexcept { return slots[(size_t) idx (macro, slot)].target.load(); }
    float getDepth (int macro, int slot) const noexcept { return slots[(size_t) idx (macro, slot)].depth.load(); }
    void clearAll();

    /** Is this parameter driven by any macro slot? */
    bool isTarget (int paramIndex) const noexcept
    {
        for (const auto& s : slots)
            if (s.target.load (std::memory_order_relaxed) == paramIndex) return true;
        return false;
    }

    /** Can a parameter be used as a macro target? */
    static bool isAssignable (int paramIndex) noexcept;

    /** Audio thread: add macro offsets to normalised values. */
    void apply (float* normalised, const float* macroValues) const noexcept;

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree& tree);

    static inline const juce::Identifier treeType { "MACROS" };

private:
    static int idx (int m, int s) noexcept { return m * slotsPerMacro + s; }

    struct Slot { std::atomic<int> target { -1 }; std::atomic<float> depth { 0.5f }; };
    std::array<Slot, numSlots> slots;
};
} // namespace beton
