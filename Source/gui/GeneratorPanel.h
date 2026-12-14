#pragma once

#include "Widgets.h"

namespace beton::gui
{
/** Remembers when a call-out was closed, so a second click on the control that
    opened it closes it instead of opening it again. */
struct CalloutGuard
{
    struct State { juce::uint32 closedAt = 0; int owner = -1; bool open = false; };
    std::shared_ptr<State> state = std::make_shared<State>();

    bool shouldIgnoreClick (int who) const
    {
        return state->owner == who && (state->open || juce::Time::getMillisecondCounter() - state->closedAt < 400);
    }
    void opened (int who) { state->owner = who; state->open = true; }
    std::function<void()> closedCallback() const
    {
        auto st = state;
        return [st] { st->open = false; st->closedAt = juce::Time::getMillisecondCounter(); };
    }
};

/** Settings of the preset generator, shown in a call-out box from the GENERATE key:
    character, WILDNESS, module locks, history and the recipe of the current preset. */
class GeneratorPanel : public juce::Component, private juce::ChangeListener
{
public:
    GeneratorPanel (BetonProcessor& p, std::function<void()> onGenerated);
    ~GeneratorPanel() override;

    std::function<void()> onClosed;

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

/** The 18 building blocks of one module as a grid of keys (opened from the module's
    nameplate). Stays open while you audition blocks; click outside or on the plate to close. */
class ModulePresetPanel : public juce::Component, private juce::ChangeListener
{
public:
    ModulePresetPanel (BetonProcessor& p, int module);
    ~ModulePresetPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    std::function<void()> onClosed;
    static constexpr int columns = 3, rows = 6, keyW = 196, keyH = 34, gap = 6, header = 52, pad = 14;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void refresh();

    struct BlockKey : public juce::Button
    {
        BlockKey (const juce::String& name, int strength) : juce::Button (name), energy (strength) {}
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
        int energy;
    };

    BetonProcessor& proc;
    int module;
    juce::OwnedArray<BlockKey> keys;
    std::vector<int> order;   // block index per key
};
} // namespace beton::gui
