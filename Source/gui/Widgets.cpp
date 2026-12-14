#include "Widgets.h"
#include "PluginProcessor.h"

namespace beton::gui
{
using namespace juce;

//==============================================================================
Knob::Knob (BetonProcessor& p, int index, const String& cyrillic, const String& latin, bool small)
    : param (*p.param (index)), cyr (cyrillic), lat (latin), isSmall (small)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (small ? 160 : 220);
    slider.setPopupDisplayEnabled (false, false, nullptr);
    if (small) slider.getProperties().set ("style", "small");
    slider.addMouseListener (this, false);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
    attachment = std::make_unique<SliderParameterAttachment> (param, slider);
    slider.setDoubleClickReturnValue (true, param.convertFrom0to1 (param.getDefaultValue()));
    setTitle (latin);
    slider.setTitle (latin);
}

Knob::~Knob() { slider.removeMouseListener (this); }

void Knob::resized()
{
    auto r = getLocalBounds();
    const int labelH = isSmall ? 22 : 28;
    r.removeFromBottom (labelH);
    const int s = jmin (r.getWidth(), r.getHeight());
    slider.setBounds (r.withSizeKeepingCentre (s, s));
}

void Knob::paint (Graphics& g)
{
    auto* lf = BetonLookAndFeel::of (*this);
    if (lf == nullptr) return;
    auto r = getLocalBounds().toFloat();
    auto labels = r.removeFromBottom (isSmall ? 22.0f : 28.0f);
    const float h1 = isSmall ? 10.0f : 11.5f;
    lf->drawStencilText (g, cyr, labels.removeFromTop (labels.getHeight() * 0.55f), h1,
                         colours::black.withAlpha (0.9f), Justification::centredBottom, true, 0.3f);

    const bool showValue = slider.isMouseOverOrDragging();
    if (showValue)
    {
        const auto txt = param.getCurrentValueAsText();
        g.setFont (lf->grotesk (isSmall ? 9.5f : 10.5f));
        const float w = jmin (labels.getWidth(), GlyphArrangement::getStringWidth (g.getCurrentFont(), txt) + 10.0f);
        auto plate = labels.withSizeKeepingCentre (w, labels.getHeight());
        g.setColour (colours::ink);
        g.fillRect (plate);
        g.setColour (colours::ochreLight);
        g.drawFittedText (txt, plate.toNearestInt(), Justification::centred, 1, 0.6f);
    }
    else
    {
        g.setFont (lf->grotesk (isSmall ? 8.5f : 9.5f));
        g.setColour (colours::black.withAlpha (0.65f));
        g.drawFittedText (lat, labels.toNearestInt(), Justification::centredTop, 1, 0.6f);
    }
}

//==============================================================================
Switch::Switch (BetonProcessor& p, int index, const String& label, Colour lamp, const String& onText, const String& offText)
{
    setButtonText (label);
    getProperties().set ("style", "switch");
    getProperties().set ("lamp", (int64) lamp.getARGB());
    if (onText.isNotEmpty())  getProperties().set ("onText", onText);
    if (offText.isNotEmpty()) getProperties().set ("offText", offText);
    attachment = std::make_unique<ButtonParameterAttachment> (*p.param (index), *this);
    setTitle (p.param (index)->getName (64));
}

StepKey::StepKey (BetonProcessor& p, int index, Colour lamp)
{
    getProperties().set ("style", "key");
    getProperties().set ("lamp", (int64) lamp.getARGB());
    attachment = std::make_unique<ButtonParameterAttachment> (*p.param (index), *this);
    setTitle (p.param (index)->getName (64));
}

//==============================================================================
ChoiceKeys::ChoiceKeys (BetonProcessor& p, int index, const StringArray& labels, const String& cyrillic, const String& latin)
    : param (*p.param (index)), cyr (cyrillic), lat (latin)
{
    for (int i = 0; i < labels.size(); ++i)
    {
        auto* k = keys.add (new TextButton (labels[i]));
        k->setClickingTogglesState (false);
        k->onClick = [this, i] { attachment->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (k);
    }
    attachment = std::make_unique<ParameterAttachment> (param, [this] (float v) { update (v); });
    attachment->sendInitialUpdate();
}

void ChoiceKeys::update (float value)
{
    const int sel = roundToInt (value);
    for (int i = 0; i < keys.size(); ++i)
        keys[i]->setToggleState (i == sel, dontSendNotification);
}

void ChoiceKeys::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (24);
    const int w = r.getWidth() / jmax (1, keys.size());
    for (auto* k : keys)
        k->setBounds (r.removeFromLeft (w).reduced (2, 0));
}

