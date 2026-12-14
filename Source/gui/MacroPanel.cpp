#include "MacroPanel.h"
#include "PluginProcessor.h"

namespace beton::gui
{
using namespace juce;

namespace
{
    const char* macroCyr[] = { "\xd0\x9c\xd0\x90\xd0\x9a\xd0\xa0\xd0\x9e 1", "\xd0\x9c\xd0\x90\xd0\x9a\xd0\xa0\xd0\x9e 2",
                               "\xd0\x9c\xd0\x90\xd0\x9a\xd0\xa0\xd0\x9e 3", "\xd0\x9c\xd0\x90\xd0\x9a\xd0\xa0\xd0\x9e 4" };

    /** Builds the target menu, grouped by module. Item id = parameter index + 1. */
    PopupMenu buildTargetMenu()
    {
        PopupMenu menu;
        struct Group { const char* name; int from, to; };
        const Group groups[] = {
            { "MASTER",        pid::dryWet,  pid::rndAmount },
            { "01 SLICER",     pid::slcOn,   pid::slcXfade },
            { "02 PITCH",      pid::pitOn,   pid::pitMode },
            { "03 TIME",       pid::timOn,   pid::timStopDur },
            { "04 GRAIN",      pid::grnOn,   pid::grnQuant },
            { "05 SPACE",      pid::spcOn,   pid::dlyMix },
        };
        for (const auto& grp : groups)
        {
            PopupMenu sub;
            for (int i = grp.from; i <= grp.to; ++i)
                if (MacroManager::isAssignable (i))
                    sub.addItem (i + 1, pid::name (i));
            menu.addSubMenu (grp.name, sub);
        }
        PopupMenu steps;
        for (int s = 0; s < pid::maxSteps; ++s)
        {
            PopupMenu st;
            for (int f = 0; f < pid::numStepFields; ++f)
                st.addItem (pid::step (s, f) + 1, pid::name (pid::step (s, f)));
            steps.addSubMenu ("Step " + String (s + 1), st);
        }
        menu.addSubMenu ("STEPS", steps);
        return menu;
    }
}

//==============================================================================
MacroPanel::MacroPanel (BetonProcessor& p) : proc (p)
{
    for (int m = 0; m < 4; ++m)
    {
        knobs[(size_t) m] = std::make_unique<Knob> (p, pid::macro1 + m, String::fromUTF8 (macroCyr[m]), "MACRO " + String (m + 1));
        addAndMakeVisible (*knobs[(size_t) m]);
        auto& b = assignButtons[(size_t) m];
        b.setButtonText (String::fromUTF8 ("\xd0\x9d\xd0\x90\xd0\x97\xd0\x9d. / ASSIGN"));   // НАЗН.
        b.onClick = [this, m] { openAssign (m); };
        addAndMakeVisible (b);
    }
    proc.macros.addChangeListener (this);
}

MacroPanel::~MacroPanel() { proc.macros.removeChangeListener (this); }

void MacroPanel::resized()
{
    auto r = getLocalBounds();
    const int cellW = r.getWidth() / 2, cellH = r.getHeight() / 2;
    for (int m = 0; m < 4; ++m)
    {
        auto cell = Rectangle<int> (r.getX() + (m % 2) * cellW, r.getY() + (m / 2) * cellH, cellW, cellH).reduced (3, 0);
        assignButtons[(size_t) m].setBounds (cell.removeFromBottom (20).reduced (2, 0));
        cell.removeFromBottom (13);   // lamp row
        knobs[(size_t) m]->setBounds (cell);
    }
}

void MacroPanel::paint (Graphics& g)
{
    // small lamps showing how many targets a macro drives
    auto* lf = BetonLookAndFeel::of (*this);
    if (lf == nullptr) return;
    for (int m = 0; m < 4; ++m)
    {
        const auto b = assignButtons[(size_t) m].getBounds().toFloat();
        int used = 0;
        for (int s = 0; s < MacroManager::slotsPerMacro; ++s)
            if (proc.macros.getTarget (m, s) >= 0) ++used;
        for (int s = 0; s < MacroManager::slotsPerMacro; ++s)
            lf->drawLamp (g, Rectangle<float> (7.0f, 7.0f).withPosition (b.getCentreX() - 16.0f + (float) s * 8.0f, b.getY() - 10.5f),
                          colours::ochreLight, s < used);
    }
}

void MacroPanel::openAssign (int m)
{
    auto view = std::make_unique<MacroAssignView> (proc, m);
    view->setSize (380, 190);
    // launch inside the scaled main view so the box follows the UI size
    Component* root = this;
    while (root->getParentComponent() != nullptr && root->getComponentID() != "main")
        root = root->getParentComponent();
    const auto area = root->getLocalArea (this, assignButtons[(size_t) m].getBounds());
    CallOutBox::launchAsynchronously (std::move (view), area, root);
}

//==============================================================================
MacroAssignView::MacroAssignView (BetonProcessor& p, int m) : proc (p), macro (m)
{
    for (int s = 0; s < 4; ++s)
    {
        auto& row = rows[(size_t) s];
        row.target.onClick = [this, s] { chooseTarget (s); };
        row.depth.setSliderStyle (Slider::LinearHorizontal);
        row.depth.setTextBoxStyle (Slider::TextBoxRight, false, 52, 20);
        row.depth.setRange (-100.0, 100.0, 1.0);
        row.depth.setTextValueSuffix (" %");
        row.depth.setColour (Slider::trackColourId, colours::ochre);
        row.depth.setColour (Slider::backgroundColourId, colours::black);
        row.depth.setColour (Slider::thumbColourId, colours::paint);
        row.depth.setColour (Slider::textBoxTextColourId, colours::paint);
        row.depth.setColour (Slider::textBoxOutlineColourId, colours::steelDark);
        row.depth.onValueChange = [this, s]
        {
            const int target = proc.macros.getTarget (macro, s);
            if (target >= 0)
                proc.macros.setSlot (macro, s, target, (float) rows[(size_t) s].depth.getValue() * 0.01f);
        };
        row.clear.onClick = [this, s] { proc.macros.setSlot (macro, s, -1, 0.5f); };
        addAndMakeVisible (row.target);
        addAndMakeVisible (row.depth);
        addAndMakeVisible (row.clear);
    }
    proc.macros.addChangeListener (this);
    refresh();
}

MacroAssignView::~MacroAssignView() { proc.macros.removeChangeListener (this); }

void MacroAssignView::refresh()
{
    for (int s = 0; s < 4; ++s)
    {
        auto& row = rows[(size_t) s];
        const int target = proc.macros.getTarget (macro, s);
        row.target.setButtonText (target >= 0 ? pid::name (target) : String::fromUTF8 ("\xe2\x80\x94 \xd0\xa6\xd0\x95\xd0\x9b\xd0\xac / TARGET \xe2\x80\x94"));
        row.depth.setValue (proc.macros.getDepth (macro, s) * 100.0, dontSendNotification);
        row.depth.setEnabled (target >= 0);
        row.clear.setEnabled (target >= 0);
    }
}

void MacroAssignView::chooseTarget (int slot)
{
    auto menu = buildTargetMenu();
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (rows[(size_t) slot].target),
                        [safe = Component::SafePointer<MacroAssignView> (this), slot] (int result)
                        {
                            if (safe == nullptr || result <= 0) return;
                            safe->proc.macros.setSlot (safe->macro, slot, result - 1,
                                                       (float) safe->rows[(size_t) slot].depth.getValue() * 0.01f);
                        });
}

void MacroAssignView::resized()
{
    auto r = getLocalBounds().reduced (10);
    r.removeFromTop (26);
    for (auto& row : rows)
    {
        auto line = r.removeFromTop (36).reduced (0, 4);
        row.clear.setBounds (line.removeFromRight (28));
        line.removeFromRight (6);
        row.target.setBounds (line.removeFromLeft (170));
        line.removeFromLeft (6);
        row.depth.setBounds (line);
    }
}

void MacroAssignView::paint (Graphics& g)
{
    if (auto* lf = BetonLookAndFeel::of (*this))
    {
        g.setFont (lf->grotesk (14.0f));
        g.setColour (colours::ochreLight);
        g.drawText (String::fromUTF8 (macroCyr[macro]) + "  /  MACRO " + String (macro + 1) + "  -  "
                        + String::fromUTF8 ("\xd0\x9d\xd0\x90\xd0\x97\xd0\x9d\xd0\x90\xd0\xa7\xd0\x95\xd0\x9d\xd0\x98\xd0\x95") + " / ROUTING",
                    getLocalBounds().reduced (10).removeFromTop (22), Justification::centredLeft);
    }
}
} // namespace beton::gui
