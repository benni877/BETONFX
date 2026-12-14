#include "BetonLookAndFeel.h"
#include "BinaryData.h"

namespace beton::gui
{
using namespace juce;

namespace
{
    String styleOf (const Component& c) { return c.getProperties()["style"].toString(); }

    Colour lampColourOf (const Component& c, Colour fallback)
    {
        const auto v = c.getProperties()["lamp"];
        return v.isVoid() ? fallback : Colour ((uint32) (int64) v);
    }

    /** Splits a glyph outline into sub-paths and returns the bounds of each. */
    Array<Rectangle<float>> subPathBounds (const Path& p)
    {
        Array<Rectangle<float>> result;
        Path::Iterator it (p);
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        bool has = false;
        auto addPoint = [&] (float x, float y)
        {
            if (! has) { x0 = x1 = x; y0 = y1 = y; has = true; return; }
            x0 = jmin (x0, x); x1 = jmax (x1, x);
            y0 = jmin (y0, y); y1 = jmax (y1, y);
        };
        auto flush = [&] { if (has) result.add (Rectangle<float>::leftTopRightBottom (x0, y0, x1, y1)); has = false; };
        while (it.next())
        {
            switch (it.elementType)
            {
                case Path::Iterator::startNewSubPath: flush(); addPoint (it.x1, it.y1); break;
                case Path::Iterator::lineTo:          addPoint (it.x1, it.y1); break;
                case Path::Iterator::quadraticTo:     addPoint (it.x1, it.y1); addPoint (it.x2, it.y2); break;
                case Path::Iterator::cubicTo:         addPoint (it.x1, it.y1); addPoint (it.x2, it.y2); addPoint (it.x3, it.y3); break;
                case Path::Iterator::closePath:       break;
                default: break;
            }
        }
        flush();
        return result;
    }
}

BetonLookAndFeel::BetonLookAndFeel()
{
    russo = Typeface::createSystemTypefaceFor (BetonData::RussoOneRegular_ttf, BetonData::RussoOneRegular_ttfSize);
    blackOps = Typeface::createSystemTypefaceFor (BetonData::BlackOpsOneRegular_ttf, BetonData::BlackOpsOneRegular_ttfSize);

    setColour (PopupMenu::backgroundColourId, colours::ink);
    setColour (PopupMenu::textColourId, colours::paint);
    setColour (PopupMenu::highlightedBackgroundColourId, colours::signalRed);
    setColour (PopupMenu::highlightedTextColourId, colours::paint);
    setColour (ComboBox::textColourId, colours::ink);
    setColour (ComboBox::arrowColourId, colours::ink);
    setColour (Label::textColourId, colours::paint);
    setColour (TextEditor::backgroundColourId, colours::ink);
    setColour (TextEditor::textColourId, colours::paint);
    setColour (TextEditor::outlineColourId, colours::steelDark);
    setColour (TextEditor::focusedOutlineColourId, colours::ochre);
    setColour (AlertWindow::backgroundColourId, Colour (0xff2b2a27));
    setColour (AlertWindow::textColourId, colours::paint);
    setColour (AlertWindow::outlineColourId, colours::ochre);
    setColour (TextButton::buttonColourId, colours::ink);
    setColour (TextButton::textColourOffId, colours::paint);
    setColour (TextButton::textColourOnId, colours::paint);
    setColour (BubbleComponent::backgroundColourId, colours::ink);
    setColour (BubbleComponent::outlineColourId, colours::ochre);
    setColour (TooltipWindow::backgroundColourId, colours::ink);
    setColour (TooltipWindow::textColourId, colours::paint);
    setColour (ScrollBar::thumbColourId, colours::ochre);
}

Font BetonLookAndFeel::grotesk (float h) const     { return Font (FontOptions().withTypeface (russo).withHeight (h)); }
Font BetonLookAndFeel::stencilFont (float h) const { return Font (FontOptions().withTypeface (blackOps).withHeight (h)); }

//==============================================================================
void BetonLookAndFeel::drawStencilText (Graphics& g, const String& text, Rectangle<float> area, float height,
                                        Colour colour, Justification just, bool cut, float wear, bool useStencilFont) const
{
    if (text.isEmpty()) return;

    GlyphArrangement ga;
    ga.addFittedText (useStencilFont ? stencilFont (height) : grotesk (height), text,
                      area.getX(), area.getY(), area.getWidth(), area.getHeight(), just, 1, 0.7f);

    Path textPath;
    ga.createPath (textPath);

    Graphics::ScopedSaveState save (g);

    if (cut && ! useStencilFont)
    {
        // stencil bridges: a vertical gap through every closed counter (O, А, Р, В, Д ...)
        Path clip;
        clip.addRectangle (area.expanded (height));
        const float bridge = jmax (0.8f, height * 0.085f);
        for (int i = 0; i < ga.getNumGlyphs(); ++i)
        {
            const auto& glyph = ga.getGlyph (i);
            if (glyph.isWhitespace()) continue;
            Path gp;
            glyph.createPath (gp);
            const auto parts = subPathBounds (gp);
            const auto gb = gp.getBounds();
            for (int a = 0; a < parts.size(); ++a)
                for (int b = 0; b < parts.size(); ++b)
                    if (a != b && parts[b].contains (parts[a]) && parts[a].getWidth() > height * 0.08f)
                    {
                        const float cx = parts[a].getCentreX();
                        clip.addRectangle (cx - bridge * 0.5f, gb.getY() - 1.0f, bridge, gb.getHeight() + 2.0f);
                        b = parts.size(); // one bridge per counter
                    }
        }
        clip.setUsingNonZeroWinding (false);
        g.reduceClipRegion (clip);
    }

    g.setColour (colour);
    g.fillPath (textPath);

    if (wear > 0.0f)
    {
        // worn paint: concrete-coloured grime shows through
        g.setFillType (FillType (tex->grime(), AffineTransform::scale (0.5f).translated (area.getX() * 0.37f, area.getY() * 0.61f)));
        g.setOpacity (wear);
        g.fillPath (textPath);
    }
}

void BetonLookAndFeel::drawScrew (Graphics& g, Point<float> c, float r, float angle) const
{
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (c.x - r + 0.8f, c.y - r + 1.2f, r * 2.0f, r * 2.0f);
    ColourGradient cg (Colour (0xffd2d0c8), c.x - r * 0.6f, c.y - r * 0.6f, Colour (0xff5d5b56), c.x + r, c.y + r, true);
    g.setGradientFill (cg);
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    g.setColour (Colours::black.withAlpha (0.45f));
    g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.6f);
    // slot
    Path slot;
    slot.addRectangle (-r * 0.85f, -r * 0.14f, r * 1.7f, r * 0.28f);
    slot.applyTransform (AffineTransform::rotation (angle).translated (c));
    g.setColour (Colour (0xff23221f));
    g.fillPath (slot);
}

