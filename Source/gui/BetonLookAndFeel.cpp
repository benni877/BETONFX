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
        // stencil bridges: a vertical gap through every closed counter (O, A, R, P, B, D, 0, 8 ...)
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
    // countersink in the surface
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (c.x - r * 1.25f, c.y - r * 1.2f, r * 2.5f, r * 2.5f);
    g.setColour (Colours::white.withAlpha (0.18f));
    g.drawEllipse (c.x - r * 1.25f, c.y - r * 1.15f, r * 2.5f, r * 2.5f, 0.6f);
    // polished steel head
    ColourGradient cg (Colour (0xffe6e4dc), c.x - r * 0.6f, c.y - r * 0.7f, Colour (0xff55534e), c.x + r * 0.8f, c.y + r, true);
    cg.addColour (0.5, Colour (0xffa19f98));
    g.setGradientFill (cg);
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.5f);
    // slot with a lit lower edge
    Path slot;
    slot.addRectangle (-r * 0.82f, -r * 0.13f, r * 1.64f, r * 0.26f);
    slot.applyTransform (AffineTransform::rotation (angle).translated (c));
    g.setColour (Colour (0xff1e1d1b));
    g.fillPath (slot);
    g.setColour (Colours::white.withAlpha (0.25f));
    g.strokePath (slot, PathStrokeType (0.4f), AffineTransform::translation (0.0f, 0.4f));
}

void BetonLookAndFeel::drawRivet (Graphics& g, Point<float> c, float r) const
{
    g.setColour (Colours::black.withAlpha (0.3f));
    g.fillEllipse (c.x - r + 0.5f, c.y - r + 0.8f, r * 2.0f, r * 2.0f);
    ColourGradient cg (Colour (0xfff0eee6), c.x - r * 0.5f, c.y - r * 0.5f, Colour (0xff6f6c66), c.x + r, c.y + r, true);
    g.setGradientFill (cg);
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
}

void BetonLookAndFeel::drawLamp (Graphics& g, Rectangle<float> r, Colour on, float brightness) const
{
    const float b = jlimit (0.0f, 1.0f, brightness);
    auto lens = r.reduced (r.getWidth() * 0.2f);

    // glow spilling onto the surroundings
    if (b > 0.01f)
    {
        const auto c = lens.getCentre();
        const float gr = lens.getWidth() * 1.9f;
        ColourGradient bloom (on.withAlpha (0.38f * b), c.x, c.y, on.withAlpha (0.0f), c.x + gr, c.y, true);
        g.setGradientFill (bloom);
        g.fillEllipse (c.x - gr, c.y - gr, gr * 2.0f, gr * 2.0f);
    }

    // square steel bezel
    ColourGradient bz (Colour (0xff4c4a45), r.getX(), r.getY(), Colour (0xff121110), r.getX(), r.getBottom(), false);
    g.setGradientFill (bz);
    g.fillRect (r);
    g.setColour (Colours::black);
    g.drawRect (r, 0.8f);

    // lens: dark glass blended into lit glass by brightness
    const Colour dark = on.darker (2.4f).withMultipliedSaturation (0.55f);
    const Colour mid = dark.interpolatedWith (on, b);
    const Colour hot = dark.interpolatedWith (on.brighter (1.0f), b);
    ColourGradient cg (hot, lens.getCentreX() - lens.getWidth() * 0.15f, lens.getCentreY() - lens.getHeight() * 0.2f,
                       mid.darker (0.4f), lens.getRight(), lens.getBottom(), true);
    g.setGradientFill (cg);
    g.fillEllipse (lens);
    if (b > 0.5f)
    {
        // hot filament core
        g.setColour (Colours::white.withAlpha ((b - 0.5f) * 0.7f));
        g.fillEllipse (lens.reduced (lens.getWidth() * 0.34f));
    }
    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawEllipse (lens, 0.6f);
    g.setColour (Colours::white.withAlpha (0.22f + 0.3f * b));
    g.fillEllipse (lens.getX() + lens.getWidth() * 0.22f, lens.getY() + lens.getHeight() * 0.15f,
                   lens.getWidth() * 0.28f, lens.getHeight() * 0.2f);
}

