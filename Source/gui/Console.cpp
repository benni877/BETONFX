#include "Console.h"
#include "PluginEditor.h"
#include "MacroPanel.h"
#include "dsp/Scale.h"

namespace beton::gui
{
using namespace juce;

namespace
{
    constexpr float S = layout::assetScale;
    const Colour phosphor (114, 255, 140), phosphorMid (68, 153, 84), phosphorDim (36, 82, 45), tubeBlack (6, 16, 8);
    const Colour ink (24, 22, 20), cream (236, 230, 214), amberText (255, 175, 70);

    template <typename Array>
    int findId (const Array& arr, const String& id)
    {
        for (int i = 0; i < (int) std::size (arr); ++i)
            if (id == arr[(size_t) i].id) return i;
        return -1;
    }

    Rectangle<float> boxOf (const layout::Box& b) { return { b.x, b.y, b.w, b.h }; }

    const layout::Box& glassBox (const char* id)
    {
        const int i = findId (layout::glass, id);
        jassert (i >= 0);
        return layout::glass[(size_t) jmax (0, i)];
    }

    /** Three passes of a box blur (close to a Gaussian) on an ARGB image, in place, with raw pixel access. */
    void boxBlur (Image& img, int radius)
    {
        if (radius < 1) return;
        const int w = img.getWidth(), h = img.getHeight();
        thread_local std::vector<float> buf, tmp;
        buf.resize ((size_t) (w * h * 3)); tmp.resize (buf.size());
        {
            Image::BitmapData bd (img, Image::BitmapData::readOnly);
            for (int y = 0; y < h; ++y)
            {
                auto* p = bd.getLinePointer (y);
                for (int x = 0; x < w; ++x, p += bd.pixelStride)
                {
                    auto* px = reinterpret_cast<const PixelARGB*> (p);
                    auto* d = &buf[(size_t) ((y * w + x) * 3)];
                    d[0] = px->getRed(); d[1] = px->getGreen(); d[2] = px->getBlue();
                }
            }
        }
        auto pass = [&] (const std::vector<float>& src, std::vector<float>& dst, bool horizontal)
        {
            const int n = horizontal ? w : h, lines = horizontal ? h : w;
            const int step = horizontal ? 3 : w * 3;
            const float norm = 1.0f / (float) (2 * radius + 1);
            for (int l = 0; l < lines; ++l)
            {
                const size_t base = (size_t) (horizontal ? l * w * 3 : l * 3);
                for (int c = 0; c < 3; ++c)
                {
                    auto at = [&] (int i) { return src[base + (size_t) (jlimit (0, n - 1, i) * step + c)]; };
                    float acc = 0.0f;
                    for (int i = -radius; i <= radius; ++i) acc += at (i);
                    for (int i = 0; i < n; ++i)
                    {
                        dst[base + (size_t) (i * step + c)] = acc * norm;
                        acc += at (i + radius + 1) - at (i - radius);
                    }
                }
            }
        };
        for (int k = 0; k < 3; ++k) { pass (buf, tmp, true); pass (tmp, buf, false); }
        Image::BitmapData bd (img, Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y)
        {
            auto* p = bd.getLinePointer (y);
            for (int x = 0; x < w; ++x, p += bd.pixelStride)
            {
                const auto* d = &buf[(size_t) ((y * w + x) * 3)];
                reinterpret_cast<PixelARGB*> (p)->setARGB (255, (uint8) jlimit (0, 255, (int) d[0]), (uint8) jlimit (0, 255, (int) d[1]), (uint8) jlimit (0, 255, (int) d[2]));
            }
        }
    }

    std::vector<int> makeBarrel (int w, int h)
    {
        // same distortion as the renderer's tube (k = 0.06)
        std::vector<int> map ((size_t) (w * h), -1);
        const float k = 0.06f;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const float nx = (float) x / (float) w * 2.0f - 1.0f, ny = (float) y / (float) h * 2.0f - 1.0f;
                const float r2 = nx * nx + ny * ny;
                const float sx = ((nx * (1.0f + k * r2)) + 1.0f) / 2.0f * (float) (w - 1);
                const float sy = ((ny * (1.0f + k * r2)) + 1.0f) / 2.0f * (float) (h - 1);
                if (sx >= 0.0f && sx < (float) (w - 1) && sy >= 0.0f && sy < (float) (h - 1))
                    map[(size_t) (y * w + x)] = (int) sy * w + (int) sx;
            }
        return map;
    }

    String twoDigits (int v) { return String (v).paddedLeft ('0', 2); }
    String signed2 (int v) { return (v > 0 ? "+" : (v < 0 ? "-" : " ")) + twoDigits (std::abs (v)); }

    const char* scaleShort[] = { "MAJOR", "MINOR", "DORIAN", "PHRYGIAN", "HARM. MINOR", "PENTA MAJOR", "PENTA MINOR", "CHROMATIC" };
    const char* noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const char* laneNames[] = { "SLICE", "REVERSE", "REPEAT", "MUTE", "PITCH", "TAPE STOP" };
}

//==============================================================================
struct Console::KnobControl : public Slider
{
    KnobControl (BetonProcessor& p, int idx, int layoutIndex)
        : Slider (Slider::RotaryHorizontalVerticalDrag, Slider::NoTextBox), param (idx), layoutIdx (layoutIndex)
    {
        attachment = std::make_unique<SliderParameterAttachment> (*p.param (idx), *this);
        setPopupDisplayEnabled (true, true, nullptr);
        setMouseDragSensitivity (220);
        setVelocityBasedMode (false);
        setDoubleClickReturnValue (true, p.param (idx)->convertFrom0to1 (p.param (idx)->getDefaultValue()));
        setTooltip (pid::name (idx));
        setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    }
    void paint (Graphics&) override {}
    int param, layoutIdx;
    std::unique_ptr<SliderParameterAttachment> attachment;
};

struct Console::HitKey : public Button
{
    HitKey (const String& keyId) : Button (keyId), id (keyId) {}
    void paintButton (Graphics&, bool, bool) override {}
    String id;
};

struct Console::MonitorArea : public Component
{
    explicit MonitorArea (Console& c) : console (c) { setMouseCursor (MouseCursor::PointingHandCursor); }
    void mouseDown (const MouseEvent& e) override { console.monitorMouse (e.position * S, true, false); }
    void mouseDrag (const MouseEvent& e) override { console.monitorMouse (e.position * S, false, true); }
    void mouseUp (const MouseEvent& e) override   { console.monitorMouse (e.position * S, false, false); }
    Console& console;
};

//==============================================================================
Console::Console (BetonProcessor& p, std::function<void (int)> scaleSetter)
    : proc (p), setScale (std::move (scaleSetter))
{
    setOpaque (true);
    frame = assets->bg.createCopy();

    // knobs
    for (int i = 0; i < (int) std::size (layout::knobs); ++i)
    {
        const auto& k = layout::knobs[(size_t) i];
        const int idx = pid::indexOf (k.id);
        jassert (idx >= 0);
        auto ctl = std::make_unique<KnobControl> (p, jmax (0, idx), i);
        const float r = k.r * (k.big ? 1.45f : 1.55f);
        ctl->setBounds (Rectangle<float> (k.cx - r, k.cy - r, 2 * r, 2 * r).toNearestInt());
        addAndMakeVisible (*ctl);
        knobs.push_back (std::move (ctl));
    }
    knobShown.assign (knobs.size(), -1.0f);

    // keys and rockers (lamps only light up)
    const int numLit = (int) std::size (layout::lits);
    litState.assign ((size_t) numLit, -1);
    for (int i = 0; i < numLit; ++i)
    {
        const auto& l = layout::lits[(size_t) i];
        // each lit image may draw into its glow margin, but never over a neighbour
        const float pad = layout::litPad;
        RectangleList<int> clip (toAsset ({ l.x - pad, l.y - pad, l.w + 2 * pad, l.h + 2 * pad }));
        for (int j = 0; j < numLit; ++j)
            if (j != i)
            {
                const auto& o = layout::lits[(size_t) j];
                clip.subtract (toAsset ({ o.x - 1.0f, o.y - 1.0f, o.w + 2.0f, o.h + 4.0f }));
            }
        litClip.push_back (clip);

        if (String (l.kind) == "lamp") continue;
        auto key = std::make_unique<HitKey> (l.id);
        key->setBounds (Rectangle<float> (l.x, l.y, l.w, l.h).toNearestInt());
        key->onClick = [this, id = String (l.id)] { onKey (id); };
        if (String (l.id) == "tim_stop")
        {
            key->onStateChange = [this, k = key.get()]
            {
                const bool down = k->isDown();
                if (down != flag (pid::timStop)) setParam (pid::timStop, down ? 1.0f : 0.0f);
            };
        }
        addAndMakeVisible (*key);
        keys.push_back (std::move (key));
    }

    // preset name: opens the preset menu
    presetBox = std::make_unique<PresetBox> (p);
    presetBox->setAlpha (0.0f);
    const auto& pt = layout::texts[(size_t) findId (layout::texts, "preset")];
    presetBox->setBounds (Rectangle<float> (pt.x - 40.0f, pt.y, pt.w + 40.0f, pt.h).toNearestInt());
    addAndMakeVisible (*presetBox);

    // main monitor
    const auto& mb = glassBox ("crt_main");
    monitorArea = std::make_unique<MonitorArea> (*this);
    monitorArea->setBounds (boxOf (mb).toNearestInt());
    addAndMakeVisible (*monitorArea);

    const auto& sa = assets->glass["crt_main"].area;
    barrelMap = makeBarrel (sa.getWidth(), sa.getHeight());
    const auto& sb = assets->glass["crt_scope"].area;
    barrelMapScope = makeBarrel (sb.getWidth(), sb.getHeight());

    proc.presets.addChangeListener (this);
    proc.macros.addChangeListener (this);

    tick (0.0f);
    startTimerHz (30);
}

