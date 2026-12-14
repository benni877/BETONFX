#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace beton::gui
{
/** Procedurally generated surfaces (no image files needed):
    - board-formed concrete with formwork joints, tie holes, bug holes, pour marks
    - a tileable "grime" pattern used to wear painted stencil lettering
    Generated once and shared by all open editors. */
class Textures
{
public:
    Textures();

    static constexpr int baseWidth = 1280;
    static constexpr int baseHeight = 800;
    static constexpr float resolution = 1.5f;   // texture pixels per base pixel

    const juce::Image& wall() const noexcept     { return wallImage; }   // background
    const juce::Image& slab() const noexcept     { return slabImage; }   // module blocks (lighter cast)
    const juce::Image& grime() const noexcept    { return grimeImage; }  // tileable, with alpha

    /** Draws the part of a texture that lies under 'areaInEditor' into 'dest'. */
    static void drawRegion (juce::Graphics& g, const juce::Image& tex, juce::Rectangle<float> dest,
                            juce::Rectangle<float> areaInEditor, float opacity = 1.0f);

private:
    juce::Image wallImage, slabImage, grimeImage;
};
} // namespace beton::gui