void BetonLookAndFeel::drawRecess (Graphics& g, Rectangle<float> r, float d) const
{
    // a block set into the wall: soft ambient occlusion on the top/left inner edges,
    // a lit lip at the bottom/right
    ColourGradient top (Colours::black.withAlpha (0.48f), r.getX(), r.getY(), Colours::transparentBlack, r.getX(), r.getY() + d * 1.6f, false);
    g.setGradientFill (top);
    g.fillRect (r.withHeight (d * 1.6f));
    ColourGradient left (Colours::black.withAlpha (0.36f), r.getX(), r.getY(), Colours::transparentBlack, r.getX() + d * 1.3f, r.getY(), false);
    g.setGradientFill (left);
    g.fillRect (r.withWidth (d * 1.3f));
    ColourGradient bottom (Colours::white.withAlpha (0.14f), r.getX(), r.getBottom(), Colours::transparentWhite, r.getX(), r.getBottom() - d * 0.7f, false);
    g.setGradientFill (bottom);
    g.fillRect (r.withTrimmedTop (r.getHeight() - d * 0.7f));
    ColourGradient right (Colours::white.withAlpha (0.10f), r.getRight(), r.getY(), Colours::transparentWhite, r.getRight() - d * 0.6f, r.getY(), false);
    g.setGradientFill (right);
    g.fillRect (r.withTrimmedLeft (r.getWidth() - d * 0.6f));
    g.setColour (Colours::black.withAlpha (0.7f));
    g.drawRect (r, 1.0f);
}

void BetonLookAndFeel::drawRaised (Graphics& g, Rectangle<float> r, float h) const
{
    DropShadow (Colours::black.withAlpha (0.45f), (int) (h * 2.5f), { (int) (h * 0.5f), (int) h }).drawForRectangle (g, r.toNearestInt());
}

void BetonLookAndFeel::drawMetal (Graphics& g, Rectangle<float> r, Colour base) const
{
    // polished metal: smooth vertical tone with a soft specular band, no brushing lines
    ColourGradient cg (base.brighter (0.35f), r.getX(), r.getY(), base.darker (0.45f), r.getX(), r.getBottom(), false);
    cg.addColour (0.18, base.brighter (0.55f));
    cg.addColour (0.42, base);
    cg.addColour (0.62, base.darker (0.12f));
    cg.addColour (0.80, base.brighter (0.12f));
    g.setGradientFill (cg);
    g.fillRect (r);
    // diagonal sheen
    ColourGradient sheen (Colours::white.withAlpha (0.0f), r.getX(), r.getY(),
                          Colours::white.withAlpha (0.0f), r.getRight(), r.getBottom(), false);
    sheen.addColour (0.32, Colours::white.withAlpha (0.0f));
    sheen.addColour (0.40, Colours::white.withAlpha (0.22f));
    sheen.addColour (0.50, Colours::white.withAlpha (0.0f));
    g.setGradientFill (sheen);
    g.fillRect (r);
}