Console::~Console()
{
    stopTimer();
    proc.presets.removeChangeListener (this);
    proc.macros.removeChangeListener (this);
}

void Console::resized() {}

void Console::paint (Graphics& g)
{
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (frame, getLocalBounds().toFloat());
}

void Console::advanceAnimations (float seconds)
{
    for (float t = 0.0f; t < seconds; t += 1.0f / 30.0f)
        tick (1.0f / 30.0f);
}

void Console::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes() * 0.001;
    const float dt = lastTick > 0.0 ? (float) jlimit (0.0, 0.1, now - lastTick) : 1.0f / 30.0f;
    lastTick = now;
    tick (dt);
}

//==============================================================================
Rectangle<int> Console::toAsset (Rectangle<float> r)
{
    return (r * S).getSmallestIntegerContainer();
}

void Console::restore (Rectangle<int> r)
{
    r = r.getIntersection (frame.getBounds());
    if (r.isEmpty()) return;
    Image::BitmapData src (assets->bg, r.getX(), r.getY(), r.getWidth(), r.getHeight(), Image::BitmapData::readOnly);
    Image::BitmapData dst (frame, r.getX(), r.getY(), r.getWidth(), r.getHeight(), Image::BitmapData::writeOnly);
    for (int y = 0; y < r.getHeight(); ++y)
        std::memcpy (dst.getLinePointer (y), src.getLinePointer (y), (size_t) (r.getWidth() * src.pixelStride));
}

void Console::restore (const RectangleList<int>& list)
{
    for (auto r : list) restore (r);
}

void Console::markDirty (Rectangle<int> r)
{
    dirty.addWithoutMerging (r);
}

void Console::tint (Image& img, float f)
{
    if (std::abs (f - 1.0f) < 0.005f) return;
    Image::BitmapData bd (img, Image::BitmapData::readWrite);
    for (int y = 0; y < bd.height; ++y)
    {
        auto* p = bd.getLinePointer (y);
        for (int x = 0; x < bd.width; ++x, p += bd.pixelStride)
        {
            auto* px = reinterpret_cast<PixelARGB*> (p);
            px->setARGB (px->getAlpha(), (uint8) jmin (255, roundToInt (px->getRed() * f)),
                         (uint8) jmin (255, roundToInt (px->getGreen() * f)), (uint8) jmin (255, roundToInt (px->getBlue() * f)));
        }
    }
}

float Console::vignetteAt (float x, float y)
{
    // the renderer's vignette C (pool of the window light x lens falloff), on the asset image
    const float W = layout::width * S, H = layout::height * S, X = x * S, Y = y * S;
    const float dp = std::sqrt (std::pow ((X - 0.24f * W) / (1.05f * W), 2.0f) + std::pow ((Y + 0.05f * H) / (1.25f * H), 2.0f));
    float f = 1.06f - 0.40f * std::pow (jmin (dp, 1.2f), 1.5f);
    const float rr = std::sqrt (std::pow ((X / W - 0.5f) * 2.0f, 2.0f) + std::pow ((Y / H - 0.5f) * 2.0f, 2.0f)) / std::sqrt (2.0f);
    return f * (1.0f - 0.42f * std::pow (rr, 2.4f));
}

void Console::applyGlass (const String& id, const Image& content)
{
    auto it = assets->glass.find (id);
    if (it == assets->glass.end()) return;
    const auto& gl = it->second;
    const auto area = gl.area.getIntersection (frame.getBounds());
    const int w = jmin (area.getWidth(), content.getWidth(), gl.a.getWidth());
    const int h = jmin (area.getHeight(), content.getHeight(), gl.a.getHeight());
    Image::BitmapData c (content, Image::BitmapData::readOnly);
    Image::BitmapData a (gl.a, Image::BitmapData::readOnly), m (gl.m, Image::BitmapData::readOnly);
    Image::BitmapData out (frame, area.getX(), area.getY(), w, h, Image::BitmapData::writeOnly);
    for (int y = 0; y < h; ++y)
    {
        auto* cp = c.getLinePointer (y); auto* ap = a.getLinePointer (y); auto* mp = m.getLinePointer (y); auto* op = out.getLinePointer (y);
        for (int x = 0; x < w; ++x, cp += c.pixelStride, ap += a.pixelStride, mp += m.pixelStride, op += out.pixelStride)
        {
            auto* C = reinterpret_cast<const PixelARGB*> (cp); auto* A = reinterpret_cast<const PixelARGB*> (ap);
            auto* M = reinterpret_cast<const PixelARGB*> (mp); auto* O = reinterpret_cast<PixelARGB*> (op);
            auto mix = [] (int av, int cv, int mv) { return (uint8) jmin (255, av + (cv * mv + 127) / 255); };
            O->setARGB (255, mix (A->getRed(), C->getRed(), M->getRed()), mix (A->getGreen(), C->getGreen(), M->getGreen()),
                        mix (A->getBlue(), C->getBlue(), M->getBlue()));
        }
    }
    markDirty (area);
}

//==============================================================================
float Console::value (int i) const { auto* p = proc.param (i); return p->convertFrom0to1 (p->getValue()); }
float Console::normalised (int i) const { return proc.param (i)->getValue(); }

void Console::setParam (int i, float plain)
{
    auto* p = proc.param (i);
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (plain));
    p->endChangeGesture();
}

int Console::currentSteps() const { return choices::stepsValue (roundToInt (value (pid::slcSteps))); }

String Console::keyScaleText() const
{
    return String (noteNames[jlimit (0, 11, roundToInt (value (pid::pitKey)))]) + " " + scaleShort[jlimit (0, 7, roundToInt (value (pid::pitScale)))];
}

int Console::litIndex (const String& id) const { return findId (layout::lits, id); }

//==============================================================================
void Console::drawKnob (int i, float v)
{
    const auto& k = layout::knobs[(size_t) i];
    const int fs = k.big ? ConsoleAssets::knobBigFrame : ConsoleAssets::knobSmallFrame;
    const float c = k.big ? 28.0f : 18.0f;          // knob centre inside its frame (logical)
    const Rectangle<int> r (roundToInt ((k.cx - c) * S), roundToInt ((k.cy - c) * S), fs, fs);
    restore (r);
    const int idx = jlimit (0, ConsoleAssets::knobFrames - 1, roundToInt (v * (float) (ConsoleAssets::knobFrames - 1)));
    auto f = (k.big ? assets->knobBig : assets->knobSmall).getClippedImage ({ 0, idx * fs, fs, fs }).createCopy();
    tint (f, k.tint);
    Graphics g (frame);
    g.drawImageAt (f, r.getX(), r.getY());
    markDirty (r);
}

