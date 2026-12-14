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
    // (parameters are copied: the lettering variant may change them)
{
    if (text.isEmpty()) return;

    const int lettering = getStyle (stLettering);
    if (lettering == 1) cut = false;                                   // plain paint
    if (lettering == 2 && ! useStencilFont) { useStencilFont = true; height *= 0.92f; }   // military stencil face
    // cast-in letters only for dark lettering on concrete
    const bool cast = lettering == 3 && colour.getPerceivedBrightness() < 0.4f;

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

    if (cast)
    {
        // letters cast into the concrete: no paint, only light and shadow
        const float o = jmax (0.6f, height * 0.06f);
        g.setColour (Colours::white.withAlpha (0.45f));
        g.fillPath (textPath, AffineTransform::translation (-o, -o));
        g.setColour (Colours::black.withAlpha (0.55f));
        g.fillPath (textPath, AffineTransform::translation (o, o));
        g.setColour (Colour (0xff8d8a84).withAlpha (0.55f));
        g.fillPath (textPath);
        return;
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
    const int variant = getStyle (stLamp);
    auto lens = r.reduced (r.getWidth() * 0.2f);
    const auto c = lens.getCentre();

    // glow spilling onto the surroundings
    if (b > 0.01f)
    {
        const float gr = lens.getWidth() * (variant == 3 ? 2.4f : 1.9f);
        ColourGradient bloom (on.withAlpha ((variant == 3 ? 0.5f : 0.38f) * b), c.x, c.y, on.withAlpha (0.0f), c.x + gr, c.y, true);
        g.setGradientFill (bloom);
        g.fillEllipse (c.x - gr, c.y - gr, gr * 2.0f, gr * 2.0f);
    }

    const Colour dark = on.darker (2.4f).withMultipliedSaturation (0.55f);
    const Colour mid = dark.interpolatedWith (on, b);
    const Colour hot = dark.interpolatedWith (on.brighter (1.0f), b);

    switch (variant)
    {
        default:
        case 0:   // round lens in a square steel bezel
        {
            ColourGradient bz (Colour (0xff4c4a45), r.getX(), r.getY(), Colour (0xff121110), r.getX(), r.getBottom(), false);
            g.setGradientFill (bz);
            g.fillRect (r);
            g.setColour (Colours::black);
            g.drawRect (r, 0.8f);
            ColourGradient cg (hot, c.x - lens.getWidth() * 0.15f, c.y - lens.getHeight() * 0.2f, mid.darker (0.4f), lens.getRight(), lens.getBottom(), true);
            g.setGradientFill (cg);
            g.fillEllipse (lens);
            if (b > 0.5f)
            {
                g.setColour (Colours::white.withAlpha ((b - 0.5f) * 0.7f));
                g.fillEllipse (lens.reduced (lens.getWidth() * 0.34f));
            }
            g.setColour (Colours::black.withAlpha (0.6f));
            g.drawEllipse (lens, 0.6f);
            g.setColour (Colours::white.withAlpha (0.22f + 0.3f * b));
            g.fillEllipse (lens.getX() + lens.getWidth() * 0.22f, lens.getY() + lens.getHeight() * 0.15f, lens.getWidth() * 0.28f, lens.getHeight() * 0.2f);
            break;
        }
        case 1:   // faceted jewel in a round chrome bezel
        {
            auto bez = r.reduced (r.getWidth() * 0.04f);
            ColourGradient bz (Colour (0xfff0eee8), bez.getX(), bez.getY(), Colour (0xff4f4d48), bez.getRight(), bez.getBottom(), false);
            g.setGradientFill (bz);
            g.fillEllipse (bez);
            g.setColour (Colours::black.withAlpha (0.6f));
            g.drawEllipse (bez, 0.6f);
            auto jewel = lens.expanded (lens.getWidth() * 0.06f);
            const float jr = jewel.getWidth() * 0.5f;
            for (int k = 0; k < 8; ++k)
            {
                Path facet;
                const float a0 = (float) k * MathConstants<float>::twoPi / 8.0f, a1 = a0 + MathConstants<float>::twoPi / 8.0f;
                facet.startNewSubPath (c);
                facet.lineTo (c.getPointOnCircumference (jr, a0));
                facet.lineTo (c.getPointOnCircumference (jr, a1));
                facet.closeSubPath();
                const float shade = 0.5f + 0.5f * std::cos (a0 + 2.4f);
                g.setColour (mid.interpolatedWith (hot, shade * (0.4f + 0.6f * b)).darker (0.25f * (1.0f - shade)));
                g.fillPath (facet);
            }
            g.setColour (Colours::white.withAlpha (0.25f + 0.4f * b));
            g.fillEllipse (c.x - jr * 0.25f, c.y - jr * 0.25f, jr * 0.5f, jr * 0.5f);
            break;
        }
        case 2:   // flat square indicator
        {
            g.setColour (Colour (0xff121212));
            g.fillRect (r);
            auto win = r.reduced (r.getWidth() * 0.16f);
            ColourGradient cg (hot, win.getX(), win.getY(), mid.darker (0.3f), win.getX(), win.getBottom(), false);
            g.setGradientFill (cg);
            g.fillRect (win);
            g.setColour (Colours::white.withAlpha (0.15f + 0.25f * b));
            g.fillRect (win.getX(), win.getY(), win.getWidth(), win.getHeight() * 0.25f);
            g.setColour (Colours::black);
            g.drawRect (win, 0.6f);
            break;
        }
        case 3:   // small neon glow bulb behind clear glass
        {
            ColourGradient bz (Colour (0xff3a3936), r.getX(), r.getY(), Colour (0xff0d0d0c), r.getX(), r.getBottom(), false);
            g.setGradientFill (bz);
            g.fillEllipse (r);
            auto glass = r.reduced (r.getWidth() * 0.14f);
            g.setColour (Colour (0xff22201e).interpolatedWith (on.withMultipliedSaturation (0.6f), b * 0.35f));
            g.fillEllipse (glass);
            // glowing gas between two electrodes
            const auto orange = on.interpolatedWith (Colour (0xffff7a2a), 0.45f);
            g.setColour (orange.withAlpha (0.15f + 0.85f * b));
            g.fillEllipse (c.x - glass.getWidth() * 0.26f, c.y - glass.getHeight() * 0.12f, glass.getWidth() * 0.52f, glass.getHeight() * 0.24f);
            g.setColour (Colour (0xff8a8782));
            g.fillRect (c.x - glass.getWidth() * 0.32f, c.y - 0.5f, glass.getWidth() * 0.12f, 1.0f);
            g.fillRect (c.x + glass.getWidth() * 0.20f, c.y - 0.5f, glass.getWidth() * 0.12f, 1.0f);
            g.setColour (Colours::white.withAlpha (0.3f));
            g.fillEllipse (glass.getX() + glass.getWidth() * 0.2f, glass.getY() + glass.getHeight() * 0.12f, glass.getWidth() * 0.3f, glass.getHeight() * 0.2f);
            break;
        }
    }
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
    const int variant = getStyle (stPlate);
    Colour textCol = Colour (0xff1b1a18), lipCol = Colours::white.withAlpha (0.5f);
    switch (variant)
    {
        default:
        case 0: drawMetal (g, r, Colour (0xffaaa89f)); break;
        case 1:   // black enamel, white letters
        {
            ColourGradient cg (Colour (0xff34332f), r.getX(), r.getY(), Colour (0xff0c0c0b), r.getX(), r.getBottom(), false);
            g.setGradientFill (cg);
            g.fillRect (r);
            ColourGradient gl (Colours::white.withAlpha (0.16f), r.getX(), r.getY(), Colours::white.withAlpha (0.0f), r.getX(), r.getCentreY(), false);
            g.setGradientFill (gl);
            g.fillRect (r.withHeight (r.getHeight() * 0.5f));
            textCol = colours::paint; lipCol = Colours::black.withAlpha (0.6f);
            break;
        }
        case 2: drawMetal (g, r, Colour (0xffb08d45)); textCol = Colour (0xff2a1d08); break;   // brass
        case 3:   // red painted steel
        {
            ColourGradient cg (colours::signalRed.brighter (0.2f), r.getX(), r.getY(), colours::signalRed.darker (0.5f), r.getX(), r.getBottom(), false);
            g.setGradientFill (cg);
            g.fillRect (r);
            g.setFillType (FillType (tex->grime(), AffineTransform::scale (0.6f).translated (r.getX(), r.getY())));
            g.setOpacity (0.25f);
            g.fillRect (r);
            g.setOpacity (1.0f);
            textCol = colours::paint; lipCol = Colours::black.withAlpha (0.45f);
            break;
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
        g.setColour (lipCol);
        g.drawFittedText (t, area.translated (0.0f, 0.8f).toNearestInt(), Justification::centredLeft, 1, 0.7f);
        g.setColour (textCol);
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

    drawKnobBody (g, c, knobR, angle, small);

    if (s.isMouseOverOrDragging() && s.isEnabled())
    {
        g.setColour (colours::ochre.withAlpha (0.55f));
        g.drawEllipse (c.x - knobR - 2.0f, c.y - knobR - 2.0f, (knobR + 2.0f) * 2.0f, (knobR + 2.0f) * 2.0f, 1.2f);
    }
}

//==============================================================================
const char* BetonLookAndFeel::elementName (int e)
{
    static const char* names[numStyleElements] = { "Concrete", "Knobs", "Toggle switches", "Step keys", "Lamps",
                                                   "Nameplates", "Counters", "VU meters", "Logo", "Lettering" };
    return names[jlimit (0, numStyleElements - 1, e)];
}

const char* BetonLookAndFeel::variantName (int e, int v)
{
    static const char* names[numStyleElements][numVariants] = {
        { "Board-Formed", "Smooth Light", "Weathered Dark", "Exposed Aggregate" },
        { "Bakelite", "Chicken Head", "Machined Aluminium", "Fluted Military" },
        { "Chrome Bat", "Black Paddle", "Rocker", "Guarded" },
        { "Steel Key", "Rubber + LED Strip", "Ivory Key", "Illuminated Cap" },
        { "Round Lens", "Jewel", "Square Indicator", "Neon Bulb" },
        { "Polished Aluminium", "Black Enamel", "Brass", "Red Painted Steel" },
        { "Black Drum", "White Drum", "Nixie", "Red LED" },
        { "Cream Paper", "White", "Amber Backlit", "Green Backlit" },
        { "Black Plate + Red Band", "Red Plate", "Painted on Concrete", "Ochre Plate" },
        { "Stencil (Cut)", "Plain Paint", "Military Stencil", "Cast in Concrete" },
    };
    return names[jlimit (0, numStyleElements - 1, e)][jlimit (0, numVariants - 1, v)];
}

void BetonLookAndFeel::drawKnobBody (Graphics& g, Point<float> c, float knobR, float angle, bool small) const
{
    auto contactShadow = [&] (const Path& shape)
    {
        DropShadow (Colours::black.withAlpha (0.6f), small ? 4 : 7, { 2, small ? 3 : 5 }).drawForPath (g, shape);
    };
    auto disc = [&] (float r) { Path p; p.addEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f); return p; };
    auto glossSpot = [&] (float r, float alpha)
    {
        const auto hl = Point<float> (c.x - r * 0.42f, c.y - r * 0.48f);
        ColourGradient spot (Colours::white.withAlpha (alpha), hl.x, hl.y, Colours::white.withAlpha (0.0f), hl.x + r * 0.35f, hl.y, true);
        g.setGradientFill (spot);
        g.fillEllipse (hl.x - r * 0.35f, hl.y - r * 0.35f, r * 0.7f, r * 0.7f);
    };
    auto pointer = [&] (float from, float to, float width, Colour col)
    {
        Path p;
        p.addRectangle (-width * 0.5f, -knobR * to, width, knobR * (to - from));
        p.applyTransform (AffineTransform::rotation (angle).translated (c));
        g.setColour (col);
        g.fillPath (p);
    };

    switch (getStyle (stKnob))
    {
        default:
        case 0:   // ---- black bakelite with knurled skirt
        {
            contactShadow (disc (knobR));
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
            const float capR = knobR * 0.80f;
            ColourGradient cap (Colour (0xff4d4b48), c.x - capR * 0.7f, c.y - capR * 0.8f, Colour (0xff080808), c.x + capR * 0.6f, c.y + capR, true);
            g.setGradientFill (cap);
            g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
            g.setColour (Colours::black);
            g.drawEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);
            Path gloss;
            gloss.addCentredArc (c.x, c.y, capR * 0.78f, capR * 0.78f, 0.0f, -2.2f, -0.4f, true);
            g.setColour (Colours::white.withAlpha (0.14f));
            g.strokePath (gloss, PathStrokeType (capR * 0.18f));
            glossSpot (capR, 0.22f);
            pointer (0.36f, 0.98f, jmax (2.0f, knobR * 0.13f), colours::paint);
            break;
        }

        case 1:   // ---- chicken-head pointer knob (test-equipment style)
        {
            const float baseR = knobR * 0.78f;
            // tapered bar: wide at the back, narrow at the tip
            Path head;
            head.startNewSubPath (-knobR * 0.30f, knobR * 0.42f);
            head.lineTo (-knobR * 0.13f, -knobR * 1.02f);
            head.lineTo (knobR * 0.13f, -knobR * 1.02f);
            head.lineTo (knobR * 0.30f, knobR * 0.42f);
            head.closeSubPath();
            head.addEllipse (-knobR * 0.36f, -knobR * 0.36f, knobR * 0.72f, knobR * 0.72f);
            head.applyTransform (AffineTransform::rotation (angle).translated (c));

            Path shadowShape = disc (baseR);
            shadowShape.addPath (head);
            contactShadow (shadowShape);

            // round skirt
            ColourGradient sk (Colour (0xff383633), c.x - baseR, c.y - baseR, Colour (0xff060606), c.x + baseR * 0.7f, c.y + baseR, false);
            g.setGradientFill (sk);
            g.fillEllipse (c.x - baseR, c.y - baseR, baseR * 2.0f, baseR * 2.0f);
            g.setColour (Colours::black);
            g.drawEllipse (c.x - baseR, c.y - baseR, baseR * 2.0f, baseR * 2.0f, 1.0f);
            Path rim;
            rim.addCentredArc (c.x, c.y, baseR * 0.9f, baseR * 0.9f, 0.0f, -2.3f, -0.3f, true);
            g.setColour (Colours::white.withAlpha (0.10f));
            g.strokePath (rim, PathStrokeType (baseR * 0.12f));

            // the head: glossy bakelite with a ridge highlight
            ColourGradient hg (Colour (0xff57544f), c.x - knobR * 0.6f, c.y - knobR * 0.6f, Colour (0xff0a0a0a), c.x + knobR * 0.6f, c.y + knobR * 0.6f, false);
            g.setGradientFill (hg);
            g.fillPath (head);
            pointer (0.30f, 0.94f, jmax (1.8f, knobR * 0.08f), colours::paint);
            glossSpot (knobR * 0.55f, 0.25f);
            break;
        }

        case 2:   // ---- machined aluminium cap in a black grip ring
        {
            contactShadow (disc (knobR));
            // matte black grip ring
            ColourGradient ring (Colour (0xff2c2b29), c.x - knobR, c.y - knobR, Colour (0xff070707), c.x + knobR, c.y + knobR, false);
            g.setGradientFill (ring);
            g.fillEllipse (c.x - knobR, c.y - knobR, knobR * 2.0f, knobR * 2.0f);
            g.setColour (Colours::black);
            g.drawEllipse (c.x - knobR, c.y - knobR, knobR * 2.0f, knobR * 2.0f, 1.0f);

            // chamfer
            const float chR = knobR * 0.80f, topR = knobR * 0.70f;
            ColourGradient ch (Colour (0xfff4f3ee), c.x - chR, c.y - chR, Colour (0xff55534e), c.x + chR, c.y + chR, false);
            g.setGradientFill (ch);
            g.fillEllipse (c.x - chR, c.y - chR, chR * 2.0f, chR * 2.0f);

            // polished face: smooth tone with a soft diagonal specular band (no machining lines)
            ColourGradient face (Colour (0xffd9d8d2), c.x - topR, c.y - topR, Colour (0xff8f8d87), c.x + topR, c.y + topR, false);
            face.addColour (0.42, Colour (0xffc4c2bb));
            face.addColour (0.50, Colour (0xfff2f1ec));
            face.addColour (0.58, Colour (0xffb5b3ac));
            g.setGradientFill (face);
            g.fillEllipse (c.x - topR, c.y - topR, topR * 2.0f, topR * 2.0f);
            g.setColour (Colours::black.withAlpha (0.35f));
            g.drawEllipse (c.x - topR, c.y - topR, topR * 2.0f, topR * 2.0f, 0.8f);

            // engraved black index line + dot
            pointer (0.18f, 0.66f, jmax (1.8f, knobR * 0.09f), Colour (0xff141414));
            const auto dot = c.getPointOnCircumference (knobR * 0.90f, angle);
            g.setColour (colours::paint);
            g.fillEllipse (dot.x - knobR * 0.06f, dot.y - knobR * 0.06f, knobR * 0.12f, knobR * 0.12f);
            break;
        }

        case 3:   // ---- fluted military knob, olive-grey bakelite, red index
        {
            const int flutes = small ? 8 : 10;
            Path body;
            const int pts = 120;
            for (int i = 0; i <= pts; ++i)
            {
                const float t = (float) i / (float) pts * MathConstants<float>::twoPi;
                const float r = knobR * (0.92f + 0.08f * std::cos ((float) flutes * (t - angle)));
                const auto pt = c.getPointOnCircumference (r, t);
                if (i == 0) body.startNewSubPath (pt); else body.lineTo (pt);
            }
            body.closeSubPath();
            contactShadow (body);
            ColourGradient bg (Colour (0xff4a5146), c.x - knobR, c.y - knobR, Colour (0xff0e110d), c.x + knobR * 0.7f, c.y + knobR, false);
            g.setGradientFill (bg);
            g.fillPath (body);
            g.setColour (Colours::black);
            g.strokePath (body, PathStrokeType (1.0f));

            // flute shading: light on the upper-left facing flanks
            for (int f = 0; f < flutes; ++f)
            {
                const float a = angle + (float) f / (float) flutes * MathConstants<float>::twoPi;
                const float lightness = 0.5f + 0.5f * std::cos (a + 2.3f);
                const auto p1 = c.getPointOnCircumference (knobR * 0.70f, a);
                const auto p2 = c.getPointOnCircumference (knobR * 0.96f, a);
                g.setColour (Colours::white.withAlpha (0.03f + 0.12f * lightness));
                g.drawLine ({ p1, p2 }, knobR * 0.10f);
            }

            const float capR = knobR * 0.64f;
            ColourGradient cap (Colour (0xff5a6155), c.x - capR * 0.7f, c.y - capR * 0.8f, Colour (0xff141712), c.x + capR * 0.6f, c.y + capR, true);
            g.setGradientFill (cap);
            g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
            g.setColour (Colours::black.withAlpha (0.8f));
            g.drawEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);
            glossSpot (capR, 0.16f);
            pointer (0.10f, 0.97f, jmax (2.2f, knobR * 0.12f), colours::signalRed.brighter (0.15f));
            break;
        }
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

    // counter window; the digits roll to new values. Variants: black drum, white drum, nixie, red LED
    const int variant = getStyle (stCounter);
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (1.0f);
    g.setColour (Colour (0xff2c2b28));
    g.fillRect (r);
    auto drum = r.reduced (2.0f);

    Colour face, text, accent, offscale, shade;
    float glowAmount = 0.0f;
    switch (variant)
    {
        default:
        case 0: face = Colour (0xff0a0a0a); text = colours::paint; accent = colours::ochreLight; offscale = Colour (0xffd0605a); shade = Colours::black.withAlpha (0.85f); break;
        case 1: face = Colour (0xffe8e3d4); text = Colour (0xff141414); accent = Colour (0xff8a5a00); offscale = colours::signalRed; shade = Colours::black.withAlpha (0.45f); break;
        case 2: face = Colour (0xff120c0a); text = Colour (0xffff9a3c); accent = Colour (0xffffb35c); offscale = Colour (0xffff5a3c); shade = Colours::black.withAlpha (0.6f); glowAmount = 1.0f; break;
        case 3: face = Colour (0xff1a0505); text = Colour (0xffff3b2e); accent = Colour (0xffff6b3e); offscale = Colour (0xffffb0a0); shade = Colours::black.withAlpha (0.35f); glowAmount = 0.7f; break;
    }
    g.setColour (face);
    g.fillRect (drum);
    if (variant == 2)
    {
        // nixie mesh
        g.setColour (Colour (0xff3a2a20).withAlpha (0.5f));
        for (float yy = drum.getY() + 2.0f; yy < drum.getBottom(); yy += 3.0f)
            g.fillRect (drum.getX(), yy, drum.getWidth(), 0.5f);
    }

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

    Colour col = text;
    if (signedDisplay && to != 0) col = accent;
    if (s.getProperties()["offscale"]) col = offscale;   // will be snapped to the scale

    g.setFont (variant == 3 ? stencilFont (jmin (drum.getHeight() * 0.58f, drum.getWidth() * 0.45f))
                            : grotesk (jmin (drum.getHeight() * 0.62f, drum.getWidth() * 0.5f)));
    auto drawDigits = [&] (const String& str, Rectangle<float> area, Colour c)
    {
        if (glowAmount > 0.0f)
        {
            g.setColour (c.withMultipliedAlpha (0.25f * glowAmount));
            for (auto off : { Point<float> (-1.0f, 0.0f), Point<float> (1.0f, 0.0f), Point<float> (0.0f, -1.0f), Point<float> (0.0f, 1.0f) })
                g.drawFittedText (str, area.translated (off.x, off.y).toNearestInt(), Justification::centred, 1, 0.6f);
        }
        g.setColour (c);
        g.drawFittedText (str, area.toNearestInt(), Justification::centred, 1, 0.6f);
    };
    {
        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (drum.toNearestInt());
        if (glowAmount > 0.0f)
        {
            ColourGradient halo (col.withAlpha (0.18f * glowAmount), drum.getCentreX(), drum.getCentreY(),
                                 col.withAlpha (0.0f), drum.getCentreX() + drum.getWidth() * 0.6f, drum.getCentreY(), true);
            g.setGradientFill (halo);
            g.fillRect (drum);
        }
        if (t < 1.0f && from != to)
        {
            const float e = 1.0f - std::pow (1.0f - t, 3.0f);            // ease-out
            const float dir = to > from ? -1.0f : 1.0f;                   // up when counting up
            const float off = drum.getHeight() * e;
            drawDigits (textOf (from), drum.translated (0.0f, dir * off), text.withMultipliedAlpha (1.0f - e));
            drawDigits (textOf (to), drum.translated (0.0f, -dir * (drum.getHeight() - off)), col.withMultipliedAlpha (e));
        }
        else
        {
            drawDigits (textOf (to), drum, col);
        }
        // drum curvature / window depth: shaded top and bottom
        ColourGradient cg (shade, drum.getX(), drum.getY(), shade, drum.getX(), drum.getBottom(), false);
        cg.addColour (0.3, Colours::transparentBlack);
        cg.addColour (0.7, Colours::transparentBlack);
        g.setGradientFill (cg);
        g.fillRect (drum);
        g.setColour (Colours::white.withAlpha (variant == 1 ? 0.25f : 0.06f));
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
        // massive step key, pressed in when on. Variants: steel key, rubber + LED strip, ivory key, illuminated cap
        const int variant = getStyle (stKey);
        const Colour lampCol = lampColourOf (b, colours::ochreLight);
        const float press = b.getProperties().getWithDefault ("press", (on || down) ? 1.0f : 0.0f);
        auto key = r.reduced (2.0f).withTrimmedBottom (2.0f);
        DropShadow (Colours::black.withAlpha (0.55f), 3, { 1, (int) std::lround (3.0f - press * 1.5f) }).drawForRectangle (g, key.toNearestInt());
        key = key.translated (0.0f, press * 2.0f);

        Colour top, bottom;
        switch (variant)
        {
            default:
            case 0: { const Colour base = Colour (0xff53524d).interpolatedWith (Colour (0xff3a3936), press); top = base.brighter (0.28f); bottom = base.darker (0.55f); break; }
            case 1: { const Colour base = Colour (0xff222120).interpolatedWith (Colour (0xff181716), press); top = base.brighter (0.25f); bottom = base.darker (0.3f); break; }
            case 2: { const Colour base = Colour (0xffd9d1bc).interpolatedWith (Colour (0xffc4bba4), press); top = base.brighter (0.12f); bottom = base.darker (0.35f); break; }
            case 3: { const Colour base = Colour (0xff3b3a37).interpolatedWith (lampCol.darker (0.4f), glow * 0.9f); top = base.brighter (0.3f); bottom = base.darker (0.5f); break; }
        }
        ColourGradient cg (top, key.getX(), key.getY(), bottom, key.getX(), key.getBottom(), false);
        cg.addColour (0.12, top.interpolatedWith (bottom, 0.2f));
        g.setGradientFill (cg);
        g.fillRect (key);
        g.setColour (Colours::white.withAlpha ((variant == 2 ? 0.35f : 0.18f) - 0.10f * press));
        g.fillRect (key.getX(), key.getY(), key.getWidth(), 1.5f);
        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillRect (key.getX(), key.getBottom() - 1.5f, key.getWidth(), 1.5f);
        g.setColour (Colours::black);
        g.drawRect (key, 1.0f);

        switch (variant)
        {
            default:
            case 0:
            {
                const float ls = jmin (key.getWidth(), key.getHeight()) * 0.42f;
                drawLamp (g, Rectangle<float> (ls, ls).withCentre (key.getCentre()), lampCol, glow);
                break;
            }
            case 1:   // LED strip along the top edge
            {
                auto strip = key.reduced (key.getWidth() * 0.18f, 0.0f).withY (key.getY() + 4.0f).withHeight (jmax (2.5f, key.getHeight() * 0.13f));
                g.setColour (Colour (0xff0a0a0a));
                g.fillRect (strip.expanded (1.0f));
                g.setColour (lampCol.darker (2.0f).interpolatedWith (lampCol.brighter (0.4f), glow));
                g.fillRect (strip);
                if (glow > 0.01f)
                {
                    ColourGradient gl (lampCol.withAlpha (0.35f * glow), strip.getCentreX(), strip.getCentreY(), lampCol.withAlpha (0.0f), strip.getCentreX(), strip.getBottom() + 8.0f, true);
                    g.setGradientFill (gl);
                    g.fillRect (strip.expanded (4.0f, 6.0f));
                }
                break;
            }
            case 2:   // ivory key, small lamp in the corner
            {
                const float ls = jmin (key.getWidth(), key.getHeight()) * 0.34f;
                drawLamp (g, Rectangle<float> (ls, ls).withPosition (key.getRight() - ls - 3.0f, key.getY() + 3.0f), lampCol, glow);
                break;
            }
            case 3:   // the whole translucent cap lights up
            {
                if (glow > 0.01f)
                {
                    ColourGradient gl (lampCol.brighter (0.6f).withAlpha (0.55f * glow), key.getCentreX(), key.getCentreY(),
                                       lampCol.withAlpha (0.08f * glow), key.getRight(), key.getBottom(), true);
                    g.setGradientFill (gl);
                    g.fillRect (key.reduced (1.0f));
                }
                g.setColour (Colours::white.withAlpha (0.12f));
                g.fillRect (key.reduced (3.0f).withHeight (key.getHeight() * 0.3f));
                break;
            }
        }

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
    if (getStyle (stToggle) == 3)
    {
        // guarded switch: red safety frame around the plate
        auto guard = plate.expanded (3.0f, 1.0f);
        g.setColour (colours::signalRed.darker (0.3f));
        g.fillRect (guard);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.drawRect (guard, 1.0f);
        g.setColour (Colours::white.withAlpha (0.2f));
        g.fillRect (guard.getX(), guard.getY(), guard.getWidth(), 1.0f);
    }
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

    drawSwitchLever (g, plate, lever, on);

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

void BetonLookAndFeel::drawSwitchLever (Graphics& g, Rectangle<float> plate, float lever, bool on) const
{
    const auto c = plate.getCentre();
    const float plateW = plate.getWidth(), plateH = plate.getHeight();
    const int variant = getStyle (stToggle);
    const float throwPos = lever * 2.0f - 1.0f;                     // -1 down .. +1 up

    auto hexNut = [&] (float nutR)
    {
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
    };

    if (variant == 2)
    {
        // rocker switch: the pressed half sinks, the top half shows red when on
        auto rocker = plate.reduced (plateW * 0.14f, plateH * 0.22f);
        g.setColour (Colour (0xff050505));
        g.fillRect (rocker.expanded (1.5f));
        auto topHalf = rocker.withHeight (rocker.getHeight() * 0.5f);
        auto botHalf = rocker.withTrimmedTop (rocker.getHeight() * 0.5f);
        const float t = lever;   // 1 = top pressed (on)
        // the red half is lit only when the switch is on
        const Colour red = Colour (0xff3a1512).interpolatedWith (colours::signalRed.brighter (0.25f), t), blk = Colour (0xff2b2a28);
        ColourGradient tg (red.brighter (0.3f - 0.4f * t), topHalf.getX(), topHalf.getY(), red.darker (0.3f + 0.4f * t), topHalf.getX(), topHalf.getBottom(), false);
        g.setGradientFill (tg);
        g.fillRect (topHalf);
        ColourGradient bgr (blk.brighter (0.1f + 0.4f * t), botHalf.getX(), botHalf.getY(), blk.darker (0.6f - 0.3f * t), botHalf.getX(), botHalf.getBottom(), false);
        g.setGradientFill (bgr);
        g.fillRect (botHalf);
        g.setColour (Colours::white.withAlpha (0.25f));
        g.fillRect (on ? botHalf.withHeight (1.0f) : topHalf.withHeight (1.0f));
        g.setColour (Colours::black);
        g.drawRect (rocker, 0.8f);
        g.drawLine (rocker.getX(), rocker.getCentreY(), rocker.getRight(), rocker.getCentreY(), 0.8f);
        // I / O marks
        g.setColour (colours::paint);
        g.fillRect (topHalf.getCentreX() - 0.75f, topHalf.getY() + topHalf.getHeight() * 0.25f, 1.5f, topHalf.getHeight() * 0.5f);
        g.drawEllipse (Rectangle<float> (topHalf.getHeight() * 0.42f, topHalf.getHeight() * 0.42f).withCentre (botHalf.getCentre()), 1.0f);
        return;
    }

    if (variant == 1)
    {
        // black paddle lever on a round chrome bushing
        const float bushR = plateW * 0.24f;
        ColourGradient bg (Colour (0xffeeece5), c.x - bushR, c.y - bushR, Colour (0xff5c5a55), c.x + bushR, c.y + bushR, false);
        g.setGradientFill (bg);
        g.fillEllipse (c.x - bushR, c.y - bushR, bushR * 2.0f, bushR * 2.0f);
        const float len = plateH * 0.38f * jmax (0.3f, std::abs (throwPos));
        const float dir = throwPos >= 0.0f ? -1.0f : 1.0f;
        const float w = plateW * (0.62f + 0.1f * (1.0f - std::abs (throwPos)));
        auto paddle = Rectangle<float> (c.x - w * 0.5f, jmin (c.y, c.y + dir * len), w, std::abs (len));
        g.setColour (Colours::black.withAlpha (0.4f));
        g.fillRect (paddle.translated (1.5f, 2.0f));
        ColourGradient pg (Colour (0xff4a4844), paddle.getX(), paddle.getY(), Colour (0xff0b0b0b), paddle.getRight(), paddle.getBottom(), false);
        g.setGradientFill (pg);
        g.fillRect (paddle);
        g.setColour (Colours::black);
        g.drawRect (paddle, 0.8f);
        const float tipY = dir < 0.0f ? paddle.getY() + 2.0f : paddle.getBottom() - 4.0f;
        g.setColour (colours::paint);
        g.fillRect (paddle.getX() + 2.0f, tipY, paddle.getWidth() - 4.0f, 2.0f);
        return;
    }

    // chrome bat (variants 0 and 3)
    const float nutR = plateW * 0.34f;
    hexNut (nutR);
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
    ColourGradient bgc (Colour (0xfff6f4ee), c.x - wTip, c.y, Colour (0xff6f6d67), c.x + wTip, c.y, false);
    bgc.addColour (0.45, Colour (0xffd9d7d0));
    g.setGradientFill (bgc);
    g.fillPath (bat);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.strokePath (bat, PathStrokeType (0.7f));
    const float tipY = c.y + dir * len;
    g.setColour (Colour (0xffe2e0d8));
    g.fillRect (c.x - wTip * 0.5f, tipY - (dir < 0.0f ? 0.0f : 2.0f), wTip, 2.0f);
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
