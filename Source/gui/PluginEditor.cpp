#include "PluginEditor.h"

namespace beton
{
namespace gui
{
using namespace juce;

namespace
{
    constexpr int W = Textures::baseWidth, H = Textures::baseHeight;
}

//==============================================================================
LabeledBox::LabeledBox (const String& t, std::unique_ptr<Component> ch)
    : title (t), child (std::move (ch))
{
    addAndMakeVisible (*child);
}

void LabeledBox::resized() { child->setBounds (getLocalBounds().withTrimmedTop (20)); }

void LabeledBox::paint (Graphics& g)
{
    if (auto* lf = BetonLookAndFeel::of (*this))
        lf->drawStencilText (g, title, getLocalBounds().toFloat().removeFromTop (19.0f), 12.0f,
                             colours::black.withAlpha (0.9f), Justification::bottomLeft, true, 0.3f);
}

//==============================================================================
PresetBox::PresetBox (BetonProcessor& p) : proc (p)
{
    setTitle ("Preset");
    rebuild();
    onChange = [this]
    {
        const int id = getSelectedId();
        if (id <= 0) return;
        if (id < 1000)
            proc.selectFactoryPreset (id - 1);
        else if (isPositiveAndBelow (id - 1000, userFiles.size()))
            proc.presets.loadUser (userFiles[id - 1000]);
        setText (proc.presets.getCurrentName(), dontSendNotification);
    };
}

void PresetBox::rebuild()
{
    clear (dontSendNotification);
    order.clearQuick();
    auto* root = getRootMenu();

    // "Init" first, then one sub-menu per category
    root->addItem (1, proc.presets.factoryName (0));
    order.add (1);
    for (const auto& cat : PresetManager::categories())
    {
        PopupMenu sub;
        for (int i = 1; i < proc.presets.numFactory(); ++i)
            if (proc.presets.factoryCategory (i) == cat)
            {
                sub.addItem (i + 1, proc.presets.factoryName (i));
                order.add (i + 1);
            }
        root->addSubMenu (cat.toUpperCase(), sub);
    }

    userFiles = proc.presets.userPresets();
    if (! userFiles.isEmpty())
    {
        PopupMenu sub;
        for (int i = 0; i < userFiles.size(); ++i)
        {
            sub.addItem (1000 + i, userFiles[i].getFileNameWithoutExtension());
            order.add (1000 + i);
        }
        root->addSeparator();
        root->addSubMenu ("USER", sub);
    }
    setText (proc.presets.getCurrentName(), dontSendNotification);
}

void PresetBox::showPopup()
{
    rebuild();
    ComboBox::showPopup();
}

void PresetBox::step (int delta)
{
    rebuild();
    if (order.isEmpty()) return;
    const auto name = proc.presets.getCurrentName().upToFirstOccurrenceOf (" *", false, false);
    int cur = -1;
    for (int i = 0; i < order.size(); ++i)
    {
        const int id = order[i];
        const auto itemName = id < 1000 ? proc.presets.factoryName (id - 1) : userFiles[id - 1000].getFileNameWithoutExtension();
        if (itemName == name) { cur = i; break; }
    }
    const int next = cur < 0 ? 0 : (cur + delta + order.size()) % order.size();
    setSelectedId (order[next], sendNotificationSync);
}

//==============================================================================
MainView::MainView (BetonProcessor& p, std::function<void (int)> scaleFn)
    : proc (p), setScale (std::move (scaleFn)),
      presetBox (p),
      vuIn (p.inputLevel, "INPUT"),
      vuOut (p.outputLevel, "OUTPUT"),
      dryWet (p, pid::dryWet, "DRY / WET"),
      outGain (p, pid::outGain, "OUTPUT"),
      powerLamp ("POWER", colours::ochreLight, [] { return 0.85f; }),
      signalLamp ("SIGNAL", colours::signalRed, [&p]
      {
          const float rms = 0.5f * (p.outputLevel[0].load() + p.outputLevel[1].load());
          return jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (rms, -100.0f) + 48.0f) / 30.0f);
      }),
      slicerPanel ("MODULE 01", "SLICER"),
      pitchPanel  ("MODULE 02", "PITCH"),
      matrixPanel ("MODULE 01 + 02", "STEP MATRIX"),
      timePanel   ("MODULE 03", "TIME"),
      grainPanel  ("MODULE 04", "GRAIN"),
      spacePanel  ("MODULE 05", "SPACE"),
      macroPanel  ("MODULE 06", "MACRO")
{
    setComponentID ("main");
    setOpaque (true);

    // ---- header
    addAndMakeVisible (presetBox);
    for (auto* b : { &prevButton, &nextButton, &saveButton, &deleteButton })
        addAndMakeVisible (*b);
    generateButton.getProperties().set ("style", "red");
    generateButton.setTooltip ("Builds a new preset from module building blocks (settings: the key on the right).");
    generateButton.onClick = [this] { proc.generator.generate(); grid->startSweep(); };
    generatorMenuButton.setTooltip ("Preset generator: character, wildness, locks, history");
    generatorMenuButton.onClick = [this] { openGeneratorPanel(); };
    addAndMakeVisible (generateButton);
    addAndMakeVisible (generatorMenuButton);
    prevButton.onClick = [this] { presetBox.step (-1); };
    nextButton.onClick = [this] { presetBox.step (1); };
    saveButton.onClick = [this] { savePreset(); };
    deleteButton.onClick = [this] { deletePreset(); };

    const int scales[] = { 100, 150, 200 };
    for (int i = 0; i < 3; ++i)
    {
        scaleKeys[i].setButtonText (String (scales[i]) + "%");
        scaleKeys[i].onClick = [this, s = scales[i]] { if (setScale) setScale (s); };
        addAndMakeVisible (scaleKeys[i]);
    }
    updateScaleKeys();

    for (Component* c : { (Component*) &vuIn, (Component*) &vuOut, (Component*) &dryWet, (Component*) &outGain,
                          (Component*) &powerLamp, (Component*) &signalLamp })
        addAndMakeVisible (c);

    // ---- panels
    for (auto* panel : { &slicerPanel, &pitchPanel, &matrixPanel, &timePanel, &grainPanel, &spacePanel, &macroPanel })
        addAndMakeVisible (*panel);

    slicerPanel.setBypassSwitch (std::make_unique<Switch> (p, pid::slcOn, String()));
    pitchPanel.setBypassSwitch (std::make_unique<Switch> (p, pid::pitOn, String()));
    timePanel.setBypassSwitch (std::make_unique<Switch> (p, pid::timOn, String()));
    grainPanel.setBypassSwitch (std::make_unique<Switch> (p, pid::grnOn, String()));
    spacePanel.setBypassSwitch (std::make_unique<Switch> (p, pid::spcOn, String()));

    // MODULE 01
    barsKeys = std::make_unique<ChoiceKeys> (p, pid::slcBars, StringArray { "1", "2", "4" }, "BARS");
    stepsKeys = std::make_unique<ChoiceKeys> (p, pid::slcSteps, StringArray { "8", "16", "32" }, "STEPS");
    xfade = std::make_unique<Knob> (p, pid::slcXfade, "XFADE", true);
    for (Component* c : { (Component*) barsKeys.get(), (Component*) stepsKeys.get(), (Component*) xfade.get() })
        slicerPanel.addAndMakeVisible (c);

    // MODULE 02
    StringArray scaleNames { "Major", "Minor", "Dorian", "Phrygian", "Harmonic Minor",
                             "Pentatonic Major", "Pentatonic Minor", "Chromatic" };
    keyBox = std::make_unique<LabeledBox> ("KEY", std::make_unique<ParamCombo> (p, pid::pitKey, choices::keys()));
    scaleBox = std::make_unique<LabeledBox> ("SCALE", std::make_unique<ParamCombo> (p, pid::pitScale, scaleNames));
    modeSwitch = std::make_unique<Switch> (p, pid::pitMode, "DETECT", "SNAP MODE", colours::ochreLight, "DET", "INT");
    modeSwitch->setTooltip ("Up (DET, default): the playing note is tracked continuously - every result lands on a note of the key.\nDown (INT): fixed intervals without pitch tracking (drums, chords, noise).");
    for (Component* c : { (Component*) keyBox.get(), (Component*) scaleBox.get(), (Component*) modeSwitch.get() })
        pitchPanel.addAndMakeVisible (c);

    // MATRIX
    grid = std::make_unique<StepGrid> (p);
    matrixPanel.addAndMakeVisible (*grid);
    randomButton.getProperties().set ("style", "red");
    randomButton.onClick = [this] { proc.randomize(); grid->startSweep(); };
    randomButton.setTooltip ("Rolls slices, reverse, repeats and pitches - always in the selected key.");
    matrixPanel.addAndMakeVisible (randomButton);
    rndAmount = std::make_unique<Knob> (p, pid::rndAmount, "AMOUNT", true);
    matrixPanel.addAndMakeVisible (*rndAmount);

    // MODULE 03
    deck = std::make_unique<TapeDeck> (p);
    halfSwitch = std::make_unique<Switch> (p, pid::timHalf, "HALF", "HALF-TIME", colours::ochreLight);
    lockSwitch = std::make_unique<Switch> (p, pid::timLock, "LOCK", "KEEP PITCH", colours::ochreLight);
    stretch = std::make_unique<Knob> (p, pid::timStretch, "STRETCH");
    tapeButton = std::make_unique<MomentaryButton> (p, pid::timStop, "TAPE STOP");
    stopDur = std::make_unique<Knob> (p, pid::timStopDur, "STOP TIME");
    for (Component* c : { (Component*) deck.get(), (Component*) halfSwitch.get(), (Component*) lockSwitch.get(),
                          (Component*) stretch.get(), (Component*) tapeButton.get(), (Component*) stopDur.get() })
        timePanel.addAndMakeVisible (c);

    // MODULE 04
    grnSize    = std::make_unique<Knob> (p, pid::grnSize, "SIZE");
    grnDensity = std::make_unique<Knob> (p, pid::grnDensity, "DENSITY");
    grnPosJit  = std::make_unique<Knob> (p, pid::grnPosJit, "SCATTER");
    grnMix     = std::make_unique<Knob> (p, pid::grnMix, "MIX");
    grnPitJit  = std::make_unique<Knob> (p, pid::grnPitJit, "PITCH JIT");
    grnSpread  = std::make_unique<Knob> (p, pid::grnSpread, "SPREAD");
    grnQuant   = std::make_unique<Switch> (p, pid::grnQuant, "QUANT", "IN SCALE", colours::ochreLight);
    for (Component* c : { (Component*) grnSize.get(), (Component*) grnDensity.get(), (Component*) grnPosJit.get(),
                          (Component*) grnMix.get(), (Component*) grnPitJit.get(), (Component*) grnSpread.get(),
                          (Component*) grnQuant.get() })
        grainPanel.addAndMakeVisible (c);

    // MODULE 05
    revSize   = std::make_unique<Knob> (p, pid::revSize, "SIZE");
    revDecay  = std::make_unique<Knob> (p, pid::revDecay, "DECAY");
    revDamp   = std::make_unique<Knob> (p, pid::revDamp, "DAMPING");
    revMix    = std::make_unique<Knob> (p, pid::revMix, "MIX");
    revFreeze = std::make_unique<Switch> (p, pid::revFreeze, "FREEZE", "HOLD TAIL", colours::ochreLight);
    dlyTime   = std::make_unique<Knob> (p, pid::dlyTime, "TIME");
    dlyFb     = std::make_unique<Knob> (p, pid::dlyFb, "FEEDBACK");
    dlyMix    = std::make_unique<Knob> (p, pid::dlyMix, "MIX");
    dlyPP     = std::make_unique<Switch> (p, pid::dlyPP, "PING-PONG", "STEREO", colours::ochreLight);
    for (Component* c : { (Component*) revSize.get(), (Component*) revDecay.get(), (Component*) revDamp.get(),
                          (Component*) revMix.get(), (Component*) revFreeze.get(), (Component*) dlyTime.get(),
                          (Component*) dlyFb.get(), (Component*) dlyMix.get(), (Component*) dlyPP.get() })
        spacePanel.addAndMakeVisible (c);

    // module presets: click a nameplate
    const std::pair<ModulePanel*, int> plates[] = { { &slicerPanel, PresetGenerator::mSlicer }, { &pitchPanel, PresetGenerator::mPitch },
                                                    { &timePanel, PresetGenerator::mTime }, { &grainPanel, PresetGenerator::mGrain },
                                                    { &spacePanel, PresetGenerator::mSpace } };
    for (auto [panel, module] : plates)
    {
        panel->onPlateClick = [this, panel = panel, module = module] { openModulePresets (*panel, module); };
        panel->setTooltip ("Click the nameplate for this module's presets.");
    }

    // MODULE 06
    macros = std::make_unique<MacroPanel> (p);
    macroPanel.addAndMakeVisible (*macros);

    proc.presets.addChangeListener (this);
    setSize (W, H);

    collectAnimated (*this);
    lastTick = Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

MainView::~MainView()
{
    stopTimer();
    proc.presets.removeChangeListener (this);
}

void MainView::collectAnimated (Component& c)
{
    if (auto* a = dynamic_cast<Animated*> (&c))
        animated.push_back (a);
    for (auto* child : c.getChildren())
        collectAnimated (*child);
}

void MainView::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes();
    const float dt = (float) jlimit (0.001, 0.1, (now - lastTick) * 0.001);
    lastTick = now;
    for (auto* a : animated)
        a->animate (dt);
}

