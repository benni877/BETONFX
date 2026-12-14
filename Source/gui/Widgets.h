#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "BetonLookAndFeel.h"

namespace beton { class BetonProcessor; }

namespace beton::gui
{
/** Anything that moves. The main view calls animate() at 60 fps for all of them. */
struct Animated
{
    virtual ~Animated() = default;
    virtual void animate (float dt) = 0;
};

/** Exponential approach with time constant tau (seconds). */
inline float approach (float current, float target, float dt, float tau)
{
    return target + (current - target) * std::exp (-dt / juce::jmax (1.0e-4f, tau));
}

//==============================================================================
/** Large black bakelite knob with painted scale, stencil label and value readout.
    Animates to new values (presets, randomize) and shows macro modulation. */
class Knob : public juce::Component, public Animated
{
public:
    Knob (BetonProcessor& p, int paramIndex, const juce::String& label, bool small = false);
    ~Knob() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void animate (float dt) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

    juce::Slider slider;

private:
    BetonProcessor& proc;
    int index;
    juce::RangedAudioParameter& param;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
    juce::String label;
    bool isSmall;
    float shownPos = -1.0f, shownMod = -1.0f;
    juce::String lastText;
};

/** Toggle switch (Kippschalter) with an incandescent lamp; the lever flips animated. */
class Switch : public juce::ToggleButton, public Animated
{
public:
    Switch (BetonProcessor& p, int paramIndex, const juce::String& label, const juce::String& subLabel = {},
            juce::Colour lamp = colours::signalRed, const juce::String& onText = "ON", const juce::String& offText = "OFF");
    void animate (float dt) override;

private:
    std::unique_ptr<juce::ButtonParameterAttachment> attachment;
    float lever = 0.0f, glow = 0.0f;
};

/** Massive step key with a lamp, bound to a bool parameter. */
class StepKey : public juce::ToggleButton, public Animated
{
public:
    StepKey (BetonProcessor& p, int paramIndex, juce::Colour lamp);
    void animate (float dt) override;

private:
    std::unique_ptr<juce::ButtonParameterAttachment> attachment;
    float glow = 0.0f, press = 0.0f;
};

/** Row of keys that select one entry of a choice parameter. */
class ChoiceKeys : public juce::Component
{
public:
    ChoiceKeys (BetonProcessor& p, int paramIndex, const juce::StringArray& labels, const juce::String& title);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void update (float value);

    juce::RangedAudioParameter& param;
    juce::OwnedArray<juce::TextButton> keys;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    juce::String title;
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

/** Mechanical counter: drag vertically to change; the digit drum rolls to new values. */
class Counter : public juce::Slider, public Animated
{
public:
    Counter (BetonProcessor& p, int paramIndex, bool showSign);
    void animate (float dt) override;

private:
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
    int shown = 0, from = 0;
    float t = 1.0f;
};

/** Combo box bound to a choice parameter. */
class ParamCombo : public juce::ComboBox
{
public:
    ParamCombo (BetonProcessor& p, int paramIndex, const juce::StringArray& items);

private:
    std::unique_ptr<juce::ComboBoxParameterAttachment> attachment;
};

/** Analogue VU meter: needle with spring-mass ballistics (slight overshoot), 0 VU = -18 dBFS. */
class VUMeter : public juce::Component, public Animated
{
public:
    VUMeter (std::atomic<float>* levels, const juce::String& label);
    void paint (juce::Graphics&) override;
    void animate (float dt) override;

private:
    static float vuToPos (float vu) noexcept;

    std::atomic<float>* levels;
    juce::String label;
    float pos = 0.0f, vel = 0.0f, peakGlow = 0.0f;
};

/** Pilot lamp in the header (power / signal). */
class PilotLamp : public juce::Component, public Animated
{
public:
    PilotLamp (const juce::String& label, juce::Colour colour, std::function<float()> level);
    void paint (juce::Graphics&) override;
    void animate (float dt) override;

private:
    juce::String label;
    juce::Colour colour;
    std::function<float()> level;
    float glow = 0.0f, flicker = 0.0f;
    juce::Random rng;
};

/** Tape transport window in MODULE 03: two reels that turn with the read head
    (backwards on reversed steps, slower in half-time, braking on tape stop). */
class TapeDeck : public juce::Component, public Animated
{
public:
    explicit TapeDeck (BetonProcessor& p);
    void paint (juce::Graphics&) override;
    void animate (float dt) override;

private:
    void drawReel (juce::Graphics&, juce::Point<float> c, float r, float pack, float angle) const;

    BetonProcessor& proc;
    float angleL = 0.0f, angleR = 0.0f, speed = 0.0f;
};

/** A heavy concrete block set into the wall, with nameplate and screws. */
class ModulePanel : public juce::Component, public juce::SettableTooltipClient
{
public:
    ModulePanel (const juce::String& number, const juce::String& title);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    /** Called when the nameplate is clicked (module presets). */
    std::function<void()> onPlateClick;

    /** Optional module ON switch shown in the top-right corner. */
    void setBypassSwitch (std::unique_ptr<Switch> s);
    Switch* getBypassSwitch() const noexcept { return onSwitch.get(); }
    juce::Rectangle<int> getContentArea() const;

    /** Small painted caption (sub-sections inside a module). */
    void addCaption (juce::Rectangle<int> area, const juce::String& text) { captions.push_back ({ area, text }); repaint(); }
    void clearCaptions() { captions.clear(); }

    static constexpr int plateHeight = 46;

private:
    juce::String number, title;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> captions;
    std::unique_ptr<Switch> onSwitch;
    juce::Rectangle<float> plateArea;
};
} // namespace beton::gui
