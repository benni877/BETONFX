#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "BetonLookAndFeel.h"

namespace beton { class BetonProcessor; }

namespace beton::gui
{
/** Large black bakelite knob with a painted scale and a bilingual label. */
class Knob : public juce::Component
{
public:
    Knob (BetonProcessor& p, int paramIndex, const juce::String& cyrillic, const juce::String& latin, bool small = false);
    ~Knob() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

    juce::Slider slider;

private:
    juce::RangedAudioParameter& param;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
    juce::String cyr, lat;
    bool isSmall;
};

/** Toggle switch (Kippschalter) with lamp, bound to a bool parameter. */
class Switch : public juce::ToggleButton
{
public:
    Switch (BetonProcessor& p, int paramIndex, const juce::String& label,
            juce::Colour lamp = colours::signalRed, const juce::String& onText = {}, const juce::String& offText = {});

private:
    std::unique_ptr<juce::ButtonParameterAttachment> attachment;
};

/** Massive step key with a lamp, bound to a bool parameter. */
class StepKey : public juce::ToggleButton
{
public:
    StepKey (BetonProcessor& p, int paramIndex, juce::Colour lamp);

private:
    std::unique_ptr<juce::ButtonParameterAttachment> attachment;
};

/** Row of keys that select one entry of a choice parameter. */
class ChoiceKeys : public juce::Component
{
public:
    ChoiceKeys (BetonProcessor& p, int paramIndex, const juce::StringArray& labels,
                const juce::String& cyrillic, const juce::String& latin);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void update (float value);

    juce::RangedAudioParameter& param;
    juce::OwnedArray<juce::TextButton> keys;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    juce::String cyr, lat;
};

/** Key that cycles through a choice parameter (used for 1x / 2x / 4x repeats). */
class CycleKey : public juce::TextButton
{
public:
    CycleKey (BetonProcessor& p, int paramIndex, const juce::StringArray& labels);

private:
    juce::RangedAudioParameter& param;
    juce::StringArray labels;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

/** Momentary push button: parameter = 1 while held (tape stop). */
class MomentaryButton : public juce::TextButton
{
public:
    MomentaryButton (BetonProcessor& p, int paramIndex, const juce::String& text);
    void buttonStateChanged() override;

private:
    std::unique_ptr<juce::ParameterAttachment> attachment;
    bool held = false;
};

/** Mechanical counter display, drag vertically to change (slice / pitch). */
class Counter : public juce::Slider
{
public:
    Counter (BetonProcessor& p, int paramIndex, bool showSign);

private:
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
};

/** Combo box bound to a choice parameter. */
class ParamCombo : public juce::ComboBox
{
public:
    ParamCombo (BetonProcessor& p, int paramIndex, const juce::StringArray& items);

private:
    std::unique_ptr<juce::ComboBoxParameterAttachment> attachment;
};

/** Analogue VU meter with a needle (0 VU = -18 dBFS). */
class VUMeter : public juce::Component, private juce::Timer
{
public:
    VUMeter (std::atomic<float>* levels, const juce::String& cyrillic, const juce::String& latin);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    float vuToPos (float vu) const noexcept;

    std::atomic<float>* levels;
    juce::String cyr, lat;
    float needle = -20.0f;     // in VU
    float peakHold = 0.0f;
};

/** A heavy concrete block set into the wall, with nameplate and screws. */
class ModulePanel : public juce::Component
{
public:
    ModulePanel (const juce::String& number, const juce::String& title);
    void paint (juce::Graphics&) override;
    void resized() override;

    /** Optional module ON switch shown in the top-right corner. */
    void setBypassSwitch (std::unique_ptr<Switch> s);
    juce::Rectangle<int> getContentArea() const;

    /** Small painted caption (e.g. sub-sections inside a module). */
    void addCaption (juce::Rectangle<int> area, const juce::String& text) { captions.push_back ({ area, text }); repaint(); }
    void clearCaptions() { captions.clear(); }

    static constexpr int plateHeight = 46;

private:
    juce::String number, title;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> captions;
    std::unique_ptr<Switch> onSwitch;
};
} // namespace beton::gui
