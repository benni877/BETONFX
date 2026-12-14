#pragma once

#include "Widgets.h"

namespace beton::gui
{
/** Settings of the preset generator, shown in a call-out box from the GENERATE key:
    character, WILDNESS, module locks, history and the recipe of the current preset. */
class GeneratorPanel : public juce::Component, private juce::ChangeListener
{
public:
    GeneratorPanel (BetonProcessor& p, std::function<void()> onGenerated);
    ~GeneratorPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int width = 600, height = 286;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void refresh();

    BetonProcessor& proc;
    std::function<void()> onGenerated;

    juce::OwnedArray<juce::TextButton> characterKeys, lockKeys;
    juce::Slider wildness;
    juce::TextButton generateButton { "GENERATE" }, backButton { "<" }, forwardButton { ">" };
};

/** Popup menu with the 18 building blocks of one module (opened from its nameplate). */
void showModulePresetMenu (BetonProcessor& p, int module, juce::Component& target);
} // namespace beton::gui
