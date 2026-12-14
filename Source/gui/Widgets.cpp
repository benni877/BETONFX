#include "Widgets.h"
#include "PluginProcessor.h"

namespace beton::gui
{
using namespace juce;

//==============================================================================
Knob::Knob (BetonProcessor& p, int idx, const String& text, bool small)
    : proc (p), index (idx), param (*p.param (idx)), label (text), isSmall (small)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (small ? 160 : 220);
    if (small) slider.getProperties().set ("style", "small");
    slider.addMouseListener (this, false);
    addAndMakeVisible (slider);
    attachment = std::make_unique<SliderParameterAttachment> (param, slider);
    slider.setDoubleClickReturnValue (true, param.convertFrom0to1 (param.getDefaultValue()));
    slider.setTitle (param.getName (64));
    setTitle (param.getName (64));
}

Knob::~Knob() { slider.removeMouseListener (this); }

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromBottom (isSmall ? 22 : 28);
    const int s = jmin (r.getWidth(), r.getHeight());
    slider.setBounds (r.withSizeKeepingCentre (s, s));
}

void Knob::animate (float dt)
{
    const float target = (float) slider.valueToProportionOfLength (slider.getValue());
    float pos = shownPos;
    if (pos < 0.0f || slider.isMouseButtonDown())
        pos = target;
    else
    {
        pos = approach (pos, target, dt, 0.05f);   // knobs turn visibly on preset changes
        if (std::abs (pos - target) < 0.0008f) pos = target;
    }

    float mod = -1.0f;
    if (proc.macros.isTarget (index))
    {
        // same formula as the audio thread: base + sum (macro * depth)
        const float base = param.getValue();
        float m = base;
        for (int mi = 0; mi < MacroManager::numMacros; ++mi)
        {
            const float mv = proc.param (pid::macro1 + mi)->getValue();
            for (int si = 0; si < MacroManager::slotsPerMacro; ++si)
                if (proc.macros.getTarget (mi, si) == index)
                    m += mv * proc.macros.getDepth (mi, si);
        }
        m = jlimit (0.0f, 1.0f, m);
        if (std::abs (m - base) > 0.004f) mod = m;
    }

    if (std::abs (pos - shownPos) > 1.0e-4f || std::abs (mod - shownMod) > 1.0e-3f)
    {
        shownPos = pos;
        shownMod = mod;
        slider.getProperties().set ("disp", pos);
        slider.getProperties().set ("mod", mod);
        slider.repaint();
    }

    const auto text = param.getCurrentValueAsText();
    if (text != lastText)
    {
        lastText = text;
        repaint (getLocalBounds().removeFromBottom (12));
    }
}

void Knob::paint (Graphics& g)
{
    auto* lf = BetonLookAndFeel::of (*this);
    if (lf == nullptr) return;
    auto r = getLocalBounds().toFloat();
    auto labels = r.removeFromBottom (isSmall ? 22.0f : 28.0f);
    lf->drawStencilText (g, label, labels.removeFromTop (labels.getHeight() * 0.56f), isSmall ? 10.5f : 12.0f,
                         colours::black.withAlpha (0.9f), Justification::centredBottom, true, 0.3f);

    const auto txt = lastText.isNotEmpty() ? lastText : param.getCurrentValueAsText();
    const bool active = slider.isMouseOverOrDragging();
    g.setFont (lf->grotesk (isSmall ? 8.5f : 9.5f));
    if (active)
    {
        const float w = jmin (labels.getWidth(), GlyphArrangement::getStringWidth (g.getCurrentFont(), txt) + 10.0f);
        auto plate = labels.withSizeKeepingCentre (w, labels.getHeight());
        g.setColour (colours::ink);
        g.fillRect (plate);
        g.setColour (colours::ochreLight);
    }
    else
    {
        g.setColour (colours::black.withAlpha (0.55f));
    }
    g.drawFittedText (txt, labels.toNearestInt(), Justification::centred, 1, 0.6f);
}