void MainView::openGeneratorPanel()
{
    if (calloutGuard.shouldIgnoreClick (ownerGenerator))
        return;   // the click that closed it - don't open it again
    auto panel = std::make_unique<GeneratorPanel> (proc, [safe = SafePointer<MainView> (this)]
    {
        if (safe != nullptr) safe->grid->startSweep();
    });
    panel->onClosed = calloutGuard.closedCallback();
    calloutGuard.opened (ownerGenerator);
    CallOutBox::launchAsynchronously (std::move (panel), generatorMenuButton.getBounds(), this);
}

void MainView::openModulePresets (ModulePanel& panel, int module)
{
    if (calloutGuard.shouldIgnoreClick (module))
        return;
    auto content = std::make_unique<ModulePresetPanel> (proc, module);
    content->onClosed = calloutGuard.closedCallback();
    calloutGuard.opened (module);
    const auto plate = panel.getBounds().withHeight (ModulePanel::plateHeight + 8);
    CallOutBox::launchAsynchronously (std::move (content), plate, this);
}

void MainView::changeListenerCallback (ChangeBroadcaster*)
{
    presetBox.setText (proc.presets.getCurrentName(), dontSendNotification);
}

void MainView::updateScaleKeys()
{
    const int s = proc.uiScalePercent.load();
    const int scales[] = { 100, 150, 200 };
    for (int i = 0; i < 3; ++i)
        scaleKeys[i].setToggleState (scales[i] == s, dontSendNotification);
}

