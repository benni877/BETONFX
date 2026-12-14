#include "Macros.h"

namespace beton
{
MacroManager::MacroManager() = default;

bool MacroManager::isAssignable (int i) noexcept
{
    if (i < 0 || i >= pid::numParams) return false;
    switch (i)
    {
        case pid::masterBypass: case pid::rndTrigger:
        case pid::macro1: case pid::macro2: case pid::macro3: case pid::macro4:
            return false;
        default:
            return true;
    }
}

void MacroManager::setSlot (int macro, int slot, int targetIndex, float depth)
{
    if (macro < 0 || macro >= numMacros || slot < 0 || slot >= slotsPerMacro)
        return;
    auto& s = slots[(size_t) idx (macro, slot)];
    s.target.store (isAssignable (targetIndex) ? targetIndex : -1);
    s.depth.store (juce::jlimit (-1.0f, 1.0f, depth));
    sendChangeMessage();
}

void MacroManager::clearAll()
{
    for (auto& s : slots) { s.target.store (-1); s.depth.store (0.5f); }
    sendChangeMessage();
}

void MacroManager::apply (float* normalised, const float* macroValues) const noexcept
{
    for (int m = 0; m < numMacros; ++m)
    {
        const float mv = macroValues[m];
        for (int s = 0; s < slotsPerMacro; ++s)
        {
            const auto& slot = slots[(size_t) idx (m, s)];
            const int target = slot.target.load (std::memory_order_relaxed);
            if (target < 0 || target >= pid::numParams) continue;
            normalised[target] += mv * slot.depth.load (std::memory_order_relaxed);
        }
    }
}

juce::ValueTree MacroManager::toValueTree() const
{
    juce::ValueTree tree (treeType);
    for (int m = 0; m < numMacros; ++m)
        for (int s = 0; s < slotsPerMacro; ++s)
        {
            const int target = getTarget (m, s);
            if (target < 0) continue;
            juce::ValueTree slot ("SLOT");
            slot.setProperty ("macro", m, nullptr);
            slot.setProperty ("slot", s, nullptr);
            slot.setProperty ("target", pid::id (target), nullptr);
            slot.setProperty ("depth", getDepth (m, s), nullptr);
            tree.appendChild (slot, nullptr);
        }
    return tree;
}

void MacroManager::fromValueTree (const juce::ValueTree& tree)
{
    for (auto& s : slots) { s.target.store (-1); s.depth.store (0.5f); }
    if (tree.isValid())
        for (const auto& slot : tree)
        {
            const int m = slot.getProperty ("macro", -1);
            const int s = slot.getProperty ("slot", -1);
            if (m < 0 || m >= numMacros || s < 0 || s >= slotsPerMacro) continue;
            const int target = pid::indexOf (slot.getProperty ("target").toString());
            auto& dst = slots[(size_t) idx (m, s)];
            dst.target.store (isAssignable (target) ? target : -1);
            dst.depth.store (juce::jlimit (-1.0f, 1.0f, (float) slot.getProperty ("depth", 0.5f)));
        }
    sendChangeMessage();
}
} // namespace beton