//==============================================================================
Switch::Switch (BetonProcessor& p, int index, const String& label, const String& subLabel, Colour lamp,
                const String& onText, const String& offText)
{
    setButtonText (subLabel.isNotEmpty() ? label + " / " + subLabel : label);
    getProperties().set ("style", "switch");
    getProperties().set ("lamp", (int64) lamp.getARGB());
    getProperties().set ("onText", onText);
    getProperties().set ("offText", offText);
    attachment = std::make_unique<ButtonParameterAttachment> (*p.param (index), *this);
    lever = glow = getToggleState() ? 1.0f : 0.0f;
    getProperties().set ("lever", lever);
    getProperties().set ("glow", glow);
    setTitle (p.param (index)->getName (64));
}

void Switch::animate (float dt)
{
    const float target = getToggleState() ? 1.0f : 0.0f;
    const float oldLever = lever, oldGlow = glow;
    const float stepAmt = dt / 0.07f;                       // lever throw ~70 ms
    lever = target > lever ? jmin (target, lever + stepAmt) : jmax (target, lever - stepAmt);
    glow = approach (glow, target, dt, target > glow ? 0.035f : 0.16f);   // filament warms up fast, cools slowly
    if (std::abs (glow - target) < 0.002f) glow = target;
    if (std::abs (lever - oldLever) > 1.0e-4f || std::abs (glow - oldGlow) > 1.0e-3f)
    {
        getProperties().set ("lever", lever);
        getProperties().set ("glow", glow);
        repaint();
    }
}

StepKey::StepKey (BetonProcessor& p, int index, Colour lamp)
{
    getProperties().set ("style", "key");
    getProperties().set ("lamp", (int64) lamp.getARGB());
    attachment = std::make_unique<ButtonParameterAttachment> (*p.param (index), *this);
    glow = press = getToggleState() ? 1.0f : 0.0f;
    getProperties().set ("glow", glow);
    getProperties().set ("press", press);
    setTitle (p.param (index)->getName (64));
}

void StepKey::animate (float dt)
{
    const float target = getToggleState() ? 1.0f : 0.0f;
    const float pressTarget = (getToggleState() || isDown()) ? 1.0f : 0.0f;
    const float og = glow, op = press;
    glow = approach (glow, target, dt, target > glow ? 0.03f : 0.14f);
    if (std::abs (glow - target) < 0.002f) glow = target;
    press = approach (press, pressTarget, dt, 0.025f);
    if (std::abs (press - pressTarget) < 0.01f) press = pressTarget;
    if (std::abs (glow - og) > 1.0e-3f || std::abs (press - op) > 1.0e-3f)
    {
        getProperties().set ("glow", glow);
        getProperties().set ("press", press);
        repaint();
    }
}

//==============================================================================
ChoiceKeys::ChoiceKeys (BetonProcessor& p, int index, const StringArray& labels, const String& t)
    : param (*p.param (index)), title (t)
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
    r.removeFromTop (20);
    const int w = r.getWidth() / jmax (1, keys.size());
    for (auto* k : keys)
        k->setBounds (r.removeFromLeft (w).reduced (2, 0));
}

void ChoiceKeys::paint (Graphics& g)
{
    if (auto* lf = BetonLookAndFeel::of (*this))
        lf->drawStencilText (g, title, getLocalBounds().toFloat().removeFromTop (18.0f), 12.0f,
                             colours::black.withAlpha (0.9f), Justification::centredLeft, true, 0.3f);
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
    shown = from = roundToInt (getValue());
    getProperties().set ("rollFrom", from);
    getProperties().set ("rollTo", shown);
    getProperties().set ("rollT", 1.0f);
}