void MainView::savePreset()
{
    auto* w = new AlertWindow ("SAVE PRESET", "Name:", MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.presets.getCurrentName().upToFirstOccurrenceOf (" *", false, false));
    w->addButton ("SAVE", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("CANCEL", 0, KeyPress (KeyPress::escapeKey));
    w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int result)
    {
        if (result == 1)
        {
            const auto name = w->getTextEditorContents ("name");
            if (! proc.presets.saveUser (name))
                AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "BETONFX",
                                                  "Could not save the preset in:\n" + proc.presets.userFolder().getFullPathName());
            presetBox.rebuild();
        }
    }), true);
}

void MainView::deletePreset()
{
    const auto name = proc.presets.getCurrentName();
    const auto file = proc.presets.userFolder().getChildFile (File::createLegalFileName (name) + PresetManager::fileExtension);
    if (! file.existsAsFile())
    {
        AlertWindow::showMessageBoxAsync (MessageBoxIconType::InfoIcon, "BETONFX", "Only user presets can be deleted.");
        return;
    }
    AlertWindow::showOkCancelBox (MessageBoxIconType::QuestionIcon, "DELETE PRESET",
                                  "Delete this preset?\n" + name, "DELETE", "CANCEL", this,
                                  ModalCallbackFunction::create ([this, file] (int result)
                                  {
                                      if (result == 1 && proc.presets.deleteUser (file))
                                      {
                                          proc.presets.setCurrentName ("Init");
                                          presetBox.rebuild();
                                      }
                                  }));
}