void Console::drawLit (int i, bool on)
{
    const auto& l = layout::lits[(size_t) i];
    const auto& clip = litClip[(size_t) i];
    restore (clip);
    if (on)
    {
        Graphics g (frame);
        g.reduceClipRegion (clip);
        const auto r = toAsset ({ l.x - layout::litPad, l.y - layout::litPad, 0, 0 });
        g.drawImage (assets->lit, r.getX(), r.getY(), l.atlasW, l.atlasH, 0, l.atlasY, l.atlasW, l.atlasH);
    }
    markDirty (clip.getBounds());
}

void Console::drawText (const String& id, const String& text)
{
    const int ti = findId (layout::texts, id);
    if (ti < 0) return;
    const auto& b = layout::texts[(size_t) ti];
    const auto& st = layout::textStyles[(size_t) ti];
    const auto r = toAsset (boxOf (b)).expanded (1);
    restore (r);
    Graphics g (frame);
    g.reduceClipRegion (r);
    const float f = vignetteAt (b.x + b.w / 2, b.y + b.h / 2);
    g.setColour (ink.withMultipliedBrightness (f).withAlpha (0.96f));
    g.setFont (ConsoleAssets::font (assets->bold, st.size * S, st.spacing / st.size));
    g.drawFittedText (text.toUpperCase(), ((boxOf (b) * S).translated (0.0f, 0.5f)).reduced (2 * S, 0).toNearestInt(),
                      st.centred ? Justification::centred : Justification::centredLeft, 1, 0.7f);
    markDirty (r);
}

void Console::drawCounter (const String& id, const String& digits)
{
    const int ci = findId (layout::counters, id);
    if (ci < 0) return;
    const auto& c = layout::counters[(size_t) ci];
    const auto r = toAsset ({ c.x, c.y, c.w, c.h });
    restore (r);
    Graphics g (frame);
    const float f = vignetteAt (c.x + c.w / 2, c.y + c.h / 2);
    g.setFont (ConsoleAssets::font (assets->medium, 13.0f * S));
    for (int k = 0; k < c.digits && k < digits.length(); ++k)
    {
        const float cx = (c.x + 3.0f + (float) k * c.dw) * S;
        const Rectangle<float> cell (cx, (c.y + 3.0f) * S, (c.dw - 1.5f) * S, (c.h - 6.0f) * S);
        g.setColour (cream.withMultipliedBrightness (f));
        g.drawText (String::charToString (digits[k]), cell.translated (0.0f, 1.0f), Justification::centred, false);
    }
    // drums curve away at top and bottom
    const auto rf = r.toFloat();
    g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.75f), 0, rf.getY(), Colours::transparentBlack, 0, rf.getY() + rf.getHeight() * 0.38f, false));
    g.fillRect (rf.withHeight (rf.getHeight() * 0.4f));
    g.setGradientFill (ColourGradient (Colours::transparentBlack, 0, rf.getBottom() - rf.getHeight() * 0.38f, Colours::black.withAlpha (0.75f), 0, rf.getBottom(), false));
    g.fillRect (rf.withTrimmedTop (rf.getHeight() * 0.6f));
    markDirty (r);
}

void Console::drawRail()
{
    const auto& rl = layout::rail;
    const int n = currentSteps();
    const int set = n <= 8 ? 0 : (n <= 16 ? 1 : 2);
    const float gap = n <= 8 ? 8.0f : (n <= 16 ? 5.0f : 3.0f);
    const float kw = (rl.w - gap * (float) (n - 1)) / (float) n, pad = 8.0f;
    const auto area = toAsset ({ rl.x - pad, rl.y - pad, rl.w + 2 * pad, layout::railNumbersY - rl.y + 2 * pad + 4.0f });
    restore (area);

    Graphics g (frame);
    const auto& strip = assets->stepKeys[set];
    const int sw = strip.getWidth(), sh = strip.getHeight() / 3;
    const int cur = proc.getCurrentStep();
    g.setFont (ConsoleAssets::font (assets->medium, 7.5f * S));
    for (int i = 0; i < n; ++i)
    {
        const float x = rl.x + (float) i * (kw + gap);
        bool on = false;
        if (lane == pid::fRep) on = roundToInt (value (pid::step (i, pid::fRep))) > 0;
        else on = flag (pid::step (i, lane));
        const int state = (i == cur) ? 2 : (on ? 1 : 0);
        auto img = strip.getClippedImage ({ 0, state * sh, sw, sh }).createCopy();
        tint (img, vignetteAt (x + kw / 2, rl.y + rl.h / 2));
        g.drawImageAt (img, roundToInt ((x - pad) * S), roundToInt ((rl.y - pad) * S));
        if (n <= 16 || i % 4 == 0 || i == n - 1)
        {
            g.setColour (Colour (215, 210, 200).withMultipliedBrightness (vignetteAt (x, layout::railNumbersY)).withAlpha (0.88f));
            g.drawText (twoDigits (i + 1), Rectangle<float> ((x - 4.0f) * S, (layout::railNumbersY - 6.0f) * S, (kw + 8.0f) * S, 12.0f * S),
                        Justification::centred, false);
        }
    }
    markDirty (area);
}

//==============================================================================
void Console::phosphorPost (Image& content, bool barrel, float bloomAmount)
{
    const int w = content.getWidth(), h = content.getHeight();
    const int sw = jmax (2, w / 4), sh = jmax (2, h / 4);
    Image small (Image::ARGB, sw, sh, false);
    {
        Graphics g (small);
        g.setImageResamplingQuality (Graphics::lowResamplingQuality);
        g.drawImage (content, small.getBounds().toFloat());
    }
    boxBlur (small, 2);
    Image out (Image::ARGB, w, h, false);
    Image::BitmapData c (content, Image::BitmapData::readOnly), b (small, Image::BitmapData::readOnly);
    Image::BitmapData o (out, Image::BitmapData::writeOnly);
    const auto* map = barrel ? (w == assets->glass["crt_main"].area.getWidth() ? &barrelMap : &barrelMapScope) : nullptr;
    const int bloom = roundToInt (bloomAmount * 256.0f);
    for (int y = 0; y < h; ++y)
    {
        auto* op = o.getLinePointer (y);
        for (int x = 0; x < w; ++x, op += o.pixelStride)
        {
            int sx = x, sy = y;
            if (map != nullptr)
            {
                const int si = (*map)[(size_t) (y * w + x)];
                if (si < 0) { reinterpret_cast<PixelARGB*> (op)->setARGB (255, 0, 0, 0); continue; }
                sx = si % w; sy = si / w;
            }
            auto* cp = reinterpret_cast<const PixelARGB*> (c.getPixelPointer (sx, sy));
            // bloom: nearest quarter-res sample, smoothed by the blur already
            auto* bp = reinterpret_cast<const PixelARGB*> (b.getPixelPointer (jmin (sw - 1, sx / 4), jmin (sh - 1, sy / 4)));
            auto add = [bloom] (int a, int bb) { return (uint8) jmin (255, a + ((bb * bloom) >> 8)); };
            reinterpret_cast<PixelARGB*> (op)->setARGB (255, add (cp->getRed(), bp->getRed()), add (cp->getGreen(), bp->getGreen()), add (cp->getBlue(), bp->getBlue()));
        }
    }
    content = out;
}