void Counter::animate (float dt)
{
    const int v = roundToInt (getValue());
    if (v != shown)
    {
        from = shown;
        shown = v;
        t = 0.0f;
    }
    if (t < 1.0f)
    {
        t = jmin (1.0f, t + dt / 0.17f);    // the digit drum rolls over ~170 ms
        getProperties().set ("rollFrom", from);
        getProperties().set ("rollTo", shown);
        getProperties().set ("rollT", t);
        repaint();
    }
}

ParamCombo::ParamCombo (BetonProcessor& p, int index, const StringArray& items)
{
    addItemList (items, 1);
    attachment = std::make_unique<ComboBoxParameterAttachment> (*p.param (index), *this);
    setTitle (p.param (index)->getName (64));
}

//==============================================================================
VUMeter::VUMeter (std::atomic<float>* l, const String& text) : levels (l), label (text)
{
    setOpaque (true);
}

float VUMeter::vuToPos (float vu) noexcept
{
    // VU scales are linear in voltage
    const float lo = std::pow (10.0f, -20.0f / 20.0f), hi = std::pow (10.0f, 3.0f / 20.0f);
    return (std::pow (10.0f, vu / 20.0f) - lo) / (hi - lo);
}

void VUMeter::animate (float dt)
{
    const float rms = 0.5f * (levels[0].load() + levels[1].load());
    const float vu = jlimit (-22.0f, 4.0f, Decibels::gainToDecibels (rms, -100.0f) + 18.0f);
    const float target = jlimit (-0.04f, 1.06f, vuToPos (vu));

    // spring-mass needle: ~300 ms rise with a little overshoot, like a real movement
    const float k = 170.0f, c = 19.0f;
    const int sub = 4;
    const float h = jmin (dt, 0.05f) / (float) sub;
    const float old = pos;
    for (int i = 0; i < sub; ++i)
    {
        const float a = k * (target - pos) - c * vel;
        vel += a * h;
        pos += vel * h;
    }
    pos = jlimit (-0.05f, 1.08f, pos);   // end stops
    const float og = peakGlow;
    peakGlow = approach (peakGlow, vu > 0.0f ? 1.0f : 0.0f, dt, vu > 0.0f ? 0.03f : 0.35f);
    if (std::abs (pos - old) > 1.0e-4f || std::abs (peakGlow - og) > 1.0e-3f)
        repaint();
}

