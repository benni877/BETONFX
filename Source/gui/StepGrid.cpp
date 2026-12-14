#include "StepGrid.h"
#include "PluginProcessor.h"
#include "dsp/Scale.h"

namespace beton::gui
{
using namespace juce;

namespace
{
    // row heights: step header, slice, pitch, rev, repeat, mute, stop
    constexpr int rowHeights[] = { 24, 30, 30, 30, 28, 30, 30 };
    constexpr int rowGap = 5;
    constexpr int numRows = 7;

    struct RowLabel { const char* cyr; const char* lat; };
    const RowLabel rowLabels[] = {
        { "\xd0\xa8\xd0\x90\xd0\x93", "STEP" },                                                       // ШАГ
        { "\xd0\xa4\xd0\xa0\xd0\x90\xd0\x93\xd0\x9c.", "SLICE" },                                     // ФРАГМ.
        { "\xd0\x92\xd0\xab\xd0\xa1\xd0\x9e\xd0\xa2\xd0\x90", "PITCH" },                              // ВЫСОТА
        { "\xd0\xa0\xd0\x95\xd0\x92\xd0\x95\xd0\xa0\xd0\xa1", "REVERSE" },                            // РЕВЕРС
        { "\xd0\x9f\xd0\x9e\xd0\x92\xd0\xa2\xd0\x9e\xd0\xa0", "REPEAT" },                             // ПОВТОР
        { "\xd0\xa2\xd0\x98\xd0\xa8\xd0\x98\xd0\x9d\xd0\x90", "MUTE" },                               // ТИШИНА
        { "\xd0\xa1\xd0\xa2\xd0\x9e\xd0\x9f", "TAPE STOP" },                                          // СТОП
    };
}

StepGrid::StepGrid (BetonProcessor& p) : proc (p)
{
    for (int s = 0; s < pid::maxSteps; ++s)
    {
        auto& c = columns[(size_t) s];
        c.slice = std::make_unique<Counter> (p, pid::step (s, pid::fSlice), false);
        c.pitch = std::make_unique<Counter> (p, pid::step (s, pid::fPitch), true);
        c.rev   = std::make_unique<StepKey> (p, pid::step (s, pid::fRev), colours::ochreLight);
        c.rep   = std::make_unique<CycleKey> (p, pid::step (s, pid::fRep), StringArray { "1x", "2x", "4x" });
        c.mute  = std::make_unique<StepKey> (p, pid::step (s, pid::fMute), colours::signalRed);
        c.stop  = std::make_unique<StepKey> (p, pid::step (s, pid::fStop), colours::signalRed);
        for (Component* comp : { (Component*) c.slice.get(), (Component*) c.pitch.get(), (Component*) c.rev.get(),
                                 (Component*) c.rep.get(), (Component*) c.mute.get(), (Component*) c.stop.get() })
            addChildComponent (comp);
    }
    timerCallback();
    startTimerHz (30);
}

StepGrid::~StepGrid() { stopTimer(); }

Rectangle<int> StepGrid::rowArea (int row) const
{
    int y = 0;
    for (int i = 0; i < row; ++i) y += rowHeights[i] + rowGap;
    return { labelWidth, y, getWidth() - labelWidth, rowHeights[row] };
}

Rectangle<int> StepGrid::columnArea (int step) const
{
    const float w = (float) (getWidth() - labelWidth) / (float) visibleSteps;
    const int x0 = labelWidth + roundToInt (w * (float) step);
    const int x1 = labelWidth + roundToInt (w * (float) (step + 1));
    return { x0, 0, x1 - x0, getHeight() };
}

void StepGrid::resized()
{
    for (int s = 0; s < pid::maxSteps; ++s)
    {
        auto& c = columns[(size_t) s];
        const bool visible = s < visibleSteps;
        for (Component* comp : { (Component*) c.slice.get(), (Component*) c.pitch.get(), (Component*) c.rev.get(),
                                 (Component*) c.rep.get(), (Component*) c.mute.get(), (Component*) c.stop.get() })
            comp->setVisible (visible);
        if (! visible) continue;

        const auto col = columnArea (s);
        const int w = jmin (col.getWidth() - 2, 64);
        auto cell = [&] (int row) { auto r = rowArea (row); return Rectangle<int> (col.getCentreX() - w / 2, r.getY(), w, r.getHeight()); };
        c.slice->setBounds (cell (1));
        c.pitch->setBounds (cell (2));
        c.rev->setBounds (cell (3));
        c.rep->setBounds (cell (4).reduced (1, 0));
        c.mute->setBounds (cell (5));
        c.stop->setBounds (cell (6));
    }
    repaint();
}

void StepGrid::timerCallback()
{
    auto* stepsParam = proc.param (pid::slcSteps);
    const int steps = choices::stepsValue (roundToInt (stepsParam->convertFrom0to1 (stepsParam->getValue())));
    const int step = proc.getCurrentStep();
    if (steps != visibleSteps)
    {
        visibleSteps = steps;
        resized();
    }
    if (step != currentStep)
    {
        auto old = currentStep;
        currentStep = step;
        if (old >= 0 && old < visibleSteps) repaint (columnArea (old).withHeight (rowHeights[0]));
        if (step >= 0 && step < visibleSteps) repaint (columnArea (step).withHeight (rowHeights[0]));
    }

    // mark pitch offsets that will be snapped to the scale
    const int scale = roundToInt (proc.param (pid::pitScale)->convertFrom0to1 (proc.param (pid::pitScale)->getValue()));
    for (int s = 0; s < visibleSteps; ++s)
    {
        auto& pitch = *columns[(size_t) s].pitch;
        const bool off = ! dsp::Scale::contains (scale, roundToInt (pitch.getValue()));
        if ((bool) pitch.getProperties()["offscale"] != off || scale != lastScale)
        {
            pitch.getProperties().set ("offscale", off);
            pitch.repaint();
        }
    }
    lastScale = scale;
}

void StepGrid::paint (Graphics& g)
{
    auto* lf = BetonLookAndFeel::of (*this);
    if (lf == nullptr) return;

    // row labels, painted on the concrete
    for (int row = 0; row < numRows; ++row)
    {
        auto r = rowArea (row).withX (0).withWidth (labelWidth - 6).toFloat();
        lf->drawStencilText (g, String::fromUTF8 (rowLabels[row].cyr), r.withTrimmedBottom (r.getHeight() * 0.42f),
                             11.0f, colours::black.withAlpha (0.88f), Justification::bottomLeft, true, 0.3f);
        g.setFont (lf->grotesk (8.5f));
        g.setColour (colours::black.withAlpha (0.6f));
        g.drawText (rowLabels[row].lat, r.withTrimmedTop (r.getHeight() * 0.58f).toNearestInt(), Justification::topLeft);
    }

    // group markers every 4 steps + step numbers + current-step lamps
    for (int s = 0; s < visibleSteps; ++s)
    {
        const auto col = columnArea (s);
        const auto head = col.withHeight (rowHeights[0]).toFloat();
        if (s % 4 == 0)
        {
            g.setColour (colours::ochre.withAlpha (0.8f));
            g.fillRect (head.getX() + 1.0f, head.getBottom() + 1.0f, (float) columnArea (jmin (s + 3, visibleSteps - 1)).getRight() - head.getX() - 3.0f, 2.0f);
        }
        const bool current = s == currentStep;
        const float lamp = jmin (14.0f, head.getHeight() - 6.0f);
        lf->drawLamp (g, Rectangle<float> (lamp, lamp).withCentre ({ head.getCentreX() + (visibleSteps <= 16 ? 10.0f : 0.0f), head.getCentreY() - (visibleSteps > 16 ? 3.0f : 0.0f) }),
                      colours::signalRed, current);
        if (visibleSteps <= 16)
        {
            g.setFont (lf->stencilFont (12.0f));
            g.setColour (colours::black.withAlpha (0.85f));
            g.drawText (String (s + 1).paddedLeft ('0', 2), head.withTrimmedRight (head.getWidth() * 0.5f + 2.0f).toNearestInt(), Justification::centredRight);
        }
        else
        {
            g.setFont (lf->grotesk (7.5f));
            g.setColour (colours::black.withAlpha (0.8f));
            g.drawText (String (s + 1), head.withTrimmedTop (head.getHeight() - 9.0f).translated (0.0f, 3.0f).toNearestInt(), Justification::centred);
        }
    }
}
} // namespace beton::gui