void BetonLookAndFeel::drawRivet (Graphics& g, Point<float> c, float r) const
{
    g.setColour (Colours::black.withAlpha (0.3f));
    g.fillEllipse (c.x - r + 0.5f, c.y - r + 0.8f, r * 2.0f, r * 2.0f);
    ColourGradient cg (Colour (0xffe2e0d8), c.x - r * 0.5f, c.y - r * 0.5f, Colour (0xff77746e), c.x + r, c.y + r, true);
    g.setGradientFill (cg);
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
}

void BetonLookAndFeel::drawLamp (Graphics& g, Rectangle<float> r, Colour on, bool lit) const
{
    // square steel bezel, round lens
    g.setColour (Colour (0xff1a1918));
    g.fillRect (r);
    g.setColour (Colour (0xff57554f));
    g.drawRect (r, 1.0f);
    auto lens = r.reduced (r.getWidth() * 0.2f);
    if (lit)
    {
        g.setColour (on.withAlpha (0.35f));
        g.fillEllipse (lens.expanded (lens.getWidth() * 0.25f));
        ColourGradient cg (on.brighter (0.9f), lens.getCentreX() - lens.getWidth() * 0.15f, lens.getCentreY() - lens.getHeight() * 0.2f,
                           on.darker (0.2f), lens.getRight(), lens.getBottom(), true);
        g.setGradientFill (cg);
    }
    else
    {
        ColourGradient cg (on.darker (2.2f).withMultipliedSaturation (0.6f), lens.getCentreX(), lens.getY(),
                           Colour (0xff120f0e), lens.getRight(), lens.getBottom(), true);
        g.setGradientFill (cg);
    }
    g.fillEllipse (lens);
    g.setColour (Colours::white.withAlpha (lit ? 0.55f : 0.18f));
    g.fillEllipse (lens.getX() + lens.getWidth() * 0.22f, lens.getY() + lens.getHeight() * 0.15f,
                   lens.getWidth() * 0.28f, lens.getHeight() * 0.2f);
}