void VUMeter::paint (Graphics& g)
{
    auto* lf = BetonLookAndFeel::of (*this);
    auto r = getLocalBounds().toFloat();

    // black bakelite housing with a soft bevel
    g.setColour (Colour (0xff0e0e0e));
    g.fillRect (r);
    ColourGradient hg (Colour (0xff3c3b38), r.getX(), r.getY(), Colour (0xff070707), r.getX(), r.getBottom(), false);
    hg.addColour (0.08, Colour (0xff2a2927));
    g.setGradientFill (hg);
    g.fillRect (r.reduced (2.0f));
    g.setColour (Colours::white.withAlpha (0.12f));
    g.fillRect (r.getX() + 2.0f, r.getY() + 2.0f, r.getWidth() - 4.0f, 1.0f);
    if (lf != nullptr)
    {
        lf->drawScrew (g, { r.getX() + 7.0f, r.getY() + 7.0f }, 3.2f, 0.4f);
        lf->drawScrew (g, { r.getRight() - 7.0f, r.getY() + 7.0f }, 3.2f, 1.9f);
        lf->drawScrew (g, { r.getX() + 7.0f, r.getBottom() - 7.0f }, 3.2f, 2.6f);
        lf->drawScrew (g, { r.getRight() - 7.0f, r.getBottom() - 7.0f }, 3.2f, 0.9f);
    }

    // face: cream paper, white, amber backlit or green backlit
    const int variant = lf != nullptr ? lf->getStyle (BetonLookAndFeel::stVU) : 0;
    Colour faceLight, faceDark, ink = colours::ink, needleCol = colours::black, redZone = colours::signalRed;
    switch (variant)
    {
        default:
        case 0: faceLight = Colour (0xffeee2bd); faceDark = Colour (0xffc6b17c); break;
        case 1: faceLight = Colour (0xfff7f5ef); faceDark = Colour (0xffd3cfc4); break;
        case 2: faceLight = Colour (0xff8a5414); faceDark = Colour (0xff1e1206); ink = Colour (0xffffcf7a); needleCol = Colour (0xfffff2d6); redZone = Colour (0xffff5b3a); break;
        case 3: faceLight = Colour (0xffd5eab0); faceDark = Colour (0xff86a865); ink = Colour (0xff15220f); needleCol = Colour (0xff0c120a); break;
    }
    auto face = r.reduced (14.0f, 12.0f);
    ColourGradient fg (faceLight, face.getCentreX(), face.getY() + face.getHeight() * 0.35f,
                       faceDark, face.getX(), face.getBottom(), true);
    g.setGradientFill (fg);
    g.fillRect (face);

    const Point<float> pivot (face.getCentreX(), face.getBottom() + face.getHeight() * 0.28f);
    const float radius = face.getHeight() * 0.98f;
    const float aMin = -0.80f, aMax = 0.80f;
    auto angleOfPos = [&] (float p) { return aMin + (aMax - aMin) * p; };
    auto angleOf = [&] (float vu) { return angleOfPos (vuToPos (vu)); };

    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (face.toNearestInt());

        Path arc;
        arc.addCentredArc (pivot.x, pivot.y, radius * 0.86f, radius * 0.86f, 0.0f, aMin, angleOf (0.0f), true);
        g.setColour (ink);
        g.strokePath (arc, PathStrokeType (1.4f));
        Path red;
        red.addCentredArc (pivot.x, pivot.y, radius * 0.875f, radius * 0.875f, 0.0f, angleOf (0.0f), aMax, true);
        g.setColour (redZone);
        g.strokePath (red, PathStrokeType (4.0f));

        const int marks[] = { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 };
        for (int m : marks)
        {
            const float a = angleOf ((float) m);
            const auto p1 = pivot.getPointOnCircumference (radius * 0.86f, a);
            const auto p2 = pivot.getPointOnCircumference (radius * (m == 0 || m == -20 ? 0.98f : 0.94f), a);
            g.setColour (m > 0 ? redZone : ink);
            g.drawLine ({ p1, p2 }, 1.3f);
            const bool labelled = m == -20 || m == -10 || m == -7 || m == -5 || m == -3 || m == 0 || m == 3;
            if (lf != nullptr && labelled)
            {
                const auto tp = pivot.getPointOnCircumference (radius * 1.06f, a);
                g.setFont (lf->grotesk (8.0f));
                g.drawText ((m > 0 ? "+" : "") + String (m), Rectangle<float> (24.0f, 10.0f).withCentre (tp).toNearestInt(), Justification::centred);
            }
        }

        if (lf != nullptr)
        {
            g.setColour (ink);
            g.setFont (lf->grotesk (15.0f));
            g.drawText ("VU", face.withTrimmedTop (face.getHeight() * 0.48f).withHeight (18.0f).toNearestInt(), Justification::centred);
            g.setFont (lf->grotesk (8.5f));
            g.drawText (label, face.withTrimmedTop (face.getHeight() * 0.74f).withHeight (12.0f).toNearestInt(), Justification::centred);
        }

        // needle with a soft shadow on the paper
        const float a = angleOfPos (pos);
        const auto tip = pivot.getPointOnCircumference (radius * 0.97f, a);
        g.setColour (Colours::black.withAlpha (0.18f));
        g.drawLine ({ pivot.translated (2.5f, 1.5f), tip.translated (2.5f, 1.5f) }, 2.2f);
        g.setColour (needleCol);
        g.drawLine ({ pivot, tip }, 1.3f);

        // depth: the bezel shades the top of the face, the glass reflects
        ColourGradient sh (Colours::black.withAlpha (0.35f), face.getX(), face.getY(), Colours::transparentBlack, face.getX(), face.getY() + 10.0f, false);
        g.setGradientFill (sh);
        g.fillRect (face.withHeight (10.0f));
        Path glare;
        glare.startNewSubPath (face.getX(), face.getY());
        glare.lineTo (face.getX() + face.getWidth() * 0.62f, face.getY());
        glare.lineTo (face.getX() + face.getWidth() * 0.30f, face.getBottom());
        glare.lineTo (face.getX(), face.getBottom());
        glare.closeSubPath();
        ColourGradient gl (Colours::white.withAlpha (0.16f), face.getX(), face.getY(),
                           Colours::white.withAlpha (0.0f), face.getX() + face.getWidth() * 0.45f, face.getY() + face.getHeight() * 0.7f, false);
        g.setGradientFill (gl);
        g.fillPath (glare);
    }
    g.setColour (Colours::black);
    g.drawRect (face, 1.0f);

    // pivot cover
    auto cover = Rectangle<float> (face.getWidth() * 0.32f, 7.0f).withCentre ({ face.getCentreX(), face.getBottom() - 3.5f });
    ColourGradient cg (Colour (0xff2b2a28), cover.getX(), cover.getY(), Colour (0xff0b0b0b), cover.getX(), cover.getBottom(), false);
    g.setGradientFill (cg);
    g.fillRect (cover);

    if (lf != nullptr)
        lf->drawLamp (g, Rectangle<float> (9.0f, 9.0f).withCentre ({ face.getRight() - 9.0f, face.getY() + 9.0f }),
                      colours::signalRed, peakGlow);
}