void ChoiceKeys::paint (Graphics& g)
{
    if (auto* lf = BetonLookAndFeel::of (*this))
    {
        auto top = getLocalBounds().toFloat().removeFromTop (24.0f);
        lf->drawStencilText (g, cyr, top.removeFromTop (13.0f), 11.0f, colours::black.withAlpha (0.9f), Justification::centredLeft, true, 0.3f);
        g.setFont (lf->grotesk (9.0f));
        g.setColour (colours::black.withAlpha (0.65f));
        g.drawText (lat, top.toNearestInt(), Justification::centredLeft);
    }
}

//==============================================================================
CycleKey::CycleKey (BetonProcessor& p, int index, const StringArray& l)
    : param (*p.param (index)), labels (l)
{
    setClickingTogglesState (false);
    attachment = std::make_unique<ParameterAttachment> (param, [this] (float v)
    {
        const int i = roundToInt (v);
        setButtonText (labels[i]);
        setToggleState (i > 0, dontSendNotification);
    });
    onClick = [this]
    {
        const int cur = roundToInt (param.convertFrom0to1 (param.getValue()));
        attachment->setValueAsCompleteGesture ((float) ((cur + 1) % labels.size()));
    };
    attachment->sendInitialUpdate();
    setTitle (param.getName (64));
}

//==============================================================================
MomentaryButton::MomentaryButton (BetonProcessor& p, int index, const String& label)
    : TextButton (label)
{
    getProperties().set ("style", "red");
    attachment = std::make_unique<ParameterAttachment> (*p.param (index), [this] (float v)
    {
        setToggleState (v > 0.5f, dontSendNotification);
    });
    attachment->sendInitialUpdate();
}

void MomentaryButton::buttonStateChanged()
{
    const bool down = isDown();
    if (down != held)
    {
        held = down;
        if (down) attachment->beginGesture();
        attachment->setValueAsPartOfGesture (down ? 1.0f : 0.0f);
        if (! down) attachment->endGesture();
    }
    TextButton::buttonStateChanged();
}

//==============================================================================
Counter::Counter (BetonProcessor& p, int index, bool showSign)
{
    setSliderStyle (Slider::RotaryVerticalDrag);
    setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    setMouseDragSensitivity (showSign ? 260 : 200);
    getProperties().set ("style", "counter");
    getProperties().set ("signed", showSign);
    attachment = std::make_unique<SliderParameterAttachment> (*p.param (index), *this);
    auto* prm = p.param (index);
    setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    setTitle (prm->getName (64));
}

ParamCombo::ParamCombo (BetonProcessor& p, int index, const StringArray& items)
{
    addItemList (items, 1);
    attachment = std::make_unique<ComboBoxParameterAttachment> (*p.param (index), *this);
    setTitle (p.param (index)->getName (64));
}

//==============================================================================
VUMeter::VUMeter (std::atomic<float>* l, const String& cyrillic, const String& latin)
    : levels (l), cyr (cyrillic), lat (latin)
{
    setOpaque (true);
    startTimerHz (30);
}

float VUMeter::vuToPos (float vu) const noexcept
{
    // VU scales are linear in voltage
    const float lo = std::pow (10.0f, -20.0f / 20.0f), hi = std::pow (10.0f, 3.0f / 20.0f);
    return (std::pow (10.0f, vu / 20.0f) - lo) / (hi - lo);
}

void VUMeter::timerCallback()
{
    const float rms = 0.5f * (levels[0].load() + levels[1].load());
    const float db = Decibels::gainToDecibels (rms, -100.0f);
    const float vu = jlimit (-22.0f, 4.0f, db + 18.0f);
    // ~300 ms VU ballistics at 30 fps
    const float coeff = vu > needle ? 0.30f : 0.22f;
    const float before = needle;
    needle += (vu - needle) * coeff;
    peakHold = vu > 0.0f ? 1.0f : jmax (0.0f, peakHold - 0.04f);
    if (std::abs (before - needle) > 0.01f || peakHold > 0.0f)
        repaint();
}