void BetonLookAndFeel::drawRecess (Graphics& g, Rectangle<float> r, float d) const
{
    // inner shadow top/left, light lip bottom/right: a block set into the wall
    for (int i = 0; i < (int) d; ++i)
    {
        const float a = 0.42f * (1.0f - (float) i / d);
        g.setColour (Colours::black.withAlpha (a));
        g.fillRect (r.getX() + (float) i, r.getY() + (float) i, r.getWidth() - (float) i, 1.0f);
        g.fillRect (r.getX() + (float) i, r.getY() + (float) i, 1.0f, r.getHeight() - (float) i);
    }
    g.setColour (Colours::white.withAlpha (0.22f));
    g.fillRect (r.getX() + 1.0f, r.getBottom() - 1.0f, r.getWidth() - 1.0f, 1.0f);
    g.fillRect (r.getRight() - 1.0f, r.getY() + 1.0f, 1.0f, r.getHeight() - 1.0f);
    g.setColour (Colours::black.withAlpha (0.65f));
    g.drawRect (r, 1.0f);
}

void BetonLookAndFeel::drawRaised (Graphics& g, Rectangle<float> r, float h) const
{
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRect (r.translated (h * 0.6f, h).expanded (0.5f));
    g.setColour (Colours::white.withAlpha (0.25f));
    g.fillRect (r.getX(), r.getY(), r.getWidth(), 1.0f);
    g.fillRect (r.getX(), r.getY(), 1.0f, r.getHeight());
}

void BetonLookAndFeel::drawNameplate (Graphics& g, Rectangle<float> r, const String& small, const String& title) const
{
    // shadow
    g.setColour (Colours::black.withAlpha (0.4f));
    g.fillRect (r.translated (1.5f, 2.0f));
    // aged aluminium with brushing
    ColourGradient cg (Colour (0xffc9c7bd), r.getX(), r.getY(), Colour (0xff8e8c84), r.getX(), r.getBottom(), false);
    cg.addColour (0.45, Colour (0xffb5b3aa));
    g.setGradientFill (cg);
    g.fillRect (r);
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (r.toNearestInt());
        Random rng ((int64) (r.getX() * 31 + r.getY()));
        for (float y = r.getY(); y < r.getBottom(); y += 1.0f)
        {
            g.setColour ((rng.nextBool() ? Colours::white : Colours::black).withAlpha (0.03f + rng.nextFloat() * 0.04f));
            g.fillRect (r.getX(), y, r.getWidth(), 0.6f);
        }
        // corrosion spots
        for (int i = 0; i < 6; ++i)
        {
            const float x = r.getX() + rng.nextFloat() * r.getWidth();
            const float y = r.getY() + rng.nextFloat() * r.getHeight();
            g.setColour (Colour (0xff6e5a3a).withAlpha (0.12f));
            g.fillEllipse (x, y, 3.0f + rng.nextFloat() * 5.0f, 2.0f + rng.nextFloat() * 3.0f);
        }
    }
    g.setColour (Colours::black.withAlpha (0.55f));
    g.drawRect (r, 1.0f);
    g.setColour (Colours::white.withAlpha (0.35f));
    g.fillRect (r.getX() + 1.0f, r.getY() + 1.0f, r.getWidth() - 2.0f, 1.0f);

    const float rr = 2.2f;
    drawRivet (g, { r.getX() + 6.0f, r.getY() + 6.0f }, rr);
    drawRivet (g, { r.getRight() - 6.0f, r.getY() + 6.0f }, rr);
    drawRivet (g, { r.getX() + 6.0f, r.getBottom() - 6.0f }, rr);
    drawRivet (g, { r.getRight() - 6.0f, r.getBottom() - 6.0f }, rr);

    auto inner = r.reduced (13.0f, 4.0f);
    // stamped (engraved) text: light edge below, dark fill
    auto stamp = [&] (const String& t, Rectangle<float> area, float h)
    {
        g.setFont (grotesk (h));
        g.setColour (Colours::white.withAlpha (0.45f));
        g.drawFittedText (t, area.translated (0.0f, 0.8f).toNearestInt(), Justification::centredLeft, 1, 0.7f);
        g.setColour (Colour (0xff1b1a18));
        g.drawFittedText (t, area.toNearestInt(), Justification::centredLeft, 1, 0.7f);
    };
    stamp (small, inner.removeFromTop (inner.getHeight() * 0.36f), 9.5f);
    stamp (title, inner, 15.0f);
}

