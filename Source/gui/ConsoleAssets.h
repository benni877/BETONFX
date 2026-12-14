#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <map>

namespace beton::gui
{
/**
    The pre-rendered layers of the console (made by tools/ui from the design renderer):

    - bg:        the finished panel with every dynamic part left out (knobs, lit keys, screens, needles, text)
    - lit:       keys, rockers and lamps in their lit state, stacked in one atlas
    - glass:     for every glass area two maps A and M; the finished pixel is A + content * M
                 (glass reflection, light flash, vignette, film look and dust all live in A and M)
    - sprites:   knob filmstrips, tape reels, VU faces, window backgrounds, step keys

    Everything is at 2x the 100 % layout (asset pixels).
*/
struct ConsoleAssets
{
    ConsoleAssets();

    juce::Image bg, lit, knobBig, knobSmall, reelFull, reelEmpty;
    juce::Image vuFace[2];
    juce::Image stepKeys[3];                       // 8, 16, 32 steps; each: off / red / amber stacked
    std::map<juce::String, juce::Image> windowBase;

    struct Glass { juce::Image a, m; juce::Rectangle<int> area; };   // area in asset pixels
    std::map<juce::String, Glass> glass;

    juce::Typeface::Ptr bold, semiBold, medium, mono;

    /** Font whose em size is px (matches the renderer, which sizes fonts by em). */
    static juce::Font font (juce::Typeface::Ptr t, float px, float extraKerning = 0.0f);

    static constexpr int knobFrames = 101, reelFrames = 24;
    static constexpr int knobBigFrame = 120, knobSmallFrame = 80, reelFrame = 148;   // square frame sizes (asset px)

    static juce::Image load (const juce::String& filename);
};
} // namespace beton::gui