void VUMeter::paint (Graphics& g)
{
    auto* lf = BetonLookAndFeel::of (*this);
    auto r = getLocalBounds().toFloat();

    // black bakelite housing
    g.setColour (Colour (0xff121212));
    g.fillRect (r);
    ColourGradient hg (Colour (0xff3a3936), r.getX(), r.getY(), Colour (0xff0a0a0a), r.getX(), r.getBottom(), false);
    g.setGradientFill (hg);
    g.fillRect (r.reduced (2.0f));
    if (lf != nullptr)
    {
        lf->drawScrew (g, { r.getX() + 7.0f, r.getY() + 7.0f }, 3.2f, 0.4f);
        lf->drawScrew (g, { r.getRight() - 7.0f, r.getY() + 7.0f }, 3.2f, 1.9f);
        lf->drawScrew (g, { r.getX() + 7.0f, r.getBottom() - 7.0f }, 3.2f, 2.6f);
        lf->drawScrew (g, { r.getRight() - 7.0f, r.getBottom() - 7.0f }, 3.2f, 0.9f);
    }

    // aged paper face
    auto face = r.reduced (14.0f, 12.0f);
    ColourGradient fg (Colour (0xffe9dcb4), face.getCentreX(), face.getY() + face.getHeight() * 0.3f,
                       Colour (0xffc8b583), face.getX(), face.getBottom(), true);
    g.setGradientFill (fg);
    g.fillRect (face);
    g.setColour (Colours::black.withAlpha (0.8f));
    g.drawRect (face, 1.0f);

    const Point<float> pivot (face.getCentreX(), face.getBottom() + face.getHeight() * 0.28f);
    const float radius = face.getHeight() * 0.98f;
    const float aMin = -0.80f, aMax = 0.80f;   // radians from vertical
    auto angleOf = [&] (float vu) { return aMin + (aMax - aMin) * vuToPos (vu); };

    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (face.toNearestInt());

        // scale arc
        Path arc;
        arc.addCentredArc (pivot.x, pivot.y, radius * 0.86f, radius * 0.86f, 0.0f, aMin, angleOf (0.0f), true);
        g.setColour (colours::ink);
        g.strokePath (arc, PathStrokeType (1.4f));
        Path red;
        red.addCentredArc (pivot.x, pivot.y, radius * 0.875f, radius * 0.875f, 0.0f, angleOf (0.0f), aMax, true);
        g.setColour (colours::signalRed);
        g.strokePath (red, PathStrokeType (4.0f));

        const int marks[] = { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 };
        for (int m : marks)
        {
            const float a = angleOf ((float) m);
            const Point<float> p1 = pivot.getPointOnCircumference (radius * 0.86f, a);
            const Point<float> p2 = pivot.getPointOnCircumference (radius * (m == 0 || m == -20 ? 0.98f : 0.94f), a);
            g.setColour (m > 0 ? colours::signalRed : colours::ink);
            g.drawLine ({ p1, p2 }, 1.3f);
            const bool labelled = m == -20 || m == -10 || m == -7 || m == -5 || m == -3 || m == 0 || m == 3;
            if (lf != nullptr && labelled)
            {
                const auto tp = pivot.getPointOnCircumference (radius * 1.06f, a);
                g.setFont (lf->grotesk (8.0f));
                const auto txt = (m > 0 ? "+" : "") + String (m);
                g.drawText (txt, Rectangle<float> (24.0f, 10.0f).withCentre (tp).toNearestInt(), Justification::centred);
            }
        }

        if (lf != nullptr)
        {
            g.setColour (colours::ink);
            g.setFont (lf->grotesk (15.0f));
            g.drawText ("VU", face.withTrimmedTop (face.getHeight() * 0.48f).withHeight (18.0f).toNearestInt(), Justification::centred);
            g.setFont (lf->grotesk (8.5f));
            g.drawText (cyr + " / " + lat, face.withTrimmedTop (face.getHeight() * 0.74f).withHeight (12.0f).toNearestInt(), Justification::centred);
        }

        // needle
        const float a = angleOf (jlimit (-21.0f, 3.6f, needle));
        g.setColour (Colours::black.withAlpha (0.25f));
        g.drawLine ({ pivot.translated (2.0f, 1.0f), pivot.getPointOnCircumference (radius * 0.97f, a).translated (2.0f, 1.0f) }, 1.4f);
        g.setColour (colours::black);
        g.drawLine ({ pivot, pivot.getPointOnCircumference (radius * 0.97f, a) }, 1.3f);

        // glass reflection
        ColourGradient gl (Colours::white.withAlpha (0.20f), face.getX(), face.getY(),
                           Colours::white.withAlpha (0.0f), face.getX() + face.getWidth() * 0.5f, face.getY() + face.getHeight() * 0.6f, false);
        g.setGradientFill (gl);
        g.fillRect (face);
    }

    // pivot cover
    auto cover = Rectangle<float> (face.getWidth() * 0.32f, 7.0f).withCentre ({ face.getCentreX(), face.getBottom() - 3.5f });
    g.setColour (Colour (0xff151515));
    g.fillRect (cover);

    // peak lamp
    if (lf != nullptr)
        lf->drawLamp (g, Rectangle<float> (9.0f, 9.0f).withCentre ({ face.getRight() - 9.0f, face.getY() + 9.0f }),
                      colours::signalRed, peakHold > 0.0f);
}