//==============================================================================
void MainView::resized()
{
    // ---- header
    presetBox.setBounds (356, 42, 420, 32);
    prevButton.setBounds (356, 82, 32, 28);
    nextButton.setBounds (390, 82, 32, 28);
    generateButton.setBounds (428, 80, 132, 32);
    generatorMenuButton.setBounds (562, 82, 30, 28);
    saveButton.setBounds (600, 82, 82, 28);
    deleteButton.setBounds (686, 82, 90, 28);
    for (int i = 0; i < 3; ++i)
        scaleKeys[i].setBounds (668 + i * 36, 14, 34, 22);
    vuIn.setBounds (786, 14, 152, 116);
    vuOut.setBounds (946, 14, 152, 116);
    dryWet.setBounds (1104, 16, 80, 112);
    outGain.setBounds (1184, 16, 80, 112);
    powerLamp.setBounds (262, 20, 36, 34);
    signalLamp.setBounds (300, 20, 36, 34);

    // ---- panels
    slicerPanel.setBounds (16, 142, 270, 164);
    pitchPanel.setBounds (16, 316, 270, 164);
    matrixPanel.setBounds (296, 142, 968, 338);
    timePanel.setBounds (16, 490, 280, 294);
    grainPanel.setBounds (306, 490, 370, 294);
    spacePanel.setBounds (686, 490, 370, 294);
    macroPanel.setBounds (1066, 490, 198, 294);

    {   // MODULE 01
        auto r = slicerPanel.getContentArea();
        auto right = r.removeFromRight (86);
        xfade->setBounds (right.withTrimmedTop (2));
        auto top = r.removeFromTop (r.getHeight() / 2);
        barsKeys->setBounds (top.reduced (0, 1));
        stepsKeys->setBounds (r.reduced (0, 1));
    }
    {   // MODULE 02
        auto r = pitchPanel.getContentArea();
        modeSwitch->setBounds (r.removeFromRight (86));
        r.removeFromRight (8);
        auto top = r.removeFromTop (r.getHeight() / 2);
        keyBox->setBounds (top.reduced (0, 1).withWidth (90));
        scaleBox->setBounds (r.reduced (0, 1));
    }
    {   // MATRIX
        grid->setBounds (matrixPanel.getContentArea().withTrimmedTop (4).withTrimmedRight (4));
        randomButton.setBounds (matrixPanel.getWidth() - 302, 10, 170, 38);
        rndAmount->setBounds (matrixPanel.getWidth() - 124, 2, 80, 58);
    }
    {   // MODULE 03: tape window, controls, tape stop
        auto r = timePanel.getContentArea();
        deck->setBounds (r.removeFromTop (74));
        r.removeFromTop (4);
        auto row = r.removeFromTop (98);
        const int w = row.getWidth() / 4;
        halfSwitch->setBounds (row.removeFromLeft (w));
        lockSwitch->setBounds (row.removeFromLeft (w));
        stretch->setBounds (row.removeFromLeft (w));
        stopDur->setBounds (row);
        tapeButton->setBounds (r.reduced (2, 3));
    }
    {   // MODULE 04
        auto r = grainPanel.getContentArea();
        auto row1 = r.removeFromTop (r.getHeight() / 2);
        const int w = row1.getWidth() / 4;
        grnSize->setBounds (row1.removeFromLeft (w));
        grnDensity->setBounds (row1.removeFromLeft (w));
        grnPosJit->setBounds (row1.removeFromLeft (w));
        grnMix->setBounds (row1);
        grnPitJit->setBounds (r.removeFromLeft (w));
        grnSpread->setBounds (r.removeFromLeft (w));
        grnQuant->setBounds (r.removeFromLeft (w));
    }
    {   // MODULE 05
        auto r = spacePanel.getContentArea();
        auto row1 = r.removeFromTop (r.getHeight() / 2);
        spacePanel.clearCaptions();
        spacePanel.addCaption (row1.removeFromTop (12), "REVERB");
        spacePanel.addCaption (r.removeFromTop (12), "DELAY");
        const int w = 70;
        revSize->setBounds (row1.removeFromLeft (w));
        revDecay->setBounds (row1.removeFromLeft (w));
        revDamp->setBounds (row1.removeFromLeft (w));
        revMix->setBounds (row1.removeFromLeft (w));
        revFreeze->setBounds (row1);
        dlyTime->setBounds (r.removeFromLeft (w));
        dlyFb->setBounds (r.removeFromLeft (w));
        dlyMix->setBounds (r.removeFromLeft (w));
        r.removeFromLeft (w);
        dlyPP->setBounds (r);
    }
    macros->setBounds (macroPanel.getContentArea());
}