void Console::drawMonitor()
{
    const auto area = assets->glass["crt_main"].area;
    const int w = area.getWidth(), h = area.getHeight();
    Image img (Image::ARGB, w, h, true);
    Graphics g (img);
    g.fillAll (tubeBlack);
    auto vt = [this] (float em) { return ConsoleAssets::font (assets->mono, em * S); };

    // tabs
    tabRects.clear();
    float x = 22 * S;
    const char* names[] = { "MATRIX", "SCOPE", "RECIPE", "PRESETS" };
    g.setFont (vt (21));
    for (int i = 0; i < 4; ++i)
    {
        const float tw = GlyphArrangement::getStringWidth (g.getCurrentFont(), names[i]);
        const Rectangle<float> r (x - 6 * S, 10 * S, tw + 12 * S, 22 * S);
        tabRects.push_back (r);
        if ((int) tab == i) { g.setColour (phosphor); g.fillRect (r); g.setColour (Colour (10, 14, 14)); }
        else g.setColour (phosphorMid);
        g.drawText (names[i], r, Justification::centred, false);
        x += tw + 24 * S;
    }
    const int n = currentSteps();
    const int cur = proc.getCurrentStep();
    g.setFont (vt (19));
    g.setColour (phosphorMid);
    g.drawText ("STEP " + twoDigits (jmax (0, cur) + 1) + "/" + twoDigits (n) + "   " + keyScaleText(),
                Rectangle<float> (0, 10 * S, (float) w - 22 * S, 22 * S), Justification::centredRight, false);
    g.setColour (phosphorDim);
    g.fillRect (16 * S, 37 * S, (float) w - 32 * S, S);

    if (tab == Tab::matrix)
    {
        const float gx0 = 74 * S, gx1 = (float) w - 22 * S, cw = (gx1 - gx0) / (float) n;
        const float fs = n <= 16 ? 16.0f : 13.0f;
        const char* rows[] = { "SLICE", "PITCH", "REV", "REP", "MUTE", "STOP" };
        const float rowY[] = { 46, 116, 160, 176, 192, 208 };
        g.setFont (vt (17));
        g.setColour (phosphorMid);
        for (int r = 0; r < 6; ++r) g.drawText (rows[r], Rectangle<float> (20 * S, rowY[r] * S, 60 * S, 16 * S), Justification::topLeft, false);
        Path line;
        for (int i = 0; i < n; ++i)
        {
            const float cx = gx0 + cw * (float) i;
            const bool here = i == cur;
            if (here) { g.setColour (phosphor.withAlpha (0.16f)); g.fillRect (cx, 42 * S, cw, 180 * S); }
            if (stepGlow[(size_t) i] > 0.01f) { g.setColour (phosphor.withAlpha (0.10f * stepGlow[(size_t) i])); g.fillRect (cx, 42 * S, cw, 180 * S); }
            const int sl = roundToInt (value (pid::step (i, pid::fSlice)));
            const float bh = (float) sl / (float) n * 44 * S;
            g.setColour (here ? phosphor : phosphorMid);
            g.fillRect (cx + cw * 0.2f, 92 * S - bh, cw * 0.6f, bh);
            g.setFont (vt (fs));
            g.drawText (twoDigits (sl), Rectangle<float> (cx, 94 * S, cw, 16 * S), Justification::centredTop, false);
            const int pv = roundToInt (value (pid::step (i, pid::fPitch)));
            const float py = (134.0f - (float) pv * 0.85f) * S;
            if (i == 0) line.startNewSubPath (cx + cw / 2, py); else line.lineTo (cx + cw / 2, py);
        }
        g.setColour (phosphorMid);
        g.strokePath (line, PathStrokeType (S));
        for (int i = 0; i < n; ++i)
        {
            const float cx = gx0 + cw * ((float) i + 0.5f);
            const int pv = roundToInt (value (pid::step (i, pid::fPitch)));
            const float py = (134.0f - (float) pv * 0.85f) * S;
            g.setColour (phosphor);
            g.fillRect (cx - 2.5f * S, py - 2.5f * S, 5 * S, 5 * S);
            g.setColour (phosphorMid);
            g.setFont (vt (n <= 16 ? 13.0f : 11.0f));
            g.drawText (pv > 0 ? "+" + String (pv) : String (pv), Rectangle<float> (cx - cw / 2, py + 4 * S, cw, 12 * S), Justification::centredTop, false);
            const int rep = roundToInt (value (pid::step (i, pid::fRep)));
            const struct { float y; bool on; const char* sym; } cells[] = {
                { 160, flag (pid::step (i, pid::fRev)), "<<" }, { 176, rep > 0, rep == 1 ? "2x" : "4x" },
                { 192, flag (pid::step (i, pid::fMute)), "##" }, { 208, flag (pid::step (i, pid::fStop)), "v" } };
            g.setFont (vt (fs));
            for (const auto& c : cells)
            {
                g.setColour (c.on ? phosphor : phosphorDim);
                g.drawText (c.on ? c.sym : ".", Rectangle<float> (cx - cw / 2, (c.y + 1) * S, cw, 16 * S), Justification::centredTop, false);
            }
        }
    }
    else if (tab == Tab::scope)
    {
        const Rectangle<float> r (30 * S, 50 * S, (float) w - 60 * S, (float) h - 92 * S);
        g.setColour (phosphorDim.withAlpha (0.6f));
        for (int i = 0; i <= 10; ++i) g.drawVerticalLine (roundToInt (r.getX() + r.getWidth() * (float) i / 10), r.getY(), r.getBottom());
        for (int i = 0; i <= 4; ++i) g.drawHorizontalLine (roundToInt (r.getY() + r.getHeight() * (float) i / 4), r.getX(), r.getRight());
        for (int pass = 0; pass < 2; ++pass)
        {
            Path p;
            const int N = 600;
            for (int i = 0; i < N; ++i)
            {
                const float v = proc.scopeSample (pass == 0, i * (BetonProcessor::scopeSize / N) - BetonProcessor::scopeSize);
                const float px = r.getX() + r.getWidth() * (float) i / (float) (N - 1);
                const float py = r.getCentreY() - jlimit (-1.0f, 1.0f, v * 2.5f) * r.getHeight() * 0.48f;
                if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
            }
            g.setColour (pass == 0 ? phosphorMid : phosphor);
            g.strokePath (p, PathStrokeType (pass == 0 ? S : 1.6f * S));
        }
        g.setFont (vt (18));
        g.setColour (phosphorMid);
        g.drawText ("- - IN      ___ OUT", Rectangle<float> (30 * S, (float) h - 38 * S, 600 * S, 20 * S), Justification::centredLeft, false);
    }
    else if (tab == Tab::recipe)
    {
        recipeHits.clear();
        auto& gen = proc.generator;
        g.setFont (vt (22));
        g.setColour (phosphor);
        g.drawText (String ("CHARACTER  ") + PresetGenerator::characterName (gen.settings.character) + "        WILDNESS  "
                        + String (roundToInt (gen.settings.wildness * 100)) + " %",
                    Rectangle<float> (30 * S, 48 * S, (float) w, 22 * S), Justification::centredLeft, false);
        for (int m = 0; m < PresetGenerator::numModules; ++m)
        {
            const float y = (74.0f + (float) m * 25.0f) * S;
            const int block = gen.getCurrentBlock (m);
            g.setColour (phosphorMid);
            g.drawText (twoDigits (m + 1) + " " + PresetGenerator::moduleName (m), Rectangle<float> (30 * S, y, 140 * S, 22 * S), Justification::centredLeft, false);
            g.setColour (phosphor);
            g.drawText (block >= 0 ? String (PresetGenerator::blockName (m, block)).toUpperCase() : String ("-"),
                        Rectangle<float> (170 * S, y, 230 * S, 22 * S), Justification::centredLeft, false);
            const int e = block >= 0 ? PresetGenerator::blockEnergy (m, block) : 0;
            for (int k = 0; k < 5; ++k)
            {
                const Rectangle<float> pip (410 * S + (float) k * 18 * S, y + 5 * S, 12 * S, 12 * S);
                if (k < e) { g.setColour (phosphor); g.fillRect (pip); }
                else { g.setColour (phosphorDim); g.drawRect (pip, S); }
            }
            const bool locked = gen.settings.locks[(size_t) m];
            g.setColour (locked ? phosphor : phosphorDim);
            const Rectangle<float> lockR (530 * S, y, 80 * S, 22 * S), prevR (630 * S, y, 24 * S, 22 * S), nextR (660 * S, y, 24 * S, 22 * S);
            g.drawText (locked ? "[LOCK]" : " lock ", lockR, Justification::centredLeft, false);
            g.setColour (phosphorMid);
            g.drawText ("<", prevR, Justification::centred, false);
            g.drawText (">", nextR, Justification::centred, false);
            recipeHits.push_back (lockR); recipeHits.push_back (prevR); recipeHits.push_back (nextR);
        }
        g.setFont (vt (18));
        g.setColour (phosphorMid);
        g.drawText ("GENERATE = NEW RECIPE     < > = CHOOSE BLOCK     LOCK = KEEP MODULE",
                    Rectangle<float> (30 * S, (float) h - 26 * S, (float) w, 18 * S), Justification::centredLeft, false);
    }
    else
    {
        presetHits.clear(); categoryHits.clear();
        auto cats = PresetManager::categories();
        cats.add ("USER");
        g.setFont (vt (21));
        for (int c = 0; c < cats.size(); ++c)
        {
            const Rectangle<float> r (24 * S, (52.0f + (float) c * 25.0f) * S, 150 * S, 23 * S);
            categoryHits.push_back ({ r, c });
            if (c == presetCategory) { g.setColour (phosphor); g.fillRect (r); g.setColour (Colour (10, 14, 14)); }
            else g.setColour (phosphorMid);
            g.drawText (cats[c].toUpperCase(), r.withTrimmedLeft (6 * S), Justification::centredLeft, false);
        }
        g.setColour (phosphorDim);
        g.fillRect (184 * S, 50 * S, S, (float) h - 70 * S);
        StringArray presetNames; Array<int> ids;
        if (presetCategory < cats.size() - 1)
        {
            for (int i = 0; i < proc.presets.numFactory(); ++i)
                if (proc.presets.factoryCategory (i).equalsIgnoreCase (cats[presetCategory])) { presetNames.add (proc.presets.factoryName (i)); ids.add (i); }
        }
        else
        {
            auto files = proc.presets.userPresets();
            for (int i = 0; i < files.size(); ++i) { presetNames.add (files[i].getFileNameWithoutExtension()); ids.add (1000 + i); }
        }
        const auto current = proc.presets.getCurrentName().upToFirstOccurrenceOf (" *", false, false);
        for (int i = 0; i < presetNames.size() && i < 21; ++i)
        {
            const Rectangle<float> r ((200.0f + (float) (i / 7) * 180.0f) * S, (52.0f + (float) (i % 7) * 25.0f) * S, 174 * S, 23 * S);
            presetHits.push_back ({ r, ids[i] });
            const bool sel = current.equalsIgnoreCase (presetNames[i]) || current.endsWithIgnoreCase (" - " + presetNames[i]);
            if (sel) { g.setColour (phosphor); g.fillRect (r); g.setColour (Colour (10, 14, 14)); }
            else g.setColour (phosphorMid);
            g.drawText (twoDigits (i + 1) + " " + presetNames[i].toUpperCase(), r.withTrimmedLeft (6 * S), Justification::centredLeft, true);
        }
    }

    phosphorPost (img, true, 0.9f);
    applyGlass ("crt_main", img);
}

