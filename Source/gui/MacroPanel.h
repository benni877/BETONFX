#pragma once

#include "Widgets.h"

namespace beton::gui
{
/** Content of MODULE 06: four macro knobs, each with an ASSIGN key that opens
    the routing editor (up to 4 targets with depth per macro). */
class MacroPanel : public juce::Component, private juce::ChangeListener
{
public:
    explicit MacroPanel (BetonProcessor& p);
    ~MacroPanel() override;

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }
    void openAssign (int macro);

    BetonProcessor& proc;
    std::shared_ptr<std::pair<int, juce::uint32>> lastClosed = std::make_shared<std::pair<int, juce::uint32>> (-1, 0u);
    std::array<std::unique_ptr<Knob>, 4> knobs;
    std::array<juce::TextButton, 4> assignButtons;
};

/** Routing editor shown in a call-out box. */
class MacroAssignView : public juce::Component, private juce::ChangeListener
{
public:
    MacroAssignView (BetonProcessor& p, int macro);
    ~MacroAssignView() override;

    std::function<void()> onClosed;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void refresh();
    void chooseTarget (int slot);

    BetonProcessor& proc;
    int macro;
    struct Row
    {
        juce::TextButton target;
        juce::Slider depth;
        juce::TextButton clear { "X" };
    };
    std::array<Row, 4> rows;
};
} // namespace beton::gui