//==============================================================================
void BetonLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, Slider& s)
{
    if (styleOf (s) == "counter")
    {
        drawLinearSlider (g, x, y, w, h, 0.0f, 0.0f, 0.0f, Slider::LinearBarVertical, s);
        return;
    }

    const auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float outer = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - 1.0f;
    const auto c = bounds.getCentre();
    const float knobR = outer * 0.74f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const bool small = styleOf (s) == "small";

    // painted scale on the concrete
    const int ticks = small ? 7 : 11;
    for (int i = 0; i < ticks; ++i)
    {
        const float a = startAngle + (float) i / (float) (ticks - 1) * (endAngle - startAngle);
        const bool major = (i == 0 || i == ticks - 1 || i == ticks / 2);
        const float r1 = outer * (major ? 0.80f : 0.84f), r2 = outer * 0.99f;
        Path tick;
        const float tw = major ? 2.2f : 1.4f;
        tick.addRectangle (-tw * 0.5f, -r2, tw, r2 - r1);
        tick.applyTransform (AffineTransform::rotation (a).translated (c));
        g.setColour (colours::black.withAlpha (0.85f));
        g.fillPath (tick);
    }

    // drop shadow
    for (int i = 4; i >= 1; --i)
    {
        g.setColour (Colours::black.withAlpha (0.10f));
        const float e = (float) i * 1.4f;
        g.fillEllipse (c.x - knobR - e * 0.3f + 2.0f, c.y - knobR - e * 0.3f + 3.5f, (knobR + e * 0.3f) * 2.0f, (knobR + e * 0.3f) * 2.0f);
    }

    // knurled bakelite skirt
    {
        ColourGradient cg (Colour (0xff3a3835), c.x - knobR, c.y - knobR, Colour (0xff050505), c.x + knobR * 0.7f, c.y + knobR, false);
        g.setGradientFill (cg);
        g.fillEllipse (c.x - knobR, c.y - knobR, knobR * 2.0f, knobR * 2.0f);
        const int ridges = small ? 24 : 36;
        for (int i = 0; i < ridges; ++i)
        {
            const float a = angle + (float) i / (float) ridges * MathConstants<float>::twoPi;
            Path ridge;
            ridge.addRectangle (-0.6f, -knobR, 1.2f, knobR * 0.16f);
            ridge.applyTransform (AffineTransform::rotation (a).translated (c));
            const float lightness = 0.5f + 0.5f * std::cos (a + 2.3f);
            g.setColour (Colours::white.withAlpha (0.04f + 0.10f * lightness));
            g.fillPath (ridge);
        }
    }

    // cap
    const float capR = knobR * 0.80f;
    {
        ColourGradient cg (Colour (0xff4a4845), c.x - capR * 0.7f, c.y - capR * 0.8f, Colour (0xff0a0a0a), c.x + capR * 0.6f, c.y + capR, true);
        g.setGradientFill (cg);
        g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
        g.setColour (Colours::black);
        g.drawEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);
        // gloss of polished bakelite
        Path gloss;
        gloss.addCentredArc (c.x, c.y, capR * 0.78f, capR * 0.78f, 0.0f, -2.2f, -0.4f, true);
        g.setColour (Colours::white.withAlpha (0.13f));
        g.strokePath (gloss, PathStrokeType (capR * 0.18f));
    }

    // white pointer line (square ends, no rounding)
    {
        Path p;
        const float pw = jmax (2.0f, knobR * 0.13f);
        p.addRectangle (-pw * 0.5f, -knobR * 0.98f, pw, knobR * 0.62f);
        p.applyTransform (AffineTransform::rotation (angle).translated (c));
        g.setColour (colours::paint);
        g.fillPath (p);
    }

    if (s.isMouseOverOrDragging() && s.isEnabled())
    {
        g.setColour (colours::ochre.withAlpha (0.55f));
        g.drawEllipse (c.x - knobR - 2.0f, c.y - knobR - 2.0f, (knobR + 2.0f) * 2.0f, (knobR + 2.0f) * 2.0f, 1.2f);
    }
}

void BetonLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float sliderPos, float minPos,
                                         float maxPos, Slider::SliderStyle style, Slider& s)
{
    if (styleOf (s) != "counter")
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, sliderPos, minPos, maxPos, style, s);
        return;
    }

    // mechanical counter window: black drum, white digits
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (1.0f);
    g.setColour (Colour (0xff2c2b28));
    g.fillRect (r);
    auto drum = r.reduced (2.0f);
    ColourGradient cg (Colour (0xff050505), drum.getX(), drum.getY(), Colour (0xff050505), drum.getX(), drum.getBottom(), false);
    cg.addColour (0.5, Colour (0xff2a2927));
    g.setGradientFill (cg);
    g.fillRect (drum);
    g.setColour (Colours::black);
    g.drawRect (r, 1.0f);

    const int v = roundToInt (s.getValue());
    String text;
    const bool signedDisplay = s.getProperties()["signed"];
    if (signedDisplay)
        text = v > 0 ? "+" + String (v) : (v < 0 ? String::fromUTF8 ("\xe2\x88\x92") + String (-v) : String ("0"));
    else
        text = String (v).paddedLeft ('0', 2);

    Colour col = colours::paint;
    if (signedDisplay && v != 0) col = colours::ochreLight;
    if (s.getProperties()["offscale"]) col = Colour (0xffd0605a);   // will be snapped to the scale
    g.setColour (col);
    g.setFont (grotesk (jmin (drum.getHeight() * 0.62f, drum.getWidth() * 0.5f)));
    g.drawFittedText (text, drum.toNearestInt(), Justification::centred, 1, 0.6f);

    if (s.isMouseOverOrDragging())
    {
        g.setColour (colours::ochre.withAlpha (0.7f));
        g.drawRect (r, 1.2f);
    }
}