void Console::drawScope()
{
    const auto area = assets->glass["crt_scope"].area;
    const int w = area.getWidth(), h = area.getHeight();
    Image img (Image::ARGB, w, h, true);
    Graphics g (img);
    g.fillAll (tubeBlack);
    g.setColour (phosphorDim.withAlpha (0.55f));
    for (int i = 1; i < 6; ++i) g.drawVerticalLine (roundToInt ((float) i * (float) w / 6), 6 * S, (float) h - 6 * S);
    for (int i = 1; i < 4; ++i) g.drawHorizontalLine (roundToInt ((float) i * (float) h / 4), 6 * S, (float) w - 6 * S);
    Path p;
    const int N = 200;
    for (int i = 0; i < N; ++i)
    {
        const float v = proc.scopeSample (false, i * 4 - N * 4);
        const float px = (float) w * (float) i / (float) (N - 1);
        const float py = (float) h / 2 - jlimit (-1.0f, 1.0f, v * 3.0f) * (float) h * 0.40f;
        if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
    }
    g.setColour (phosphor);
    g.strokePath (p, PathStrokeType (1.6f * S));
    g.setFont (ConsoleAssets::font (assets->mono, 17 * S));
    g.setColour (phosphorMid);
    g.drawText ("SCOPE  OUT", Rectangle<float> (10 * S, 4 * S, 200 * S, 20 * S), Justification::centredLeft, false);
    phosphorPost (img, true, 0.9f);
    applyGlass ("crt_scope", img);
}

void Console::drawVu (int which, float db)
{
    const String id = which == 0 ? "vu_IN" : "vu_OUT";
    Image img = assets->vuFace[which].createCopy();
    Graphics g (img);
    const float px = (which == 0 ? layout::vuInPivotX : layout::vuOutPivotX) * S;
    const float py = (which == 0 ? layout::vuInPivotY : layout::vuOutPivotY) * S;
    const float R = (which == 0 ? layout::vuInRadius : layout::vuOutRadius) * S;
    const float lo = std::pow (10.0f, -20.0f / 20.0f), hi = std::pow (10.0f, 3.0f / 20.0f);
    const float pnorm = (std::pow (10.0f, jlimit (-30.0f, 4.0f, db) / 20.0f) - lo) / (hi - lo);
    const float a = -0.78f + 1.56f * jlimit (-0.05f, 1.05f, pnorm);
    const Point<float> tip (px + std::sin (a) * R * 1.02f, py - std::cos (a) * R * 1.02f);
    g.setColour (Colours::black.withAlpha (0.24f));
    g.drawLine (px + 3 * S, py + 2 * S, tip.x + 3 * S, tip.y + 2 * S, 2.4f * S);
    g.setColour (Colour (15, 12, 8));
    g.drawLine (px, py, tip.x, tip.y, 1.3f * S);
    applyGlass (id, img);
}

void Console::drawFilm()
{
    Image img = assets->windowBase["film"].createCopy();
    const int w = img.getWidth(), h = img.getHeight();
    Graphics g (img);
    const float top = 10 * S, bot = (float) h - 10 * S, fw = 30 * S;
    g.setColour (Colour (26, 20, 14).withAlpha (0.96f));
    g.fillRect (0.0f, top, (float) w, bot - top);
    const int n = currentSteps(), cur = jmax (0, proc.getCurrentStep());
    const float off = (float) w / 2 - fw / 2 - 3 * fw + filmScroll * fw;
    g.setFont (ConsoleAssets::font (assets->mono, 19 * S));
    for (int k = -1; k < 9; ++k)
    {
        const int i = cur - 3 + k;
        const float fx = off + (float) k * fw;
        g.setColour (Colour (235, 200, 140));
        for (float hx : { fx + 6 * S, fx + 18 * S })
        {
            g.fillRoundedRectangle (hx, top + 2.5f * S, 6 * S, 4.5f * S, 1.2f * S);
            g.fillRoundedRectangle (hx, bot - 7 * S, 6 * S, 4.5f * S, 1.2f * S);
        }
        if (i < 0 || i >= n) continue;
        const Rectangle<float> fr (fx + 2.5f * S, top + 10 * S, fw - 5 * S, bot - top - 20 * S);
        if (flag (pid::step (i, pid::fMute)))
        {
            g.setColour (Colour (8, 6, 4)); g.fillRect (fr);
            g.setColour (Colour (120, 40, 30)); g.drawLine (fr.getX(), fr.getY(), fr.getRight(), fr.getBottom(), S);
            continue;
        }
        const bool rev = flag (pid::step (i, pid::fRev));
        g.setColour (rev ? Colour (150, 110, 60) : (i == cur ? Colour (228, 190, 125) : Colour (205, 165, 100)));
        g.fillRect (fr);
        const auto lab = twoDigits (roundToInt (value (pid::step (i, pid::fSlice))));
        g.setColour (rev ? Colour (70, 20, 10) : Colour (40, 26, 14));
        if (rev)
        {
            Graphics::ScopedSaveState s (g);
            g.addTransform (AffineTransform::scale (-1.0f, 1.0f, fr.getCentreX(), fr.getCentreY()));
            g.drawText (lab, fr, Justification::centred, false);
        }
        else g.drawText (lab, fr, Justification::centred, false);
        const int rep = roundToInt (value (pid::step (i, pid::fRep)));
        const int parts = rep == 0 ? 1 : (rep == 1 ? 2 : 4);
        for (int q = 1; q < parts; ++q)
            g.drawHorizontalLine (roundToInt (fr.getY() + fr.getHeight() * (float) q / (float) parts), fr.getX(), fr.getRight());
    }
    const float bx = (float) w / 2;
    g.setColour (Colour (200, 30, 25));
    Path blade;
    blade.addTriangle (bx - 6 * S, 0, bx + 6 * S, 0, bx, 11 * S);
    blade.addTriangle (bx - 6 * S, (float) h, bx + 6 * S, (float) h, bx, (float) h - 11 * S);
    g.fillPath (blade);
    g.setColour (Colour (220, 40, 30).withAlpha (0.8f));
    g.drawLine (bx, 11 * S, bx, (float) h - 11 * S, S);
    applyGlass ("win_film", img);
}

