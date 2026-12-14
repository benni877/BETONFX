#pragma once

#include "PluginProcessor.h"
#include "BetonLookAndFeel.h"
#include "Widgets.h"
#include "StepGrid.h"
#include "MacroPanel.h"
#include "GeneratorPanel.h"
#include "Console.h"

namespace beton
{
namespace gui
{
/** Painted label above any child component (combo boxes). */
class LabeledBox : public juce::Component
{
public:
    LabeledBox (const juce::String& title, std::unique_ptr<juce::Component> child);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::String title;
    std::unique_ptr<juce::Component> child;
};

/** Preset selector: Init, 6 factory categories (sub-menus) and user presets. */
class PresetBox : public juce::ComboBox
{
public:
    explicit PresetBox (BetonProcessor& p);
    void showPopup() override;
    void rebuild();
    void step (int delta);

private:
    BetonProcessor& proc;
    juce::Array<juce::File> userFiles;
    juce::Array<int> order;   // item ids in browse order
};

/** Everything inside the window, laid out at 100 % (1280 x 800) and scaled as a whole.
    Also drives all animations at 60 fps. */
class MainView : public juce::Component, private juce::ChangeListener, private juce::Timer
{
public:
    MainView (BetonProcessor& p, std::function<void (int)> setScale);
    ~MainView() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void updateScaleKeys();

    /** Same as pressing RANDOMIZE (with the light chase). */
    void randomizeAnimated() { proc.randomize(); grid->startSweep(); }

    /** Runs the animations without a message loop (used by the snapshot tool). */
    void advanceAnimations (float seconds) { for (float t = 0.0f; t < seconds; t += 1.0f / 60.0f) for (auto* a : animated) a->animate (1.0f / 60.0f); }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void collectAnimated (juce::Component& c);
    void savePreset();
    void deletePreset();

    BetonProcessor& proc;
    std::function<void (int)> setScale;
    std::vector<Animated*> animated;
    double lastTick = 0.0;

    // header
    PresetBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "SAVE" }, deleteButton { "DELETE" };
    juce::TextButton generateButton { "GENERATE" }, generatorMenuButton { "..." };
    void openGeneratorPanel();
    void openModulePresets (ModulePanel& panel, int module);
    CalloutGuard calloutGuard;
    enum { ownerGenerator = 100 };
    juce::TextButton scaleKeys[3];
    VUMeter vuIn, vuOut;
    Knob dryWet, outGain;
    PilotLamp powerLamp, signalLamp;

    // modules
    ModulePanel slicerPanel, pitchPanel, matrixPanel, timePanel, grainPanel, spacePanel, macroPanel;

    std::unique_ptr<ChoiceKeys> barsKeys, stepsKeys;
    std::unique_ptr<Knob> xfade;

    std::unique_ptr<LabeledBox> keyBox, scaleBox;
    std::unique_ptr<Switch> modeSwitch;

    std::unique_ptr<StepGrid> grid;
    juce::TextButton randomButton { "RANDOMIZE" };
    std::unique_ptr<Knob> rndAmount;

    std::unique_ptr<TapeDeck> deck;
    std::unique_ptr<Switch> halfSwitch, lockSwitch;
    std::unique_ptr<Knob> stretch, stopDur;
    std::unique_ptr<MomentaryButton> tapeButton;

    std::unique_ptr<Knob> grnSize, grnDensity, grnPosJit, grnMix, grnPitJit, grnSpread;
    std::unique_ptr<Switch> grnQuant;

    std::unique_ptr<Knob> revSize, revDecay, revDamp, revMix, dlyTime, dlyFb, dlyMix;
    std::unique_ptr<Switch> revFreeze, dlyPP;

    std::unique_ptr<MacroPanel> macros;
};
} // namespace gui

class BetonEditor : public juce::AudioProcessorEditor
{
public:
    explicit BetonEditor (BetonProcessor&);
    ~BetonEditor() override;

    void resized() override;
    void setUiScale (int percent);
    void advanceAnimations (float seconds) { view->advanceAnimations (seconds); }
    void randomizeAnimated() { view->randomizeAnimated(); }
    void showMonitorTab (int t) { view->showTab ((gui::Console::Tab) t); }

private:
    BetonProcessor& proc;
    gui::BetonLookAndFeel lnf;
    std::unique_ptr<gui::Console> view;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BetonEditor)
};
} // namespace beton