//==============================================================================
void BetonLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool down)
{
    const auto style = styleOf (b);
    auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();

    if (style == "key")
    {
        // massive step key: square, bevelled, pressed in when on
        const float travel = on || down ? 2.0f : 0.0f;
        auto key = r.reduced (2.0f).withTrimmedBottom (2.0f);
        g.setColour (Colours::black.withAlpha (0.55f));
        g.fillRect (key.translated (1.5f, 2.5f));
        key = key.translated (0.0f, travel);
        const Colour base = on ? Colour (0xff3a3936) : Colour (0xff53524d);
        ColourGradient cg (base.brighter (0.25f), key.getX(), key.getY(), base.darker (0.5f), key.getX(), key.getBottom(), false);
        g.setGradientFill (cg);
        g.fillRect (key);
        g.setColour (Colours::white.withAlpha (on ? 0.08f : 0.18f));
        g.fillRect (key.getX(), key.getY(), key.getWidth(), 1.5f);
        g.setColour (Colours::black);
        g.drawRect (key, 1.0f);

        // indicator lamp in the key
        const float ls = jmin (key.getWidth(), key.getHeight()) * 0.42f;
        auto lamp = Rectangle<float> (ls, ls).withCentre (key.getCentre());
        drawLamp (g, lamp, lampColourOf (b, colours::ochreLight), on);

        if (highlighted)
        {
            g.setColour (colours::ochre.withAlpha (0.4f));
            g.drawRect (key, 1.0f);
        }
        return;
    }

    // ---- toggle switch (Kippschalter) on a black plate with a lamp
    const auto text = b.getButtonText();
    auto area = r;
    auto labelArea = area.removeFromBottom (text.isNotEmpty() ? jmin (28.0f, area.getHeight() * 0.4f) : 0.0f);
    const float plateH = jmin (area.getHeight(), area.getWidth() * 1.1f, 60.0f);
    const float plateW = plateH * 0.62f;
    auto plate = Rectangle<float> (plateW, plateH).withCentre ({ area.getCentreX() - plateW * 0.35f, area.getCentreY() });

    g.setColour (Colours::black.withAlpha (0.45f));
    g.fillRect (plate.translated (1.5f, 2.0f));
    g.setColour (Colour (0xff1c1b19));
    g.fillRect (plate);
    g.setColour (Colour (0xff4d4b46));
    g.drawRect (plate, 1.0f);

    // ON / OFF marks
    g.setFont (grotesk (jmax (6.5f, plateH * 0.13f)));
    g.setColour (colours::paint.withAlpha (0.85f));
    g.drawText (b.getProperties().getWithDefault ("onText", String::fromUTF8 ("\xd0\x92\xd0\x9a\xd0\x9b")).toString(),
                plate.withHeight (plateH * 0.2f).toNearestInt(), Justification::centred);
    g.drawText (b.getProperties().getWithDefault ("offText", String::fromUTF8 ("\xd0\x92\xd0\xab\xd0\x9a\xd0\x9b")).toString(),
                plate.withTrimmedTop (plateH * 0.8f).toNearestInt(), Justification::centred);

    // hex nut
    const auto c = plate.getCentre();
    const float nutR = plateW * 0.34f;
    Path hex;
    for (int i = 0; i < 6; ++i)
    {
        const float a = MathConstants<float>::pi / 3.0f * (float) i + MathConstants<float>::pi / 6.0f;
        const Point<float> p (c.x + nutR * std::cos (a), c.y + nutR * std::sin (a));
        if (i == 0) hex.startNewSubPath (p); else hex.lineTo (p);
    }
    hex.closeSubPath();
    ColourGradient ng (Colour (0xffe4e2da), c.x - nutR, c.y - nutR, Colour (0xff6a6862), c.x + nutR, c.y + nutR, false);
    g.setGradientFill (ng);
    g.fillPath (hex);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.strokePath (hex, PathStrokeType (0.8f));

    // bat lever: tapered, points up when on
    const float len = plateH * 0.36f;
    const float dir = on ? -1.0f : 1.0f;
    Path bat;
    const float wBase = nutR * 0.55f, wTip = nutR * 0.85f;
    bat.startNewSubPath (c.x - wBase * 0.5f, c.y);
    bat.lineTo (c.x - wTip * 0.5f, c.y + dir * len);
    bat.lineTo (c.x + wTip * 0.5f, c.y + dir * len);
    bat.lineTo (c.x + wBase * 0.5f, c.y);
    bat.closeSubPath();
    g.setColour (Colours::black.withAlpha (0.4f));
    g.fillPath (bat, AffineTransform::translation (1.5f, 2.0f));
    ColourGradient bg (Colour (0xfff2f0ea), c.x - wTip, c.y, Colour (0xff7b7973), c.x + wTip, c.y, false);
    g.setGradientFill (bg);
    g.fillPath (bat);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.strokePath (bat, PathStrokeType (0.7f));
    // tip cap
    const float tipY = c.y + dir * len;
    g.setColour (Colour (0xffd6d4cc));
    g.fillRect (c.x - wTip * 0.5f, tipY - (on ? 0.0f : 2.0f), wTip, 2.0f);

    // lamp beside the switch
    const float ls = plateW * 0.55f;
    auto lamp = Rectangle<float> (ls, ls).withCentre ({ plate.getRight() + ls * 0.85f, plate.getCentreY() });
    drawLamp (g, lamp, lampColourOf (b, colours::signalRed), on);

    if (highlighted || down)
    {
        g.setColour (colours::ochre.withAlpha (0.5f));
        g.drawRect (plate.expanded (1.0f), 1.0f);
    }

    if (text.isNotEmpty())
    {
        // "КИРИЛЛИЦА / LATIN" -> two lines like the knob labels
        const auto cyr = text.upToFirstOccurrenceOf (" / ", false, false);
        const auto lat = text.fromFirstOccurrenceOf (" / ", false, false);
        auto top = labelArea.removeFromTop (labelArea.getHeight() * 0.55f);
        drawStencilText (g, cyr, top, jmin (11.0f, top.getHeight() * 0.9f), colours::black.withAlpha (0.88f),
                         Justification::centredBottom, true, 0.25f);
        if (lat.isNotEmpty())
        {
            g.setFont (grotesk (9.0f));
            g.setColour (colours::black.withAlpha (0.65f));
            g.drawFittedText (lat, labelArea.toNearestInt(), Justification::centredTop, 1, 0.7f);
        }
    }
}

void BetonLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    const auto style = styleOf (b);
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();

    if (style == "red")
    {
        // big red push button in a black square bezel
        g.setColour (Colours::black.withAlpha (0.5f));
        g.fillRect (r.translated (2.0f, 3.0f));
        g.setColour (Colour (0xff1b1a18));
        g.fillRect (r);
        auto cap = r.reduced (4.0f);
        if (down) cap = cap.translated (0.0f, 1.5f);
        ColourGradient cg (colours::signalRed.brighter (down ? 0.0f : 0.35f), cap.getX(), cap.getY(),
                           colours::signalRed.darker (0.7f), cap.getX(), cap.getBottom(), false);
        g.setGradientFill (cg);
        g.fillRect (cap);
        g.setColour (Colours::white.withAlpha (0.22f));
        g.fillRect (cap.getX(), cap.getY(), cap.getWidth(), 1.5f);
        g.setColour (Colours::black);
        g.drawRect (cap, 1.0f);
        if (highlighted)
        {
            g.setColour (colours::ochre.withAlpha (0.5f));
            g.drawRect (r, 1.0f);
        }
        return;
    }

    // default: black key / plate button (used for choice keys and small buttons)
    const float travel = (on || down) ? 1.5f : 0.0f;
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillRect (r.translated (1.0f, 2.0f));
    auto key = r.translated (0.0f, travel);
    const Colour base = on ? Colour (0xff2a2927) : Colour (0xff4a4945);
    ColourGradient cg (base.brighter (0.2f), key.getX(), key.getY(), base.darker (0.45f), key.getX(), key.getBottom(), false);
    g.setGradientFill (cg);
    g.fillRect (key);
    g.setColour (Colours::white.withAlpha (on ? 0.06f : 0.16f));
    g.fillRect (key.getX(), key.getY(), key.getWidth(), 1.2f);
    if (on)
    {
        g.setColour (colours::ochreLight);
        g.fillRect (key.getX() + 3.0f, key.getBottom() - 4.0f, key.getWidth() - 6.0f, 2.0f);
    }
    g.setColour (highlighted ? colours::ochre.withAlpha (0.8f) : Colours::black);
    g.drawRect (key, 1.0f);
}

void BetonLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (3.0f, 2.0f);
    if (b.getToggleState() || down) r = r.translated (0.0f, 1.5f);
    if (styleOf (b) == "red")
    {
        drawStencilText (g, b.getButtonText(), r.reduced (4.0f, 2.0f), jmin (15.0f, r.getHeight() * 0.42f),
                         colours::paint, Justification::centred, true, 0.2f);
        return;
    }
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.getToggleState() ? colours::ochreLight : colours::paint);
    g.drawFittedText (b.getButtonText(), r.withTrimmedBottom (b.getToggleState() ? 3.0f : 0.0f).toNearestInt(),
                      Justification::centred, 1, 0.6f);
}

Font BetonLookAndFeel::getTextButtonFont (TextButton&, int h) { return grotesk (jmin (13.0f, (float) h * 0.48f)); }

//==============================================================================
void BetonLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (1.0f);
    g.setColour (Colours::black.withAlpha (0.4f));
    g.fillRect (r.translated (1.0f, 1.5f));
    ColourGradient cg (Colour (0xffd2d0c6), r.getX(), r.getY(), Colour (0xff98968d), r.getX(), r.getBottom(), false);
    g.setGradientFill (cg);
    g.fillRect (r);
    g.setColour (Colours::black.withAlpha (0.7f));
    g.drawRect (r, 1.0f);
    g.setColour (Colours::white.withAlpha (0.4f));
    g.fillRect (r.getX() + 1.0f, r.getY() + 1.0f, r.getWidth() - 2.0f, 1.0f);

    // arrow block
    auto arrowArea = r.removeFromRight (jmin (22.0f, r.getHeight()));
    g.setColour (Colour (0xff1c1b19));
    g.fillRect (arrowArea.reduced (2.0f));
    Path tri;
    const auto c = arrowArea.getCentre();
    const float s = arrowArea.getHeight() * 0.16f;
    tri.addTriangle (c.x - s, c.y - s * 0.5f, c.x + s, c.y - s * 0.5f, c.x, c.y + s * 0.8f);
    g.setColour (box.isPopupActive() ? colours::signalRed : colours::paint);
    g.fillPath (tri);
}