void Console::drawRadio()
{
    Image img = assets->windowBase["radio"].createCopy();
    const int w = img.getWidth(), h = img.getHeight();
    Graphics g (img);
    const float x0 = 12 * S, x1 = (float) w - 12 * S;
    const Colour inkR (40, 30, 20);
    const int key = roundToInt (value (pid::pitKey)), scale = roundToInt (value (pid::pitScale));
    g.setColour (inkR);
    g.fillRect (x0, 30 * S, x1 - x0, S);
    g.setFont (ConsoleAssets::font (assets->semiBold, 7.5f * S));
    auto xOf = [&] (float semis) { return x0 + (x1 - x0) * (semis + 12.0f) / 24.0f; };
    for (int k = -12; k <= 12; ++k)
    {
        const float x = xOf ((float) k);
        const int pc = ((key + k) % 12 + 12) % 12;
        const bool inKey = dsp::Scale::contains (scale, ((k % 12) + 12) % 12);
        g.setColour (inkR);
        g.drawLine (x, 30 * S, x, (inKey ? 24.0f : 27.0f) * S, S);
        const bool prevInKey = dsp::Scale::contains (scale, (((k - 1) % 12) + 12) % 12) && k > -12;
        const bool raise = inKey && prevInKey && (((k % 2) + 2) % 2 == 1);
        if (inKey) g.drawText (noteNames[pc], Rectangle<float> (x - 10 * S, (raise ? 3.0f : 11.0f) * S, 20 * S, 10 * S), Justification::centredBottom, false);
        else { g.setColour (Colour (110, 90, 65)); g.fillEllipse (x - 1.2f * S, 18 * S, 2.4f * S, 2.4f * S); }
    }
    g.setFont (ConsoleAssets::font (assets->medium, 6.5f * S));
    g.setColour (Colour (90, 70, 45));
    for (int o = 0; o < 3; ++o)
        g.drawText (String (noteNames[key]) + String (2 + o), Rectangle<float> (xOf ((float) (o * 12 - 12)) - 12 * S, 36 * S, 24 * S, 8 * S), Justification::centred, false);
    const int n = currentSteps(), cur = proc.getCurrentStep();
    for (int i = 0; i < n; ++i)
    {
        const float x = xOf (jlimit (-12.0f, 12.0f, value (pid::step (i, pid::fPitch))));
        g.setColour (Colour (150, 40, 25).withAlpha (i == cur ? 1.0f : 0.75f));
        g.fillRect (x - 1.5f * S, 46 * S, 3 * S, 6 * S);
    }
    g.setColour (Colour (70, 60, 45).withAlpha (0.6f));
    g.drawLine (xOf (0), 8 * S, xOf (0), 56 * S, 1.4f * S);
    const float shift = flag (pid::pitOn) && cur >= 0 ? value (pid::step (cur, pid::fPitch)) : 0.0f;
    const float xo = xOf (jlimit (-12.0f, 12.0f, shift));
    g.setColour (Colours::black.withAlpha (0.24f));
    g.drawLine (xo + 1.5f * S, 6 * S, xo + 1.5f * S, 58 * S, 2 * S);
    g.setColour (Colour (200, 25, 20));
    g.drawLine (xo, 6 * S, xo, 58 * S, 2 * S);
    g.setFont (ConsoleAssets::font (assets->medium, 7.6f * S));
    g.setColour (Colour (45, 32, 20));
    g.drawText (keyScaleText() + "   -   " + signed2 (roundToInt (shift)) + " ST   -   " + (roundToInt (value (pid::pitMode)) == 1 ? "DETECT" : "INTERVAL"),
                Rectangle<float> (0, (float) h - 13 * S, (float) w, 12 * S), Justification::centred, false);
    applyGlass ("win_radio", img);
}

void Console::drawDeck()
{
    Image img = assets->windowBase["deck"].createCopy();
    const int w = img.getWidth();
    Graphics g (img);
    const int fs = ConsoleAssets::reelFrame;
    const int f = ((int) std::floor (reelAngle / (MathConstants<float>::twoPi / 3.0f) * (float) ConsoleAssets::reelFrames) % ConsoleAssets::reelFrames
                   + ConsoleAssets::reelFrames) % ConsoleAssets::reelFrames;
    g.drawImageAt (assets->reelFull.getClippedImage ({ 0, f * fs, fs, fs }), roundToInt (44 * S) - fs / 2, roundToInt (41 * S) - fs / 2);
    g.drawImageAt (assets->reelEmpty.getClippedImage ({ 0, ((f + 7) % ConsoleAssets::reelFrames) * fs, fs, fs }),
                   w - roundToInt (44 * S) - fs / 2, roundToInt (41 * S) - fs / 2);
    const float speed = proc.getHeadSpeed();
    g.setFont (ConsoleAssets::font (assets->mono, 17 * S));
    const Rectangle<float> rd ((float) w / 2 - 22 * S, 30 * S, 44 * S, 16 * S);
    g.setColour (amberText.withAlpha (0.25f));
    for (auto d : { Point<float> (-1.5f, 0), Point<float> (1.5f, 0), Point<float> (0, -1.5f), Point<float> (0, 1.5f) })
        g.drawText (String (speed, 2) + "x", rd.translated (d.x * S, d.y * S), Justification::centred, false);
    g.setColour (amberText);
    g.drawText (String (speed, 2) + "x", rd, Justification::centred, false);
    applyGlass ("win_deck", img);
}

void Console::drawGrain()
{
    Image img = assets->windowBase["grain"].createCopy();
    const int w = img.getWidth(), h = img.getHeight();
    {
        Graphics g (img);
        g.setColour (phosphorDim.withAlpha (0.55f));
        for (int i = 1; i < 8; ++i) g.drawVerticalLine (roundToInt ((float) i * (float) w / 8), 0, (float) h);
        g.drawHorizontalLine (roundToInt ((float) h * 0.55f), 0, (float) w);
        const bool on = flag (pid::grnOn) && value (pid::grnMix) > 0.5f;
        const float level = jlimit (0.0f, 1.0f, proc.outputLevel[0].load() * 6.0f);
        const int count = on ? jlimit (0, 64, roundToInt (value (pid::grnDensity) * value (pid::grnSize) / 1000.0f * 2.0f + 6)) : 0;
        Random r ((int64) (time * 12.0f));
        auto gauss = [&r] { float a = 0; for (int q = 0; q < 4; ++q) a += r.nextFloat(); return (a - 2.0f) * 1.73f; };
        const float scatter = value (pid::grnPosJit) / 100.0f, pj = value (pid::grnPitJit);
        for (int k = 0; k < count; ++k)
        {
            const float x = (0.62f + (float) (gauss() * (0.06 + scatter * 0.25))) * (float) w;
            const float semis = pj > 0.05f ? (float) gauss() * pj : 0.0f;
            const float y = (float) h * 0.55f - semis * (float) h * 0.03f + (float) gauss() * S;
            const float age = r.nextFloat();
            const float len = jlimit (4.0f, 60.0f, value (pid::grnSize) / 12.0f) * S;
            g.setColour (phosphor.withAlpha ((1.0f - age * 0.8f) * (0.4f + 0.6f * level)));
            g.fillRoundedRectangle (x - len / 2, y - 1.4f * S, len, 2.8f * S, 1.4f * S);
        }
        g.setFont (ConsoleAssets::font (assets->mono, 14 * S));
        g.setColour (phosphorMid);
        g.drawText ("GRAINS " + String (count) + "/64", Rectangle<float> (5 * S, 2 * S, 200 * S, 14 * S), Justification::centredLeft, false);
        g.drawText (flag (pid::grnQuant) ? "IN SCALE" : "FREE", Rectangle<float> (0, 2 * S, (float) w - 5 * S, 14 * S), Justification::centredRight, false);
        g.setColour (phosphorDim);
        g.drawText ("POS >", Rectangle<float> (5 * S, (float) h - 15 * S, 100 * S, 13 * S), Justification::centredLeft, false);
    }
    phosphorPost (img, false, 0.9f);
    {   // scanlines like the tubes
        Image::BitmapData bd (img, Image::BitmapData::readWrite);
        for (int y = 0; y < h; ++y)
            if ((y / (int) S) % 3 == 2)
            {
                auto* p = bd.getLinePointer (y);
                for (int x = 0; x < w; ++x, p += bd.pixelStride)
                {
                    auto* px = reinterpret_cast<PixelARGB*> (p);
                    px->setARGB (255, (uint8) (px->getRed() * 166 >> 8), (uint8) (px->getGreen() * 166 >> 8), (uint8) (px->getBlue() * 166 >> 8));
                }
            }
    }
    applyGlass ("win_grain", img);
}

