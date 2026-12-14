#pragma once

#include "PluginProcessor.h"
#include "ConsoleAssets.h"
#include "ConsoleLayout.h"
#include "GeneratorPanel.h"

namespace beton::gui
{
class PresetBox;

/**
    The console (layout "Pult"): a software compositor over the pre-rendered panel.

    The finished picture lives in one image at 2x the 100 % size. The static panel comes
    from the renderer; everything that changes is drawn into that image when it changes
    (knob filmstrips, lit keys, printed values) or every frame (screens, needles, reels),
    and the glass areas get their reflections, light flash and film look from the A / M maps.
    Invisible child components above the panel take the mouse.
*/
class Console : public juce::Component, private juce::Timer, private juce::ChangeListener
{
public:
    enum class Tab { matrix, scope, recipe, presets };

    Console (BetonProcessor& p, std::function<void (int)> setScale);
    ~Console() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void updateScaleKeys() { forceRedraw = true; }
    void randomizeAnimated() { proc.randomize(); sweep = 0.0f; }
    void advanceAnimations (float seconds);
    void showTab (Tab t) { tab = t; forceRedraw = true; tick (0.0f); }

    // called by the monitor's mouse area
    void monitorMouse (juce::Point<float> contentPos, bool down, bool drag);


private:
    struct KnobControl;
    struct HitKey;
    struct MonitorArea;

    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override { forceRedraw = true; }
    void tick (float dt);

    // ---- compositing helpers (asset pixels)
    static juce::Rectangle<int> toAsset (juce::Rectangle<float> logical);
    void restore (juce::Rectangle<int> r);
    void restore (const juce::RectangleList<int>& r);
    void markDirty (juce::Rectangle<int> r);
    void applyGlass (const juce::String& id, const juce::Image& content);
    static void tint (juce::Image& img, float factor);
    static float vignetteAt (float x, float y);     // logical coordinates

    // ---- elements
    void drawKnob (int index, float value);
    void drawLit (int index, bool on);
    void drawText (const juce::String& id, const juce::String& text);
    void drawCounter (const juce::String& id, const juce::String& digits);
    void drawRail();
    void drawVu (int which, float db);
    void drawMonitor();
    void drawScope();
    void drawFilm();
    void drawRadio();
    void drawDeck();
    void drawGrain();
    void drawEcho();
    void phosphorPost (juce::Image& content, bool barrel, float bloomAmount);

    // ---- state helpers
    float value (int paramIndex) const;            // plain value
    float normalised (int paramIndex) const;
    bool  flag (int paramIndex) const { return value (paramIndex) > 0.5f; }
    void  setParam (int paramIndex, float plain);
    int   currentSteps() const;
    juce::String keyScaleText() const;
    int   litIndex (const juce::String& id) const;
    void  onKey (const juce::String& id);
    void  openCallout (std::unique_ptr<juce::Component> content, juce::Rectangle<float> logicalArea, int owner);
    void  savePreset();
    void  deletePreset();

    BetonProcessor& proc;
    std::function<void (int)> setScale;
    juce::SharedResourcePointer<ConsoleAssets> assets;
    juce::Image frame;
    juce::RectangleList<int> dirty;
    bool forceRedraw = true;

    std::vector<std::unique_ptr<KnobControl>> knobs;
    std::vector<std::unique_ptr<HitKey>> keys;
    std::vector<juce::RectangleList<int>> litClip;     // where each lit image may draw (asset px)
    std::vector<int> litState;
    std::vector<float> knobShown;
    std::map<juce::String, juce::String> shownText;
    std::unique_ptr<MonitorArea> monitorArea;
    std::unique_ptr<PresetBox> presetBox;
    CalloutGuard calloutGuard;

    // ---- animation state
    Tab tab = Tab::matrix;
    int lane = pid::fRev;              // step field edited by the rail keys
    int presetCategory = 1;            // category shown in the PRESETS tab
    int lastStep = -1;
    float filmScroll = 0.0f, reelAngle = 0.0f, sweep = 2.0f, time = 0.0f;
    float vuDb[2] { -40.0f, -40.0f };
    std::array<float, 32> stepGlow {};
    juce::String railKey, monitorKey;
    int dragField = -1, dragStep = -1;
    std::vector<juce::Rectangle<float>> tabRects, recipeHits;
    std::vector<std::pair<juce::Rectangle<float>, int>> presetHits, categoryHits;
    std::vector<int> barrelMap;        // main tube: source index per pixel (or -1)
    std::vector<int> barrelMapScope;
    double lastTick = 0.0;
    juce::Random rng { 7 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Console)
};
} // namespace beton::gui