Font BetonLookAndFeel::getComboBoxFont (ComboBox& b) { return grotesk (jmin (14.0f, (float) b.getHeight() * 0.5f)); }

void BetonLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (6, 1, box.getWidth() - 30, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setColour (Label::textColourId, colours::ink);
}

void BetonLookAndFeel::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.fillAll (colours::ink);
    g.setColour (colours::ochre);
    g.drawRect (0, 0, w, h, 2);
}

void BetonLookAndFeel::drawPopupMenuItem (Graphics& g, const Rectangle<int>& area, bool isSeparator, bool isActive,
                                          bool isHighlighted, bool isTicked, bool hasSubMenu, const String& text,
                                          const String&, const Drawable*, const Colour*)
{
    if (isSeparator)
    {
        g.setColour (colours::steelDark);
        g.fillRect (area.reduced (6, area.getHeight() / 2 - 1).withHeight (1));
        return;
    }
    auto r = area.toFloat();
    if (isHighlighted && isActive)
    {
        g.setColour (colours::signalRed);
        g.fillRect (r);
    }
    if (isTicked)
    {
        g.setColour (colours::ochreLight);
        g.fillRect (r.getX() + 6.0f, r.getCentreY() - 3.0f, 6.0f, 6.0f);
    }
    g.setColour (isActive ? colours::paint : colours::paint.withAlpha (0.4f));
    g.setFont (getPopupMenuFont());
    g.drawFittedText (text, area.withTrimmedLeft (20).withTrimmedRight (14), Justification::centredLeft, 1);
    if (hasSubMenu)
    {
        Path tri;
        const float cx = r.getRight() - 9.0f, cy = r.getCentreY();
        tri.addTriangle (cx - 3.0f, cy - 4.0f, cx - 3.0f, cy + 4.0f, cx + 3.0f, cy);
        g.fillPath (tri);
    }
}

Font BetonLookAndFeel::getPopupMenuFont() { return grotesk (14.0f); }

void BetonLookAndFeel::drawPopupMenuSectionHeader (Graphics& g, const Rectangle<int>& area, const String& text)
{
    g.setColour (colours::ochreLight);
    g.setFont (grotesk (12.0f));
    g.drawFittedText (text, area.withTrimmedLeft (10), Justification::bottomLeft, 1);
}

void BetonLookAndFeel::drawBubble (Graphics& g, BubbleComponent&, const Point<float>&, const Rectangle<float>& body)
{
    g.setColour (colours::ink);
    g.fillRect (body);
    g.setColour (colours::ochre);
    g.drawRect (body, 1.0f);
}

Font BetonLookAndFeel::getSliderPopupFont (Slider&) { return grotesk (13.0f); }
int BetonLookAndFeel::getSliderPopupPlacement (Slider&) { return BubbleComponent::below; }

void BetonLookAndFeel::drawCallOutBoxBackground (CallOutBox&, Graphics& g, const Path& path, Image&)
{
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillPath (path, AffineTransform::translation (2.0f, 3.0f));
    g.setColour (Colour (0xff2b2a27));
    g.fillPath (path);
    g.setColour (colours::ochre);
    g.strokePath (path, PathStrokeType (1.5f));
}

Font BetonLookAndFeel::getLabelFont (Label& l) { return grotesk (jmax (10.0f, l.getFont().getHeight())); }
Font BetonLookAndFeel::getAlertWindowTitleFont()   { return grotesk (17.0f); }
Font BetonLookAndFeel::getAlertWindowMessageFont() { return grotesk (14.0f); }
Font BetonLookAndFeel::getAlertWindowFont()        { return grotesk (13.0f); }
} // namespace beton::gui