void Console::drawEcho()
{
    Image img = assets->windowBase["echo"].createCopy();
    const int w = img.getWidth();
    Graphics g (img);
    const bool on = flag (pid::spcOn);
    const float fb = value (pid::dlyFb) / 100.0f, mix = value (pid::dlyMix) / 100.0f;
    const bool pp = flag (pid::dlyPP);
    const float level = jlimit (0.0f, 1.0f, proc.outputLevel[0].load() * 5.0f + 0.15f);
    const float phase = std::fmod (time * 2.0f, 1.0f);
    for (int k = 0; k < 10; ++k)
        for (int row = 0; row < 2; ++row)
        {
            float lvl = on && mix > 0.01f ? std::pow (jmax (0.05f, fb), (float) k) * jlimit (0.3f, 1.0f, mix * 2.0f) * level : 0.0f;
            if (pp && (k % 2) != row) lvl = 0.0f;
            lvl *= 0.75f + 0.25f * std::cos ((phase - (float) k * 0.1f) * MathConstants<float>::twoPi);
            if (lvl < 0.02f) continue;
            const float x = (22.0f + (float) k * 19.0f) * S, y = (row == 0 ? 15.0f : 33.0f) * S;
            g.setColour (Colour (255, 170, 70).withAlpha (jmin (1.0f, lvl) * 0.35f));
            g.fillEllipse (x - 9 * S, y - 9 * S, 18 * S, 18 * S);
            g.setColour (Colour (55, 40, 25).interpolatedWith (Colour (255, 200, 110), jmin (1.0f, lvl)));
            g.fillEllipse (x - 4.2f * S, y - 4.2f * S, 8.4f * S, 8.4f * S);
            g.setColour (Colours::white.withAlpha (0.25f + 0.45f * jmin (1.0f, lvl)));
            g.fillEllipse (x - 2.4f * S, y - 3.2f * S, 2.0f * S, 1.6f * S);
        }
    // reverb tail: the bar glows as far as the decay reaches
    const float decay = value (pid::revDecay);
    const float frac = on && value (pid::revMix) > 0.5f ? jlimit (0.05f, 1.0f, std::log (decay / 0.2f) / std::log (100.0f)) : 0.0f;
    const Rectangle<float> bar (22 * S, 48 * S, (float) w - 32 * S, 12 * S);
    if (frac > 0.0f)
    {
        ColourGradient cg (Colour (255, 186, 112), bar.getX(), 0, Colour (40, 30, 20), bar.getX() + bar.getWidth() * frac, 0, false);
        g.setGradientFill (cg);
        g.fillRect (bar.withWidth (bar.getWidth() * frac));
    }
    g.setFont (ConsoleAssets::font (assets->medium, 7 * S));
    g.setColour (Colour (150, 140, 120));
    g.drawText (String (decay, decay < 10.0f ? 1 : 0) + " S", bar.withTrimmedRight (2 * S), Justification::centredRight, false);
    applyGlass ("win_echo", img);
}

//==============================================================================
void Console::tick (float dt)
{
    time += dt;
    const bool full = forceRedraw;
    forceRedraw = false;

    // knobs
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const float v = normalised (knobs[i]->param);
        if (full || std::abs (v - knobShown[i]) > 0.002f) { knobShown[i] = v; drawKnob ((int) i, v); }
    }

    // keys, rockers and lamps
    const int scalePct = proc.uiScalePercent.load();
    for (int i = 0; i < (int) std::size (layout::lits); ++i)
    {
        const String id (layout::lits[(size_t) i].id);
        bool on = false;
        const int pidx = pid::indexOf (id);
        if (pidx >= 0) on = flag (pidx);
        else if (id == "generate") on = true;
        else if (id.startsWith ("scale")) on = id.getTrailingIntValue() == scalePct;
        else if (id.startsWith ("lane")) on = id.substring (4) == String (lane == pid::fMute ? "MUTE" : lane == pid::fRev ? "REV" : lane == pid::fRep ? "REP" : "STOP");
        else if (id == "power") on = true;
        else if (id == "signal") on = proc.outputLevel[0].load() > 0.003f;
        else if (id.startsWith ("assign"))
        {
            const int m = id.getTrailingIntValue() - 1;
            for (int s = 0; s < MacroManager::slotsPerMacro; ++s) on = on || proc.macros.getTarget (m, s) >= 0;
        }
        for (auto& k : keys)
            if (k->id == id && k->isDown() && pidx < 0 && ! id.startsWith ("lane") && ! id.startsWith ("scale"))
                on = true;                                   // momentary keys light while pressed
        if (full || litState[(size_t) i] != (int) on) { litState[(size_t) i] = (int) on; drawLit (i, on); }
    }

    // printed values
    auto text = [this, full] (const String& id, const String& t)
    {
        if (full || shownText[id] != t) { shownText[id] = t; drawText (id, t); }
    };
    text ("preset", proc.presets.getCurrentName());
    text ("keyName", "KEY  -  " + String (noteNames[jlimit (0, 11, roundToInt (value (pid::pitKey)))]));
    text ("scaleName", "SCALE  -  " + String (scaleShort[jlimit (0, 7, roundToInt (value (pid::pitScale)))]));
    text ("laneName", "STEPS  1 - " + String (currentSteps()) + "   -   EDITING: " + laneNames[lane]);
    for (int m = 0; m < 4; ++m)
    {
        String name = "MACRO " + String (m + 1);
        for (int s = 0; s < MacroManager::slotsPerMacro; ++s)
            if (const int t = proc.macros.getTarget (m, s); t >= 0) { name = pid::name (t); break; }
        text ("macro" + String (m + 1) + "Name", name);
    }

    // counters
    const int cur = proc.getCurrentStep();
    const int n = currentSteps();
    auto counter = [this, full] (const String& id, const String& d)
    {
        if (full || shownText["c_" + id] != d) { shownText["c_" + id] = d; drawCounter (id, d); }
    };
    const int s = jmax (0, cur);
    counter ("slice", twoDigits (roundToInt (value (pid::step (s, pid::fSlice)))));
    counter ("step", twoDigits (s + 1));
    counter ("shift", signed2 (flag (pid::pitOn) ? roundToInt (value (pid::step (s, pid::fPitch))) : 0));
    {
        int inKey = 0;
        const int scale = roundToInt (value (pid::pitScale));
        for (int i = 0; i < n; ++i)
        {
            const int pv = roundToInt (value (pid::step (i, pid::fPitch)));
            if (roundToInt (value (pid::pitMode)) == 1 || dsp::Scale::contains (scale, ((pv % 12) + 12) % 12)) ++inKey;
        }
        counter ("inkey", String (roundToInt (100.0f * (float) inKey / (float) jmax (1, n))).paddedLeft (' ', 3));
    }

    // step lamps
    if (cur != lastStep)
    {
        if (cur >= 0 && lastStep >= 0) filmScroll = 1.0f;
        if (lastStep >= 0) stepGlow[(size_t) lastStep] = 1.0f;
        lastStep = cur;
    }
    for (auto& gl : stepGlow) gl *= std::exp (-dt / 0.25f);
    filmScroll *= std::exp (-dt / 0.06f);
    reelAngle += dt * proc.getHeadSpeed() * 2.2f;
    if (sweep < 1.5f) sweep += dt;

    const String rk = String (n) + "/" + String (cur) + "/" + String (lane) + "/" + String (normalised (pid::step (0, lane)))
                      + String (proc.param (pid::step (0, lane))->getValue());
    String laneState;
    for (int i = 0; i < n; ++i) laneState << String (roundToInt (value (pid::step (i, lane))));
    if (full || railKey != rk + laneState) { railKey = rk + laneState; drawRail(); }

    // meters
    for (int c = 0; c < 2; ++c)
    {
        const float rms = jmax (proc.inputLevel[0].load(), proc.inputLevel[1].load());
        const float rmsOut = jmax (proc.outputLevel[0].load(), proc.outputLevel[1].load());
        const float target = Decibels::gainToDecibels (c == 0 ? rms : rmsOut, -60.0f) + 18.0f;   // 0 VU = -18 dBFS
        vuDb[c] += (target - vuDb[c]) * (1.0f - std::exp (-dt / 0.3f));
        drawVu (c, vuDb[c]);
    }

    {
        String key = String ((int) tab) + "/" + String (cur) + "/" + String (n) + "/" + String (presetCategory) + proc.presets.getCurrentName();
        for (int i = 0; i < n; ++i)
            for (int f = 0; f < pid::numStepFields; ++f) key << String (roundToInt (value (pid::step (i, f)))) << ",";
        key << String (value (pid::pitKey)) << String (value (pid::pitScale));
        float glowSum = 0.0f;
        for (auto gl : stepGlow) glowSum += gl;
        if (tab == Tab::recipe) key << proc.generator.getRecipeText() << String (proc.generator.settings.wildness) << String (proc.generator.settings.character);
        ignoreUnused (glowSum);
        if (full || tab == Tab::scope || key != monitorKey) { monitorKey = key; drawMonitor(); }
    }
    drawScope();
    drawFilm();
    drawRadio();
    drawDeck();
    drawGrain();
    drawEcho();

    for (auto r : dirty)
        repaint ((r.toFloat() / S).getSmallestIntegerContainer().expanded (1));
    dirty.clear();
}