void MainView::paint (Graphics& g)
{
    auto* lf = BetonLookAndFeel::of (*this);
    if (lf == nullptr) { g.fillAll (Colours::grey); return; }

    Textures::drawRegion (g, lf->wallImage(), getLocalBounds().toFloat(), getLocalBounds().toFloat());

    // daylight from the top left, darker corners
    {
        ColourGradient light (Colours::white.withAlpha (0.10f), 120.0f, 0.0f, Colours::white.withAlpha (0.0f), 900.0f, 600.0f, true);
        g.setGradientFill (light);
        g.fillRect (getLocalBounds());
        ColourGradient vignette (Colours::transparentBlack, (float) W * 0.45f, (float) H * 0.4f,
                                 Colours::black.withAlpha (0.28f), (float) W * 1.05f, (float) H * 1.1f, true);
        g.setGradientFill (vignette);
        g.fillRect (getLocalBounds());
    }

    // ---- logo block (variants: black plate + red band, red plate, painted on concrete, ochre plate)
    {
        const int variant = lf->getStyle (BetonLookAndFeel::stLogo);
        auto logo = Rectangle<float> (16.0f, 14.0f, 326.0f, 116.0f);
        Colour plateTop, plateBottom, logoText, bandColour, bandText;
        bool plate = true;
        switch (variant)
        {
            default:
            case 0: plateTop = Colour (0xff22211f); plateBottom = Colour (0xff0f0e0d); logoText = colours::paint; bandColour = colours::signalRed; bandText = colours::paint; break;
            case 1: plateTop = colours::signalRed.brighter (0.15f); plateBottom = colours::signalRed.darker (0.45f); logoText = colours::paint; bandColour = Colour (0xff141414); bandText = colours::paint; break;
            case 2: plate = false; logoText = colours::black.withAlpha (0.9f); bandColour = colours::ochre; bandText = colours::black; break;
            case 3: plateTop = colours::ochreLight; plateBottom = colours::ochre.darker (0.35f); logoText = Colour (0xff141414); bandColour = Colour (0xff141414); bandText = colours::ochreLight; break;
        }
        if (plate)
        {
            DropShadow (Colours::black.withAlpha (0.55f), 8, { 2, 4 }).drawForRectangle (g, logo.toNearestInt());
            ColourGradient lg (plateTop, logo.getX(), logo.getY(), plateBottom, logo.getX(), logo.getBottom(), false);
            g.setGradientFill (lg);
            g.fillRect (logo);
            g.setFillType (FillType (lf->textures().grime(), AffineTransform::scale (0.8f)));
            g.setOpacity (0.16f);
            g.fillRect (logo);
            g.setOpacity (1.0f);
            g.setColour (Colours::white.withAlpha (0.08f));
            g.fillRect (logo.getX(), logo.getY(), logo.getWidth(), 1.0f);
        }
        lf->drawStencilText (g, "BETONFX", Rectangle<float> (logo.getX() + 14.0f, logo.getY() + 30.0f, logo.getWidth() - 28.0f, 52.0f), 58.0f,
                             logoText, Justification::centredLeft, false, plate ? 0.3f : 0.45f, true);
        auto band = logo.removeFromBottom (32.0f).reduced (8.0f, 5.0f);
        g.setColour (bandColour);
        g.fillRect (band);
        g.setColour (Colours::white.withAlpha (0.12f));
        g.fillRect (band.getX(), band.getY(), band.getWidth(), 1.0f);
        g.setFont (lf->grotesk (11.0f));
        g.setColour (bandText);
        g.drawFittedText ("MELODY TRANSFORMER", band.reduced (8.0f, 0.0f).toNearestInt(), Justification::centredLeft, 1, 0.7f);
        g.setFont (lf->stencilFont (11.0f));
        g.drawText ("SERIES 1", band.reduced (8.0f, 0.0f).toNearestInt(), Justification::centredRight);
        if (plate)
            for (auto pt : { Point<float> (logo.getX() + 7.0f, logo.getY() + 7.0f), Point<float> (logo.getRight() - 7.0f, logo.getY() + 7.0f) })
                lf->drawRivet (g, pt, 2.4f);
    }

    // ---- painted labels on the wall
    lf->drawStencilText (g, "PRESET", { 356.0f, 14.0f, 140.0f, 24.0f }, 17.0f, colours::black.withAlpha (0.88f),
                         Justification::bottomLeft, true, 0.35f);
    g.setFont (lf->grotesk (9.5f));
    g.setColour (colours::black.withAlpha (0.6f));
    g.drawText ("UI SIZE", Rectangle<int> (600, 14, 62, 22), Justification::centredRight);

    // ochre / black hazard stripe along the bottom edge
    auto stripe = Rectangle<float> (16.0f, (float) H - 10.0f, (float) W - 32.0f, 5.0f);
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (stripe.toNearestInt());
        g.setColour (colours::ochre);
        g.fillRect (stripe);
        g.setColour (colours::black.withAlpha (0.85f));
        for (float x = stripe.getX() - 10.0f; x < stripe.getRight(); x += 16.0f)
        {
            Path p;
            p.addQuadrilateral (x, stripe.getBottom(), x + 8.0f, stripe.getBottom(), x + 13.0f, stripe.getY(), x + 5.0f, stripe.getY());
            g.fillPath (p);
        }
        g.setFillType (FillType (lf->textures().grime(), AffineTransform()));
        g.setOpacity (0.45f);
        g.fillRect (stripe);
    }
}
} // namespace gui

//==============================================================================
BetonEditor::BetonEditor (BetonProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    for (int e = 0; e < gui::BetonLookAndFeel::numStyleElements; ++e)
        lnf.setStyle (e, proc.uiStyle[(size_t) e].load());
    setLookAndFeel (&lnf);
    view = std::make_unique<gui::MainView> (p, [this] (int s) { setUiScale (s); });
    addAndMakeVisible (*view);
    setResizable (false, false);
    setUiScale (proc.uiScalePercent.load());
}

BetonEditor::~BetonEditor()
{
    view.reset();
    setLookAndFeel (nullptr);
}

void BetonEditor::setUiScale (int percent)
{
    percent = percent >= 175 ? 200 : (percent >= 125 ? 150 : 100);
    proc.uiScalePercent.store (percent);
    const float s = (float) percent / 100.0f;
    view->setTransform (juce::AffineTransform::scale (s));
    view->updateScaleKeys();
    setSize (juce::roundToInt (gui::Textures::baseWidth * s), juce::roundToInt (gui::Textures::baseHeight * s));
}

void BetonEditor::resized()
{
    view->setBounds (0, 0, gui::Textures::baseWidth, gui::Textures::baseHeight);
}
} // namespace beton