void BetonLookAndFeel::drawNameplate (Graphics& g, Rectangle<float> r, const String& small, const String& title) const
{
    DropShadow (Colours::black.withAlpha (0.55f), 5, { 1, 2 }).drawForRectangle (g, r.toNearestInt());
    drawMetal (g, r, Colour (0xffaaa89f));
    g.setColour (Colours::black.withAlpha (0.55f));
    g.drawRect (r, 1.0f);
    g.setColour (Colours::white.withAlpha (0.45f));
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
        g.setColour (Colours::white.withAlpha (0.5f));
        g.drawFittedText (t, area.translated (0.0f, 0.8f).toNearestInt(), Justification::centredLeft, 1, 0.7f);
        g.setColour (Colour (0xff1b1a18));
        g.drawFittedText (t, area.toNearestInt(), Justification::centredLeft, 1, 0.7f);
    };
    stamp (small, inner.removeFromTop (inner.getHeight() * 0.36f), 9.5f);
    stamp (title, inner, 16.0f);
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

    const auto disp = s.getProperties()["disp"];
    if (! disp.isVoid()) pos = (float) disp;
    const float mod = s.getProperties().getWithDefault ("mod", -1.0f);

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

    // macro modulation: ochre marker on the scale where the knob is pushed to
    if (mod >= 0.0f)
    {
        const float a = startAngle + mod * (endAngle - startAngle);
        Path arc;
        arc.addCentredArc (c.x, c.y, outer * 0.90f, outer * 0.90f, 0.0f, angle, a, true);
        g.setColour (colours::ochreLight.withAlpha (0.85f));
        g.strokePath (arc, PathStrokeType (2.0f));
        Path tri;
        tri.addTriangle (0.0f, -outer * 0.99f, -3.2f, -outer * 0.80f, 3.2f, -outer * 0.80f);
        tri.applyTransform (AffineTransform::rotation (a).translated (c));
        g.setColour (colours::ochreLight);
        g.fillPath (tri);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.strokePath (tri, PathStrokeType (0.6f));
    }

    // soft contact shadow, light from the top left
    {
        Path body;
        body.addEllipse (c.x - knobR, c.y - knobR, knobR * 2.0f, knobR * 2.0f);
        DropShadow (Colours::black.withAlpha (0.6f), small ? 4 : 7, { 2, small ? 3 : 5 }).drawForPath (g, body);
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
            g.setColour (Colours::white.withAlpha (0.04f + 0.11f * lightness));
            g.fillPath (ridge);
        }
    }

    // cap with ambient light and a polished highlight
    const float capR = knobR * 0.80f;
    {
        ColourGradient cg (Colour (0xff4d4b48), c.x - capR * 0.7f, c.y - capR * 0.8f, Colour (0xff080808), c.x + capR * 0.6f, c.y + capR, true);
        g.setGradientFill (cg);
        g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
        g.setColour (Colours::black);
        g.drawEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);
        Path gloss;
        gloss.addCentredArc (c.x, c.y, capR * 0.78f, capR * 0.78f, 0.0f, -2.2f, -0.4f, true);
        g.setColour (Colours::white.withAlpha (0.14f));
        g.strokePath (gloss, PathStrokeType (capR * 0.18f));
        const auto hl = Point<float> (c.x - capR * 0.42f, c.y - capR * 0.48f);
        ColourGradient spot (Colours::white.withAlpha (0.22f), hl.x, hl.y, Colours::white.withAlpha (0.0f), hl.x + capR * 0.35f, hl.y, true);
        g.setGradientFill (spot);
        g.fillEllipse (hl.x - capR * 0.35f, hl.y - capR * 0.35f, capR * 0.7f, capR * 0.7f);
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

    // mechanical counter window: black drum, white digits; rolls to new values
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (1.0f);
    g.setColour (Colour (0xff2c2b28));
    g.fillRect (r);
    auto drum = r.reduced (2.0f);
    g.setColour (Colour (0xff0a0a0a));
    g.fillRect (drum);

    const bool signedDisplay = s.getProperties()["signed"];
    auto textOf = [signedDisplay] (int v)
    {
        if (signedDisplay)
            return v > 0 ? "+" + String (v) : (v < 0 ? String::fromUTF8 ("\xe2\x88\x92") + String (-v) : String ("0"));
        return String (v).paddedLeft ('0', 2);
    };
    const int to = s.getProperties().getWithDefault ("rollTo", roundToInt (s.getValue()));
    const int from = s.getProperties().getWithDefault ("rollFrom", to);
    const float t = s.getProperties().getWithDefault ("rollT", 1.0f);

    Colour col = colours::paint;
    if (signedDisplay && to != 0) col = colours::ochreLight;
    if (s.getProperties()["offscale"]) col = Colour (0xffd0605a);   // will be snapped to the scale

    g.setFont (grotesk (jmin (drum.getHeight() * 0.62f, drum.getWidth() * 0.5f)));
    {
        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (drum.toNearestInt());
        if (t < 1.0f && from != to)
        {
            const float e = 1.0f - std::pow (1.0f - t, 3.0f);            // ease-out
            const float dir = to > from ? -1.0f : 1.0f;                   // up when counting up
            const float off = drum.getHeight() * e;
            g.setColour (colours::paint.withAlpha (1.0f - e));
            g.drawFittedText (textOf (from), drum.translated (0.0f, dir * off).toNearestInt(), Justification::centred, 1, 0.6f);
            g.setColour (col.withAlpha (e));
            g.drawFittedText (textOf (to), drum.translated (0.0f, -dir * (drum.getHeight() - off)).toNearestInt(), Justification::centred, 1, 0.6f);
        }
        else
        {
            g.setColour (col);
            g.drawFittedText (textOf (to), drum.toNearestInt(), Justification::centred, 1, 0.6f);
        }
        // drum curvature: shaded top and bottom
        ColourGradient cg (Colours::black.withAlpha (0.85f), drum.getX(), drum.getY(), Colours::black.withAlpha (0.85f), drum.getX(), drum.getBottom(), false);
        cg.addColour (0.3, Colours::transparentBlack);
        cg.addColour (0.7, Colours::transparentBlack);
        g.setGradientFill (cg);
        g.fillRect (drum);
        g.setColour (Colours::white.withAlpha (0.06f));
        g.fillRect (drum.getX(), drum.getCentreY() - drum.getHeight() * 0.18f, drum.getWidth(), 1.0f);
    }
    g.setColour (Colours::black);
    g.drawRect (r, 1.0f);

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
    const float glow = b.getProperties().getWithDefault ("glow", on ? 1.0f : 0.0f);

    if (style == "key")
    {
        // massive step key: square, bevelled, pressed in when on
        const float press = b.getProperties().getWithDefault ("press", (on || down) ? 1.0f : 0.0f);
        auto key = r.reduced (2.0f).withTrimmedBottom (2.0f);
        DropShadow (Colours::black.withAlpha (0.55f), 3, { 1, (int) std::lround (3.0f - press * 1.5f) }).drawForRectangle (g, key.toNearestInt());
        key = key.translated (0.0f, press * 2.0f);
        const Colour base = Colour (0xff53524d).interpolatedWith (Colour (0xff3a3936), press);
        ColourGradient cg (base.brighter (0.28f), key.getX(), key.getY(), base.darker (0.55f), key.getX(), key.getBottom(), false);
        cg.addColour (0.12, base.brighter (0.12f));
        g.setGradientFill (cg);
        g.fillRect (key);
        g.setColour (Colours::white.withAlpha (0.18f - 0.10f * press));
        g.fillRect (key.getX(), key.getY(), key.getWidth(), 1.5f);
        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillRect (key.getX(), key.getBottom() - 1.5f, key.getWidth(), 1.5f);
        g.setColour (Colours::black);
        g.drawRect (key, 1.0f);

        const float ls = jmin (key.getWidth(), key.getHeight()) * 0.42f;
        drawLamp (g, Rectangle<float> (ls, ls).withCentre (key.getCentre()), lampColourOf (b, colours::ochreLight), glow);

        if (highlighted)
        {
            g.setColour (colours::ochre.withAlpha (0.4f));
            g.drawRect (key, 1.0f);
        }
        return;
    }

    // ---- toggle switch (Kippschalter) on a black plate with a lamp
    const float lever = b.getProperties().getWithDefault ("lever", on ? 1.0f : 0.0f);
    const auto text = b.getButtonText();
    auto area = r;
    auto labelArea = area.removeFromBottom (text.isNotEmpty() ? jmin (28.0f, area.getHeight() * 0.4f) : 0.0f);
    const float plateH = jmin (area.getHeight(), area.getWidth() * 0.95f, 60.0f);
    const float plateW = plateH * 0.6f;
    auto plate = Rectangle<float> (plateW, plateH).withCentre ({ area.getCentreX() - plateW * 0.38f, area.getCentreY() });

    DropShadow (Colours::black.withAlpha (0.5f), 4, { 1, 2 }).drawForRectangle (g, plate.toNearestInt());
    ColourGradient pg (Colour (0xff2a2927), plate.getX(), plate.getY(), Colour (0xff111110), plate.getX(), plate.getBottom(), false);
    g.setGradientFill (pg);
    g.fillRect (plate);
    g.setColour (Colour (0xff55534d));
    g.drawRect (plate, 1.0f);

    g.setFont (grotesk (jmax (6.5f, plateH * 0.13f)));
    g.setColour (colours::paint.withAlpha (0.85f));
    g.drawText (b.getProperties().getWithDefault ("onText", "ON").toString(),
                plate.withHeight (plateH * 0.2f).toNearestInt(), Justification::centred);
    g.drawText (b.getProperties().getWithDefault ("offText", "OFF").toString(),
                plate.withTrimmedTop (plateH * 0.8f).toNearestInt(), Justification::centred);

    // hex nut (chrome)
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
    ColourGradient ng (Colour (0xfff0eee6), c.x - nutR, c.y - nutR, Colour (0xff5f5d58), c.x + nutR, c.y + nutR, false);
    ng.addColour (0.5, Colour (0xffb0aea6));
    g.setGradientFill (ng);
    g.fillPath (hex);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.strokePath (hex, PathStrokeType (0.8f));

    // bat lever: animated between down (0) and up (1); foreshortened in the middle
    const float throwPos = lever * 2.0f - 1.0f;                     // -1 down .. +1 up
    const float len = plateH * 0.36f * jmax (0.25f, std::abs (throwPos));
    const float dir = throwPos >= 0.0f ? -1.0f : 1.0f;
    Path bat;
    const float wBase = nutR * 0.55f, wTip = nutR * (0.85f + 0.3f * (1.0f - std::abs (throwPos)));
    bat.startNewSubPath (c.x - wBase * 0.5f, c.y);
    bat.lineTo (c.x - wTip * 0.5f, c.y + dir * len);
    bat.lineTo (c.x + wTip * 0.5f, c.y + dir * len);
    bat.lineTo (c.x + wBase * 0.5f, c.y);
    bat.closeSubPath();
    g.setColour (Colours::black.withAlpha (0.4f));
    g.fillPath (bat, AffineTransform::translation (1.5f, 2.0f));
    ColourGradient bg (Colour (0xfff6f4ee), c.x - wTip, c.y, Colour (0xff6f6d67), c.x + wTip, c.y, false);
    bg.addColour (0.45, Colour (0xffd9d7d0));
    g.setGradientFill (bg);
    g.fillPath (bat);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.strokePath (bat, PathStrokeType (0.7f));
    const float tipY = c.y + dir * len;
    g.setColour (Colour (0xffe2e0d8));
    g.fillRect (c.x - wTip * 0.5f, tipY - (dir < 0.0f ? 0.0f : 2.0f), wTip, 2.0f);

    // lamp beside the switch
    const float ls = plateW * 0.5f;
    auto lamp = Rectangle<float> (ls, ls).withCentre ({ plate.getRight() + ls * 0.95f, plate.getCentreY() });
    drawLamp (g, lamp, lampColourOf (b, colours::signalRed), glow);

    if (highlighted || down)
    {
        g.setColour (colours::ochre.withAlpha (0.5f));
        g.drawRect (plate.expanded (1.0f), 1.0f);
    }

    if (text.isNotEmpty())
    {
        // "LABEL / sub label" -> two lines like the knob labels
        const auto main = text.upToFirstOccurrenceOf (" / ", false, false);
        const auto sub = text.fromFirstOccurrenceOf (" / ", false, false);
        auto top = labelArea.removeFromTop (labelArea.getHeight() * 0.56f);
        drawStencilText (g, main, top, jmin (12.0f, top.getHeight() * 0.95f), colours::black.withAlpha (0.88f),
                         Justification::centredBottom, true, 0.25f);
        if (sub.isNotEmpty())
        {
            g.setFont (grotesk (9.0f));
            g.setColour (colours::black.withAlpha (0.55f));
            g.drawFittedText (sub, labelArea.toNearestInt(), Justification::centredTop, 1, 0.7f);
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
        DropShadow (Colours::black.withAlpha (0.55f), 6, { 2, 4 }).drawForRectangle (g, r.toNearestInt());
        ColourGradient bz (Colour (0xff2d2c29), r.getX(), r.getY(), Colour (0xff0d0d0c), r.getX(), r.getBottom(), false);
        g.setGradientFill (bz);
        g.fillRect (r);
        auto cap = r.reduced (4.0f);
        const bool pressed = down || on;
        if (pressed) cap = cap.translated (0.0f, 1.5f);
        ColourGradient cg (colours::signalRed.brighter (pressed ? 0.05f : 0.4f), cap.getX(), cap.getY(),
                           colours::signalRed.darker (0.75f), cap.getX(), cap.getBottom(), false);
        cg.addColour (0.15, colours::signalRed.brighter (pressed ? 0.0f : 0.2f));
        g.setGradientFill (cg);
        g.fillRect (cap);
        // glossy paint highlight
        ColourGradient gl (Colours::white.withAlpha (pressed ? 0.06f : 0.20f), cap.getX(), cap.getY(),
                           Colours::white.withAlpha (0.0f), cap.getX(), cap.getY() + cap.getHeight() * 0.5f, false);
        g.setGradientFill (gl);
        g.fillRect (cap.withHeight (cap.getHeight() * 0.5f));
        g.setColour (Colours::black);
        g.drawRect (cap, 1.0f);
        if (highlighted)
        {
            g.setColour (colours::ochre.withAlpha (0.5f));
            g.drawRect (r, 1.0f);
        }
        return;
    }

    // default: black key / plate button (choice keys and small buttons)
    const float travel = (on || down) ? 1.5f : 0.0f;
    DropShadow (Colours::black.withAlpha (0.5f), 3, { 1, (on || down) ? 1 : 2 }).drawForRectangle (g, r.toNearestInt());
    auto key = r.translated (0.0f, travel);
    const Colour base = on ? Colour (0xff2a2927) : Colour (0xff4a4945);
    ColourGradient cg (base.brighter (0.25f), key.getX(), key.getY(), base.darker (0.5f), key.getX(), key.getBottom(), false);
    cg.addColour (0.15, base.brighter (0.1f));
    g.setGradientFill (cg);
    g.fillRect (key);
    g.setColour (Colours::white.withAlpha (on ? 0.06f : 0.16f));
    g.fillRect (key.getX(), key.getY(), key.getWidth(), 1.2f);
    if (on)
    {
        g.setColour (colours::ochreLight);
        g.fillRect (key.getX() + 3.0f, key.getBottom() - 4.0f, key.getWidth() - 6.0f, 2.0f);
        g.setColour (colours::ochreLight.withAlpha (0.25f));
        g.fillRect (key.getX() + 1.0f, key.getBottom() - 7.0f, key.getWidth() - 2.0f, 6.0f);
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
    drawMetal (g, r, Colour (0xffb9b7ae));
    g.setColour (Colours::black.withAlpha (0.7f));
    g.drawRect (r, 1.0f);
    g.setColour (Colours::white.withAlpha (0.45f));
    g.fillRect (r.getX() + 1.0f, r.getY() + 1.0f, r.getWidth() - 2.0f, 1.0f);

    // arrow block
    auto arrowArea = r.removeFromRight (jmin (22.0f, r.getHeight()));
    ColourGradient ag (Colour (0xff2c2b28), arrowArea.getX(), arrowArea.getY(), Colour (0xff0e0e0d), arrowArea.getX(), arrowArea.getBottom(), false);
    g.setGradientFill (ag);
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
