#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Textures.h"

namespace beton::gui
{
namespace colours
{
    const juce::Colour signalRed   { 0xffb22222 };
    const juce::Colour ochre       { 0xffb8902e };   // aged mustard / ochre
    const juce::Colour ochreLight  { 0xffd9b24a };
    const juce::Colour black       { 0xff141414 };
    const juce::Colour ink         { 0xff1d1c1a };
    const juce::Colour paint       { 0xffe6e0d2 };   // aged white stencil paint
    const juce::Colour steel       { 0xffa9a8a0 };
    const juce::Colour steelDark   { 0xff6d6c66 };
    const juce::Colour lampOff     { 0xff3a2a22 };
}

/** Fonts (SIL Open Font License, embedded):
    - Russo One: constructivist grotesque, used for all labels (stencil bridges cut at runtime)
    - Black Ops One: stencil, used for the logo and numerals */
class BetonLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BetonLookAndFeel();

    static BetonLookAndFeel* of (juce::Component& c) { return dynamic_cast<BetonLookAndFeel*> (&c.getLookAndFeel()); }

    juce::Font grotesk (float height) const;
    juce::Font stencilFont (float height) const;

    const Textures& textures() const noexcept { return *tex; }

    // ---- selectable looks: every design element has variants A-D
    enum StyleElement { stConcrete = 0, stKnob, stToggle, stKey, stLamp, stPlate, stCounter, stVU, stLogo, stLettering,
                        numStyleElements };
    static constexpr int numVariants = 4;
    static const char* elementName (int element);
    static const char* variantName (int element, int variant);
    void setStyle (int element, int variant) noexcept { styles[(size_t) element] = juce::jlimit (0, numVariants - 1, variant); }
    int  getStyle (int element) const noexcept        { return styles[(size_t) element]; }
    const juce::Image& wallImage() const { return tex->wall (getStyle (stConcrete)); }
    const juce::Image& slabImage() const { return tex->slab (getStyle (stConcrete)); }

    // ---- drawing helpers shared by the widgets
    /** Text with stencil bridges cut through closed counters, painted and worn. */
    void drawStencilText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
                          float height, juce::Colour colour, juce::Justification just,
                          bool cut = true, float wear = 0.35f, bool useStencilFont = false) const;
    void drawScrew (juce::Graphics& g, juce::Point<float> c, float r, float angle) const;
    void drawRivet (juce::Graphics& g, juce::Point<float> c, float r) const;
    void drawLamp (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour on, float brightness) const;
    void drawRecess (juce::Graphics& g, juce::Rectangle<float> r, float depth) const;
    void drawRaised (juce::Graphics& g, juce::Rectangle<float> r, float height) const;
    void drawMetal (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour base) const;
    void drawNameplate (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& small,
                        const juce::String& title) const;

    // ---- LookAndFeel overrides
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float sliderPos, float minPos,
                           float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                            const juce::String& shortcutKeyText, const juce::Drawable* icon,
                            const juce::Colour* textColour) override;
    juce::Font getPopupMenuFont() override;
    void drawPopupMenuSectionHeader (juce::Graphics&, const juce::Rectangle<int>&, const juce::String&) override;

    void drawBubble (juce::Graphics&, juce::BubbleComponent&, const juce::Point<float>& tip,
                     const juce::Rectangle<float>& body) override;
    juce::Font getSliderPopupFont (juce::Slider&) override;
    int getSliderPopupPlacement (juce::Slider&) override;

    void drawCallOutBoxBackground (juce::CallOutBox&, juce::Graphics&, const juce::Path&, juce::Image&) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowFont() override;

private:
    void drawKnobBody (juce::Graphics&, juce::Point<float> c, float knobR, float angle, bool small) const;

    void drawSwitchLever (juce::Graphics&, juce::Rectangle<float> plate, float lever, bool on) const;
    std::array<int, numStyleElements> styles {};
    juce::Typeface::Ptr russo, blackOps;
    juce::SharedResourcePointer<Textures> tex;
};
} // namespace beton::gui
