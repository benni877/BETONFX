#include "GeneratorPanel.h"
#include "PluginProcessor.h"

namespace beton::gui
{
using namespace juce;

GeneratorPanel::GeneratorPanel (BetonProcessor& p, std::function<void()> cb)
    : proc (p), onGenerated (std::move (cb))
{
    auto& gen = proc.generator;

    for (int c = 0; c < PresetGenerator::numCharacters; ++c)
    {
        auto* k = characterKeys.add (new TextButton (PresetGenerator::characterName (c)));
        k->setClickingTogglesState (false);
        k->onClick = [this, c] { proc.generator.settings.character = c; refresh(); };
        addAndMakeVisible (k);
    }
    for (int m = 0; m < PresetGenerator::numModules; ++m)
    {
        auto* k = lockKeys.add (new TextButton (PresetGenerator::moduleName (m)));
        k->setClickingTogglesState (false);
        k->onClick = [this, m]
        {
            auto& l = proc.generator.settings.locks[(size_t) m];
            l = ! l;
            refresh();
        };
        k->setTooltip ("Locked modules keep their current settings when generating.");
        addAndMakeVisible (k);
    }

    wildness.setSliderStyle (Slider::LinearHorizontal);
    wildness.setTextBoxStyle (Slider::TextBoxRight, false, 56, 22);
    wildness.setRange (0.0, 100.0, 1.0);
    wildness.setTextValueSuffix (" %");
    wildness.setColour (Slider::trackColourId, colours::signalRed);
    wildness.setColour (Slider::backgroundColourId, colours::black);
    wildness.setColour (Slider::thumbColourId, colours::paint);
    wildness.setColour (Slider::textBoxTextColourId, colours::paint);
    wildness.setColour (Slider::textBoxOutlineColourId, colours::steelDark);
    wildness.setValue (gen.settings.wildness * 100.0, dontSendNotification);
    wildness.onValueChange = [this] { proc.generator.settings.wildness = (float) wildness.getValue() * 0.01f; };
    addAndMakeVisible (wildness);

    generateButton.getProperties().set ("style", "red");
    generateButton.onClick = [this] { proc.generator.generate(); if (onGenerated) onGenerated(); refresh(); };
    backButton.onClick = [this] { proc.generator.goBack(); if (onGenerated) onGenerated(); refresh(); };
    forwardButton.onClick = [this] { proc.generator.goForward(); if (onGenerated) onGenerated(); refresh(); };
    for (auto* b : { &generateButton, &backButton, &forwardButton })
        addAndMakeVisible (*b);

    proc.presets.addChangeListener (this);
    setSize (width, height);
    refresh();
}

GeneratorPanel::~GeneratorPanel() { proc.presets.removeChangeListener (this); }

void GeneratorPanel::refresh()
{
    const auto& st = proc.generator.settings;
    for (int c = 0; c < characterKeys.size(); ++c)
        characterKeys[c]->setToggleState (st.character == c, dontSendNotification);
    for (int m = 0; m < lockKeys.size(); ++m)
        lockKeys[m]->setToggleState (st.locks[(size_t) m], dontSendNotification);
    backButton.setEnabled (proc.generator.canGoBack());
    forwardButton.setEnabled (proc.generator.canGoForward());
    repaint();
}

void GeneratorPanel::resized()
{
    auto r = getLocalBounds().reduced (14);
    auto top = r.removeFromTop (26);
    forwardButton.setBounds (top.removeFromRight (30));
    top.removeFromRight (64);
    backButton.setBounds (top.removeFromRight (30));

    r.removeFromTop (22);
    auto chars = r.removeFromTop (30);
    const int cw = chars.getWidth() / characterKeys.size();
    for (auto* k : characterKeys) k->setBounds (chars.removeFromLeft (cw).reduced (2, 0));

    r.removeFromTop (24);
    auto row = r.removeFromTop (30);
    wildness.setBounds (row.removeFromLeft (250));
    row.removeFromLeft (14);
    const int lw = row.getWidth() / lockKeys.size();
    for (auto* k : lockKeys) k->setBounds (row.removeFromLeft (lw).reduced (2, 0));

    r.removeFromTop (14);
    generateButton.setBounds (r.removeFromTop (44).withSizeKeepingCentre (240, 44));
}

void GeneratorPanel::paint (Graphics& g)
{
    auto* lf = BetonLookAndFeel::of (*this);
    if (lf == nullptr) return;
    auto r = getLocalBounds().reduced (14);

    auto top = r.removeFromTop (26).toFloat();
    g.setFont (lf->grotesk (16.0f));
    g.setColour (colours::ochreLight);
    g.drawText ("PRESET GENERATOR", top, Justification::centredLeft);
    const int pos = proc.generator.getHistoryPosition(), size = proc.generator.getHistorySize();
    g.setFont (lf->grotesk (11.0f));
    g.setColour (colours::paint.withAlpha (0.8f));
    g.drawText (size > 0 ? String (pos + 1) + " / " + String (size) : String ("- / -"),
                top.withTrimmedRight (30.0f).removeFromRight (64.0f), Justification::centred);
    g.drawText ("HISTORY", top.withTrimmedRight (128.0f).removeFromRight (70.0f), Justification::centredRight);

    auto label = [&] (Rectangle<int> area, const String& text)
    {
        g.setFont (lf->grotesk (10.5f));
        g.setColour (colours::paint.withAlpha (0.65f));
        g.drawText (text, area, Justification::bottomLeft);
    };
    label (r.removeFromTop (20), "CHARACTER  -  which module defines the preset");
    r.removeFromTop (32);
    auto lr = r.removeFromTop (22);
    label (lr.removeFromLeft (264), "WILDNESS");
    label (lr, "LOCK  -  keep these modules");
    r.removeFromTop (32 + 14 + 44 + 6);

    // recipe of the current preset
    g.setFont (lf->grotesk (10.5f));
    g.setColour (colours::paint.withAlpha (0.9f));
    g.drawFittedText (proc.presets.getCurrentName() + "     " + proc.generator.getRecipeText(),
                      r, Justification::centred, 2, 0.8f);
}

//==============================================================================
void showModulePresetMenu (BetonProcessor& p, int module, Component& target)
{
    PopupMenu menu;
    menu.addSectionHeader (String (PresetGenerator::moduleName (module)) + " PRESETS");
    const int current = p.generator.getCurrentBlock (module);
    const char* groups[] = { "SUBTLE", "MEDIUM", "STRONG" };
    for (int gIdx = 0; gIdx < 3; ++gIdx)
    {
        menu.addSectionHeader (groups[gIdx]);
        for (int b = 0; b < PresetGenerator::blocksPerModule; ++b)
        {
            const int e = PresetGenerator::blockEnergy (module, b);
            const int group = e <= 1 ? 0 : (e <= 3 ? 1 : 2);
            if (group == gIdx)
                menu.addItem (b + 1, PresetGenerator::blockName (module, b), true, b == current);
        }
    }
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (target),
                        [&p, module] (int result)
                        {
                            if (result > 0)
                                p.generator.applyBlock (module, result - 1);
                        });
}
} // namespace beton::gui
