#pragma once

#include "PluginProcessor.h"
#include "BetonLookAndFeel.h"
#include "Widgets.h"
#include "StepGrid.h"
#include "MacroPanel.h"

namespace beton
{
namespace gui
{
/** Bilingual painted label above any child component (combo boxes). */
class LabeledBox : public juce::Component
{
public:
    LabeledBox (const juce::String& cyrillic, const juce::String& latin, std::unique_ptr<juce::Component> child);
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Component& getChild() { return *child; }

private:
    juce::String cyr, lat;
    std::unique_ptr<juce::Component> child;
};

/** Preset selector: factory + user presets, rebuilt whenever it opens. */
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
};

/** Everything inside the window, laid out at 100 % (1280 x 800) and scaled as a whole. */
class MainView : public juce::Component, private juce::ChangeListener
{
public:
    MainView (BetonProcessor& p, std::function<void (int)> setScale);
    ~MainView() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void updateScaleKeys();

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void savePreset();
    void deletePreset();

    BetonProcessor& proc;
    std::function<void (int)> setScale;

    // header
    PresetBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton, deleteButton;
    juce::TextButton scaleKeys[3];
    VUMeter vuIn, vuOut;
    Knob dryWet, outGain;

    // modules
    ModulePanel slicerPanel, pitchPanel, matrixPanel, timePanel, grainPanel, spacePanel, macroPanel;

    std::unique_ptr<ChoiceKeys> barsKeys, stepsKeys;
    std::unique_ptr<Knob> xfade;

    std::unique_ptr<LabeledBox> keyBox, scaleBox;
    std::unique_ptr<Switch> modeSwitch;

    std::unique_ptr<StepGrid> grid;
    juce::TextButton randomButton;
    std::unique_ptr<Knob> rndAmount;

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

private:
    BetonProcessor& proc;
    gui::BetonLookAndFeel lnf;
    std::unique_ptr<gui::MainView> view;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BetonEditor)
};
} // namespace beton