//==============================================================================
ModulePanel::ModulePanel (const String& n, const String& t) : number (n), title (t)
{
    setBufferedToImage (true);
}

void ModulePanel::setBypassSwitch (std::unique_ptr<Switch> s)
{
    onSwitch = std::move (s);
    addAndMakeVisible (*onSwitch);
    resized();
}

void ModulePanel::resized()
{
    if (onSwitch != nullptr)
        onSwitch->setBounds (getWidth() - 74, 8, 54, plateHeight - 4);
}

Rectangle<int> ModulePanel::getContentArea() const
{
    return getLocalBounds().reduced (17, 0).withTrimmedTop (plateHeight + 14).withTrimmedBottom (10);
}

void ModulePanel::paint (Graphics& g)
{
    auto* lf = BetonLookAndFeel::of (*this);
    if (lf == nullptr) return;
    auto r = getLocalBounds().toFloat();

    // groove in the wall around the block
    g.setColour (Colour (0xff2a2826));
    g.fillRect (r);

    // the block: a different, smoother pour of concrete
    auto block = r.reduced (3.0f);
    Textures::drawRegion (g, lf->textures().slab(), block, block + getPosition().toFloat());
    g.setColour (Colours::black.withAlpha (0.07f));
    g.fillRect (block);
    lf->drawRecess (g, block, 7.0f);

    // screws in the corners
    const float sr = 4.5f;
    const float inset = 9.5f;
    Random rng ((int64) (getX() * 13 + getY()));
    lf->drawScrew (g, { block.getX() + inset, block.getBottom() - inset }, sr, rng.nextFloat() * 3.0f);
    lf->drawScrew (g, { block.getRight() - inset, block.getBottom() - inset }, sr, rng.nextFloat() * 3.0f);
    if (onSwitch == nullptr)
        lf->drawScrew (g, { block.getRight() - inset, block.getY() + inset }, sr, rng.nextFloat() * 3.0f);

    // nameplate
    const float textW = jmax (GlyphArrangement::getStringWidth (lf->grotesk (15.0f), title),
                              GlyphArrangement::getStringWidth (lf->grotesk (9.5f), number)) + 34.0f;
    const float maxW = block.getWidth() - (onSwitch != nullptr ? 90.0f : 34.0f);
    auto plate = Rectangle<float> (block.getX() + 10.0f, block.getY() + 9.0f,
                                   jmin (maxW, jmax (150.0f, textW)), (float) plateHeight - 10.0f);
    lf->drawNameplate (g, plate, number, title);

    // painted ochre band under the plate (industrial marking)
    auto band = Rectangle<float> (block.getX() + 10.0f, plate.getBottom() + 6.0f, block.getWidth() - 20.0f, 3.0f);
    g.setColour (colours::ochre.withAlpha (0.75f));
    g.fillRect (band);
    g.setFillType (FillType (lf->textures().grime(), AffineTransform::translation (getX() * 0.3f, 0.0f)));
    g.setOpacity (0.5f);
    g.fillRect (band);
    g.setOpacity (1.0f);

    for (const auto& [area, text] : captions)
    {
        auto a = area.toFloat();
        g.setColour (colours::black.withAlpha (0.45f));
        g.fillRect (a.getX(), a.getCentreY(), 6.0f, 1.0f);
        g.setFont (lf->grotesk (9.5f));
        g.setColour (colours::black.withAlpha (0.8f));
        g.drawText (text, a.withTrimmedLeft (10.0f).toNearestInt(), Justification::centredLeft);
        const float tw = GlyphArrangement::getStringWidth (g.getCurrentFont(), text);
        g.setColour (colours::black.withAlpha (0.45f));
        g.fillRect (a.getX() + tw + 16.0f, a.getCentreY(), a.getWidth() - tw - 16.0f, 1.0f);
    }
}
} // namespace beton::gui