//==============================================================================
PilotLamp::PilotLamp (const String& l, Colour c, std::function<float()> lv)
    : label (l), colour (c), level (std::move (lv))
{
}

void PilotLamp::animate (float dt)
{
    const float target = jlimit (0.0f, 1.0f, level ? level() : 1.0f);
    const float og = glow, of = flicker;
    glow = approach (glow, target, dt, target > glow ? 0.03f : 0.2f);
    flicker = approach (flicker, (rng.nextFloat() - 0.5f) * 0.08f, dt, 0.05f);   // incandescent filament shimmer
    if (std::abs (glow - og) > 1.0e-3f || std::abs (flicker - of) > 2.0e-3f)
        repaint();
}

void PilotLamp::paint (Graphics& g)
{
    auto* lf = BetonLookAndFeel::of (*this);
    if (lf == nullptr) return;
    auto r = getLocalBounds().toFloat();
    auto text = r.removeFromBottom (11.0f);
    const float s = jmin (r.getWidth(), r.getHeight()) * 0.62f;
    lf->drawLamp (g, Rectangle<float> (s, s).withCentre (r.getCentre()), colour, jlimit (0.0f, 1.0f, glow * (1.0f + flicker)));
    g.setFont (lf->grotesk (8.0f));
    g.setColour (colours::paint.withAlpha (0.75f));
    g.drawText (label, text.toNearestInt(), Justification::centred);
}

//==============================================================================
TapeDeck::TapeDeck (BetonProcessor& p) : proc (p)
{
    setOpaque (true);
}

void TapeDeck::animate (float dt)
{
    speed = approach (speed, proc.getHeadSpeed(), dt, 0.06f);
    if (std::abs (speed) < 1.0e-4f) return;
    // the tape runs at constant linear speed: the emptier reel turns faster
    const float base = MathConstants<float>::twoPi * 0.45f * speed * dt;
    angleL = std::fmod (angleL + base / 0.85f, MathConstants<float>::twoPi);
    angleR = std::fmod (angleR + base / 0.55f, MathConstants<float>::twoPi);
    repaint();
}