//==============================================================================
void Console::onKey (const String& id)
{
    const int pidx = pid::indexOf (id);
    if (id == "tim_stop") return;                                   // momentary, handled by the state callback
    if (pidx >= 0) { setParam (pidx, flag (pidx) ? 0.0f : 1.0f); return; }
    if (id == "prev") { presetBox->step (-1); return; }
    if (id == "next") { presetBox->step (1); return; }
    if (id == "generate") { proc.generator.generate(); sweep = 0.0f; tab = Tab::recipe; return; }
    if (id == "save") { savePreset(); return; }
    if (id == "delete") { deletePreset(); return; }
    if (id == "randomize") { randomizeAnimated(); return; }
    if (id.startsWith ("scale")) { if (setScale) setScale (id.getTrailingIntValue()); forceRedraw = true; return; }
    if (id.startsWith ("lane"))
    {
        const auto l = id.substring (4);
        lane = l == "MUTE" ? pid::fMute : l == "REV" ? pid::fRev : l == "REP" ? pid::fRep : pid::fStop;
        return;
    }
    if (id == "genMenu")
    {
        auto panel = std::make_unique<GeneratorPanel> (proc, [this] { sweep = 0.0f; });
        const auto& l = layout::lits[(size_t) litIndex (id)];
        openCallout (std::move (panel), { l.x, l.y, l.w, l.h }, 100);
        return;
    }
    if (id.startsWith ("modpresets"))
    {
        const int m = id.getTrailingIntValue();
        const auto& l = layout::lits[(size_t) litIndex (id)];
        openCallout (std::make_unique<ModulePresetPanel> (proc, m), { l.x, l.y, l.w, l.h }, 200 + m);
        return;
    }
    if (id.startsWith ("assign"))
    {
        const int m = id.getTrailingIntValue() - 1;
        const auto& l = layout::lits[(size_t) litIndex (id)];
        openCallout (std::make_unique<MacroAssignView> (proc, m), { l.x, l.y, l.w, l.h }, 300 + m);
    }
}

void Console::openCallout (std::unique_ptr<Component> content, Rectangle<float> area, int owner)
{
    if (calloutGuard.shouldIgnoreClick (owner)) return;
    calloutGuard.opened (owner);
    auto onClosed = calloutGuard.closedCallback();
    if (auto* gp = dynamic_cast<GeneratorPanel*> (content.get())) gp->onClosed = onClosed;
    else if (auto* mp = dynamic_cast<ModulePresetPanel*> (content.get())) mp->onClosed = onClosed;
    else if (auto* av = dynamic_cast<MacroAssignView*> (content.get())) av->onClosed = onClosed;
    auto* top = getTopLevelComponent();
    const auto screenArea = top->getLocalArea (this, area.toNearestInt());
    CallOutBox::launchAsynchronously (std::move (content), screenArea, top);
}

void Console::monitorMouse (Point<float> p, bool down, bool drag)
{
    if (! down && ! drag) { dragField = -1; return; }
    if (down)
        for (int i = 0; i < (int) tabRects.size(); ++i)
            if (tabRects[(size_t) i].contains (p)) { tab = (Tab) i; return; }

    const auto& area = assets->glass["crt_main"].area;
    const float w = (float) area.getWidth();
    if (tab == Tab::matrix)
    {
        const int n = currentSteps();
        const float gx0 = 74 * S, gx1 = w - 22 * S, cw = (gx1 - gx0) / (float) n;
        const int i = jlimit (0, n - 1, (int) std::floor ((p.x - gx0) / cw));
        const float y = p.y / S;
        if (down)
        {
            dragStep = i;
            dragField = y < 110 ? pid::fSlice : (y < 152 ? pid::fPitch : (y < 168 ? pid::fRev : (y < 184 ? pid::fRep : (y < 200 ? pid::fMute : pid::fStop))));
            if (dragField == pid::fRev || dragField == pid::fMute || dragField == pid::fStop)
            { setParam (pid::step (i, dragField), flag (pid::step (i, dragField)) ? 0.0f : 1.0f); dragField = -1; return; }
            if (dragField == pid::fRep)
            { setParam (pid::step (i, pid::fRep), (float) ((roundToInt (value (pid::step (i, pid::fRep))) + 1) % 3)); dragField = -1; return; }
        }
        const int step = drag ? i : dragStep;
        if (dragField == pid::fSlice)
            setParam (pid::step (step, pid::fSlice), (float) jlimit (1, n, roundToInt ((92.0f - y) / 44.0f * (float) n)));
        else if (dragField == pid::fPitch)
            setParam (pid::step (step, pid::fPitch), (float) jlimit (-24, 24, roundToInt ((134.0f - y) / 0.85f)));
        return;
    }
    if (! down) return;
    if (tab == Tab::recipe)
    {
        for (int k = 0; k < (int) recipeHits.size(); ++k)
            if (recipeHits[(size_t) k].contains (p))
            {
                const int m = k / 3, what = k % 3;
                auto& gen = proc.generator;
                if (what == 0) gen.settings.locks[(size_t) m] = ! gen.settings.locks[(size_t) m];
                else
                {
                    const int b = gen.getCurrentBlock (m);
                    gen.applyBlock (m, ((b < 0 ? 0 : b) + (what == 1 ? PresetGenerator::blocksPerModule - 1 : 1)) % PresetGenerator::blocksPerModule);
                }
                return;
            }
    }
    if (tab == Tab::presets)
    {
        for (const auto& c : categoryHits) if (c.first.contains (p)) { presetCategory = c.second; return; }
        for (const auto& h : presetHits)
            if (h.first.contains (p))
            {
                if (h.second < 1000) proc.selectFactoryPreset (h.second);
                else if (auto files = proc.presets.userPresets(); isPositiveAndBelow (h.second - 1000, files.size()))
                    proc.presets.loadUser (files[h.second - 1000]);
                presetBox->rebuild();
                return;
            }
    }
}

void Console::savePreset()
{
    auto* w = new AlertWindow ("SAVE PRESET", "Name:", MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.presets.getCurrentName().upToFirstOccurrenceOf (" *", false, false));
    w->addButton ("SAVE", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("CANCEL", 0, KeyPress (KeyPress::escapeKey));
    w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int result)
    {
        if (result == 1)
        {
            const auto name = w->getTextEditorContents ("name");
            if (! proc.presets.saveUser (name))
                AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "BETONFX",
                                                  "Could not save the preset in:\n" + proc.presets.userFolder().getFullPathName());
            presetBox->rebuild();
        }
    }), true);
}

void Console::deletePreset()
{
    const auto name = proc.presets.getCurrentName();
    const auto file = proc.presets.userFolder().getChildFile (File::createLegalFileName (name) + PresetManager::fileExtension);
    if (! file.existsAsFile())
    {
        AlertWindow::showMessageBoxAsync (MessageBoxIconType::InfoIcon, "BETONFX", "Only user presets can be deleted.");
        return;
    }
    AlertWindow::showOkCancelBox (MessageBoxIconType::QuestionIcon, "DELETE PRESET", "Delete this preset?\n" + name, "DELETE", "CANCEL", this,
                                  ModalCallbackFunction::create ([this, file] (int result)
                                  {
                                      if (result == 1 && proc.presets.deleteUser (file))
                                      {
                                          proc.presets.setCurrentName ("Init");
                                          presetBox->rebuild();
                                      }
                                  }));
}
} // namespace beton::gui
