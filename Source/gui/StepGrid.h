#pragma once

#include "Widgets.h"
#include "Parameters.h"

namespace beton::gui
{
/** The step matrix: for each step a lamp, slice counter, pitch counter and
    REV / REPEAT / MUTE / STOP keys. Shows 8, 16 or 32 columns. */
class StepGrid : public juce::Component, public Animated
{
public:
    explicit StepGrid (BetonProcessor& p);

    void paint (juce::Graphics&) override;
    void resized() override;
    void animate (float dt) override;

    /** Light chase across all lamps (played when the pattern is randomized). */
    void startSweep() { sweep = 0.0f; }

private:

    struct Column
    {
        std::unique_ptr<Counter> slice, pitch;
        std::unique_ptr<StepKey> rev, mute, stop;
        std::unique_ptr<CycleKey> rep;
    };

    BetonProcessor& proc;
    std::array<Column, (size_t) pid::maxSteps> columns;
    int visibleSteps = 16, currentStep = -1;
    int lastScale = -1;
    std::array<float, (size_t) pid::maxSteps> glow {};   // step lamps with afterglow
    float sweep = 2.0f;                                   // 0..1 while the chase runs

    static constexpr int labelWidth = 92;
    juce::Rectangle<int> rowArea (int row) const;
    juce::Rectangle<int> columnArea (int step) const;
};
} // namespace beton::gui