void TapeDeck::drawReel (Graphics& g, Point<float> c, float r, float pack, float angle) const
{
    // tape pack (oxide brown) behind the flange
    ColourGradient tp (Colour (0xff4a3426), c.x, c.y, Colour (0xff24170f), c.x + r * pack, c.y, true);
    g.setGradientFill (tp);
    g.fillEllipse (c.x - r * pack, c.y - r * pack, r * pack * 2.0f, r * pack * 2.0f);
    g.setColour (Colours::black.withAlpha (0.25f));
    g.drawEllipse (c.x - r * pack * 0.7f, c.y - r * pack * 0.7f, r * pack * 1.4f, r * pack * 1.4f, 0.6f);

    // aluminium flange with three windows
    Path flange;
    flange.addEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    for (int k = 0; k < 3; ++k)
    {
        const float a0 = angle + (float) k * MathConstants<float>::twoPi / 3.0f;
        Path win;
        win.addPieSegment (c.x - r * 0.86f, c.y - r * 0.86f, r * 1.72f, r * 1.72f, a0 + 0.22f, a0 + 1.72f, 0.38f);
        flange.addPath (win);
    }
    flange.setUsingNonZeroWinding (false);
    ColourGradient fl (Colour (0xffe9e8e2), c.x - r * 0.7f, c.y - r * 0.8f, Colour (0xff76746e), c.x + r * 0.8f, c.y + r, true);
    fl.addColour (0.55, Colour (0xffb9b7b0));
    g.setGradientFill (fl);
    g.fillPath (flange);
    g.setColour (Colours::black.withAlpha (0.45f));
    g.strokePath (flange, PathStrokeType (0.7f));

    // specular highlight on the polished metal
    Path sheen;
    sheen.addCentredArc (c.x, c.y, r * 0.93f, r * 0.93f, 0.0f, -2.4f, -0.9f, true);
    g.setColour (Colours::white.withAlpha (0.35f));
    g.strokePath (sheen, PathStrokeType (r * 0.07f));

    // hub with three drive teeth
    const float hub = r * 0.3f;
    ColourGradient hg (Colour (0xff3a3936), c.x - hub, c.y - hub, Colour (0xff0d0d0d), c.x + hub, c.y + hub, false);
    g.setGradientFill (hg);
    g.fillEllipse (c.x - hub, c.y - hub, hub * 2.0f, hub * 2.0f);
    g.setColour (Colour (0xffcfcdc6));
    for (int k = 0; k < 3; ++k)
    {
        Path tooth;
        tooth.addRectangle (-hub * 0.14f, -hub * 0.95f, hub * 0.28f, hub * 0.5f);
        tooth.applyTransform (AffineTransform::rotation (angle + (float) k * MathConstants<float>::twoPi / 3.0f).translated (c));
        g.fillPath (tooth);
    }
    g.setColour (Colour (0xff8e8c86));
    g.fillEllipse (c.x - hub * 0.28f, c.y - hub * 0.28f, hub * 0.56f, hub * 0.56f);
}

void TapeDeck::paint (Graphics& g)
{
    auto* lf = BetonLookAndFeel::of (*this);
    auto r = getLocalBounds().toFloat();

    // black steel window frame
    ColourGradient frame (Colour (0xff2e2d2a), r.getX(), r.getY(), Colour (0xff0c0c0c), r.getX(), r.getBottom(), false);
    g.setGradientFill (frame);
    g.fillRect (r);
    g.setColour (Colours::white.withAlpha (0.10f));
    g.fillRect (r.getX(), r.getY(), r.getWidth(), 1.0f);
    auto win = r.reduced (9.0f, 7.0f);
    g.setColour (Colour (0xff151413));
    g.fillRect (win);

    const float reelR = jmin (win.getHeight() * 0.46f, win.getWidth() * 0.21f);
    const Point<float> lc (win.getX() + win.getWidth() * 0.25f, win.getY() + win.getHeight() * 0.47f);
    const Point<float> rc (win.getX() + win.getWidth() * 0.75f, lc.y);
    const float packL = 0.85f, packR = 0.55f;

    // tape path: packs -> guide rollers -> head
    const float yB = win.getBottom() - 5.0f;
    const Point<float> g1 (win.getCentreX() - win.getWidth() * 0.12f, yB), g2 (win.getCentreX() + win.getWidth() * 0.12f, yB);
    Path tape;
    tape.startNewSubPath (lc.x - reelR * packL * 0.2f, lc.y + reelR * packL);
    tape.lineTo (g1);
    tape.lineTo (g2);
    tape.lineTo (rc.x + reelR * packR * 0.2f, rc.y + reelR * packR);
    g.setColour (Colour (0xff3b2a1e));
    g.strokePath (tape, PathStrokeType (2.2f));

    drawReel (g, lc, reelR, packL, angleL);
    drawReel (g, rc, reelR, packR, angleR);

    // head block and rollers (chrome)
    auto head = Rectangle<float> (14.0f, 9.0f).withCentre ({ win.getCentreX(), yB - 1.0f });
    ColourGradient hg (Colour (0xfff1f0ea), head.getX(), head.getY(), Colour (0xff6f6d67), head.getX(), head.getBottom(), false);
    g.setGradientFill (hg);
    g.fillRect (head);
    for (auto p : { g1, g2 })
    {
        ColourGradient rg (Colour (0xffe5e4de), p.x - 2.0f, p.y - 3.0f, Colour (0xff55534e), p.x + 3.0f, p.y + 3.0f, true);
        g.setGradientFill (rg);
        g.fillEllipse (p.x - 3.5f, p.y - 3.5f, 7.0f, 7.0f);
    }

    // glass
    ColourGradient gl (Colours::white.withAlpha (0.10f), win.getX(), win.getY(), Colours::white.withAlpha (0.0f), win.getX() + win.getWidth() * 0.4f, win.getBottom(), false);
    g.setGradientFill (gl);
    g.fillRect (win.withWidth (win.getWidth() * 0.55f));
    ColourGradient sh (Colours::black.withAlpha (0.5f), win.getX(), win.getY(), Colours::transparentBlack, win.getX(), win.getY() + 8.0f, false);
    g.setGradientFill (sh);
    g.fillRect (win.withHeight (8.0f));
    g.setColour (Colours::black);
    g.drawRect (win, 1.0f);

    if (lf != nullptr)
    {
        lf->drawScrew (g, { r.getX() + 4.5f, r.getY() + 4.5f }, 2.4f, 0.7f);
        lf->drawScrew (g, { r.getRight() - 4.5f, r.getY() + 4.5f }, 2.4f, 2.1f);
        lf->drawScrew (g, { r.getX() + 4.5f, r.getBottom() - 4.5f }, 2.4f, 1.3f);
        lf->drawScrew (g, { r.getRight() - 4.5f, r.getBottom() - 4.5f }, 2.4f, 0.2f);
    }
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

void ModulePanel::mouseMove (const MouseEvent& e)
{
    setMouseCursor (onPlateClick && plateArea.contains (e.position) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

void ModulePanel::mouseUp (const MouseEvent& e)
{
    if (onPlateClick && plateArea.contains (e.position) && ! e.mouseWasDraggedSinceMouseDown())
        onPlateClick();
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
    g.setColour (Colour (0xff23211f));
    g.fillRect (r);

    // the block: a different, smoother pour of concrete, lit from the top left
    auto block = r.reduced (3.0f);
    Textures::drawRegion (g, lf->slabImage(), block, block + getPosition().toFloat());
    ColourGradient light (Colours::white.withAlpha (0.07f), block.getX(), block.getY(),
                          Colours::black.withAlpha (0.10f), block.getRight(), block.getBottom(), false);
    g.setGradientFill (light);
    g.fillRect (block);
    lf->drawRecess (g, block, 9.0f);

    // screws in the corners, with rust running down from them
    const float sr = 4.5f, inset = 9.5f;
    Random rng ((int64) (getX() * 13 + getY()));
    auto screwWithRust = [&] (Point<float> c)
    {
        const float len = 14.0f + rng.nextFloat() * 26.0f;
        const float w = 2.0f + rng.nextFloat() * 3.0f;
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (block.toNearestInt());
        ColourGradient rust (Colour (0xff7b4a24).withAlpha (0.30f + rng.nextFloat() * 0.15f), c.x, c.y,
                             Colour (0x007b4a24), c.x, c.y + len, false);
        g.setGradientFill (rust);
        g.fillRect (c.x - w * 0.5f + rng.nextFloat() - 0.5f, c.y, w, len);
        g.setColour (Colour (0xff6e3f1d).withAlpha (0.25f));
        g.fillEllipse (c.x - sr * 1.5f, c.y - sr * 1.2f, sr * 3.0f, sr * 2.8f);
        lf->drawScrew (g, c, sr, rng.nextFloat() * 3.0f);
    };
    screwWithRust ({ block.getX() + inset, block.getBottom() - inset - 2.0f });
    screwWithRust ({ block.getRight() - inset, block.getBottom() - inset - 2.0f });
    if (onSwitch == nullptr)
        screwWithRust ({ block.getRight() - inset, block.getY() + inset });

    // nameplate
    const float textW = jmax (GlyphArrangement::getStringWidth (lf->grotesk (16.0f), title),
                              GlyphArrangement::getStringWidth (lf->grotesk (9.5f), number)) + 36.0f;
    const float maxW = block.getWidth() - (onSwitch != nullptr ? 90.0f : 34.0f);
    auto plate = Rectangle<float> (block.getX() + 10.0f, block.getY() + 9.0f,
                                   jmin (maxW, jmax (150.0f, textW)), (float) plateHeight - 10.0f);
    plateArea = plate;
    lf->drawNameplate (g, plate, number, title);
    if (onPlateClick)
    {
        // small engraved arrow: the plate opens the module presets
        Path tri;
        const float cx = plate.getRight() - 14.0f, cy = plate.getBottom() - 11.0f;
        tri.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
        g.setColour (Colours::white.withAlpha (0.5f));
        g.fillPath (tri, AffineTransform::translation (0.0f, 0.8f));
        g.setColour (Colour (0xff1b1a18).interpolatedWith (colours::paint, lf->getStyle (BetonLookAndFeel::stPlate) % 2 == 1 ? 1.0f : 0.0f));
        g.fillPath (tri);
    }

    // painted ochre band under the plate (industrial marking), worn
    auto band = Rectangle<float> (block.getX() + 10.0f, plate.getBottom() + 6.0f, block.getWidth() - 20.0f, 3.0f);
    g.setColour (colours::ochre.withAlpha (0.8f));
    g.fillRect (band);
    g.setFillType (FillType (lf->textures().grime(), AffineTransform::translation ((float) getX() * 0.3f, 0.0f)));
    g.setOpacity (0.5f);
    g.fillRect (band);
    g.setOpacity (1.0f);

    for (const auto& [area, text] : captions)
    {
        auto a = area.toFloat();
        g.setFont (lf->grotesk (9.5f));
        const float tw = GlyphArrangement::getStringWidth (g.getCurrentFont(), text);
        g.setColour (colours::black.withAlpha (0.45f));
        g.fillRect (a.getX(), a.getCentreY(), 6.0f, 1.0f);
        g.fillRect (a.getX() + tw + 16.0f, a.getCentreY(), a.getWidth() - tw - 16.0f, 1.0f);
        g.setColour (colours::black.withAlpha (0.8f));
        g.drawText (text, a.withTrimmedLeft (10.0f).toNearestInt(), Justification::centredLeft);
    }
}
} // namespace beton::gui
