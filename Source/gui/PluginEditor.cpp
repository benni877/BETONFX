#include "PluginEditor.h"

namespace beton
{
namespace gui
{
using namespace juce;

namespace
{
    String U (const char* utf8) { return String::fromUTF8 (utf8); }
    constexpr int W = Textures::baseWidth, H = Textures::baseHeight;
}

//==============================================================================
LabeledBox::LabeledBox (const String& c, const String& l, std::unique_ptr<Component> ch)
    : cyr (c), lat (l), child (std::move (ch))
{
    addAndMakeVisible (*child);
}

void LabeledBox::resized() { child->setBounds (getLocalBounds().withTrimmedTop (22)); }

void LabeledBox::paint (Graphics& g)
{
    if (auto* lf = BetonLookAndFeel::of (*this))
    {
        auto top = getLocalBounds().toFloat().removeFromTop (21.0f);
        lf->drawStencilText (g, cyr, top.removeFromLeft (top.getWidth() * 0.55f), 11.0f,
                             colours::black.withAlpha (0.9f), Justification::bottomLeft, true, 0.3f);
        g.setFont (lf->grotesk (9.0f));
        g.setColour (colours::black.withAlpha (0.6f));
        g.drawText (lat, top.toNearestInt(), Justification::bottomRight);
    }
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
        {
            proc.selectFactoryPreset (id - 1);
        }
        else if (juce::isPositiveAndBelow (id - 1000, userFiles.size()))
        {
            proc.presets.loadUser (userFiles[id - 1000]);
        }
        setText (proc.presets.getCurrentName(), dontSendNotification);
    };
}

void PresetBox::rebuild()
{
    clear (dontSendNotification);
    addSectionHeading (U ("ЗАВОД / FACTORY"));
    for (int i = 0; i < proc.presets.numFactory(); ++i)
        addItem (proc.presets.factoryName (i), i + 1);
    userFiles = proc.presets.userPresets();
    if (! userFiles.isEmpty())
    {
        addSeparator();
        addSectionHeading (U ("ПОЛЬЗОВАТЕЛЬ / USER"));
        for (int i = 0; i < userFiles.size(); ++i)
            addItem (userFiles[i].getFileNameWithoutExtension(), 1000 + i);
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
    Array<int> ids;
    for (int i = 0; i < getNumItems(); ++i)
        ids.add (getItemId (i));
    if (ids.isEmpty()) return;

    int cur = -1;
    const auto name = proc.presets.getCurrentName().upToFirstOccurrenceOf (" *", false, false);
    for (int i = 0; i < ids.size(); ++i)
        if (getItemText (i) == name) { cur = i; break; }
    const int next = cur < 0 ? 0 : (cur + delta + ids.size()) % ids.size();
    setSelectedId (ids[next], sendNotificationSync);
}

//==============================================================================
MainView::MainView (BetonProcessor& p, std::function<void (int)> scaleFn)
    : proc (p), setScale (std::move (scaleFn)),
      presetBox (p),
      vuIn (p.inputLevel, U ("ВХОД"), "INPUT"),
      vuOut (p.outputLevel, U ("ВЫХОД"), "OUTPUT"),
      dryWet (p, pid::dryWet, U ("СМЕСЬ"), "DRY / WET"),
      outGain (p, pid::outGain, U ("УРОВЕНЬ"), "OUTPUT"),
      slicerPanel (U ("МОДУЛЬ 01  ·  MODULE 01"), U ("НАРЕЗКА / SLICER")),
      pitchPanel  (U ("МОДУЛЬ 02  ·  MODULE 02"), U ("ВЫСОТА / PITCH")),
      matrixPanel (U ("МОДУЛЬ 01-02  ·  ПОШАГОВАЯ МАТРИЦА"), U ("МАТРИЦА / STEP MATRIX")),
      timePanel   (U ("МОДУЛЬ 03  ·  MODULE 03"), U ("ВРЕМЯ / TIME")),
      grainPanel  (U ("МОДУЛЬ 04  ·  MODULE 04"), U ("ЗЕРНО / GRAIN")),
      spacePanel  (U ("МОДУЛЬ 05  ·  MODULE 05"), U ("ПРОСТРАНСТВО / SPACE")),
      macroPanel  (U ("МОДУЛЬ 06"), U ("МАКРО / MACRO"))
{
    setComponentID ("main");
    setOpaque (true);

    // ---- header
    addAndMakeVisible (presetBox);
    for (auto* b : { &prevButton, &nextButton, &saveButton, &deleteButton })
        addAndMakeVisible (*b);
    saveButton.setButtonText (U ("СОХР. / SAVE"));
    deleteButton.setButtonText (U ("УДАЛ. / DEL"));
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

    addAndMakeVisible (vuIn);
    addAndMakeVisible (vuOut);
    addAndMakeVisible (dryWet);
    addAndMakeVisible (outGain);

    // ---- panels
    for (auto* panel : { &slicerPanel, &pitchPanel, &matrixPanel, &timePanel, &grainPanel, &spacePanel, &macroPanel })
        addAndMakeVisible (*panel);

    const String onLabel;   // the module switches carry ВКЛ / ВЫКЛ on their plate
    slicerPanel.setBypassSwitch (std::make_unique<Switch> (p, pid::slcOn, onLabel));
    pitchPanel.setBypassSwitch (std::make_unique<Switch> (p, pid::pitOn, onLabel));
    timePanel.setBypassSwitch (std::make_unique<Switch> (p, pid::timOn, onLabel));
    grainPanel.setBypassSwitch (std::make_unique<Switch> (p, pid::grnOn, onLabel));
    spacePanel.setBypassSwitch (std::make_unique<Switch> (p, pid::spcOn, onLabel));

    // MODULE 01
    barsKeys = std::make_unique<ChoiceKeys> (p, pid::slcBars, StringArray { "1", "2", "4" }, U ("ТАКТЫ"), "BARS");
    stepsKeys = std::make_unique<ChoiceKeys> (p, pid::slcSteps, StringArray { "8", "16", "32" }, U ("ШАГИ"), "STEPS");
    xfade = std::make_unique<Knob> (p, pid::slcXfade, U ("ПЕРЕХОД"), "XFADE", true);
    for (Component* c : { (Component*) barsKeys.get(), (Component*) stepsKeys.get(), (Component*) xfade.get() })
        slicerPanel.addAndMakeVisible (c);

    // MODULE 02
    StringArray keyNames = choices::keys();
    StringArray scaleNames { U ("Мажор / Major"), U ("Минор / Minor"), U ("Дорийский / Dorian"), U ("Фригийский / Phrygian"),
                             U ("Гарм. минор / Harm. Minor"), U ("Пентатоника мажор / Penta Maj"),
                             U ("Пентатоника минор / Penta Min"), U ("Хроматика / Chromatic") };
    keyBox = std::make_unique<LabeledBox> (U ("ТОНИКА"), "KEY", std::make_unique<ParamCombo> (p, pid::pitKey, keyNames));
    scaleBox = std::make_unique<LabeledBox> (U ("ЛАД"), "SCALE", std::make_unique<ParamCombo> (p, pid::pitScale, scaleNames));
    modeSwitch = std::make_unique<Switch> (p, pid::pitMode, U ("ДЕТЕКТ / DETECT"), colours::ochreLight, U ("ДЕТ"), U ("ИНТ"));
    modeSwitch->setTooltip (U ("Вниз: интервал от тоники · Вверх: распознавание высоты\nDown: snap offsets as intervals · Up: detect source pitch and snap the result"));
    for (Component* c : { (Component*) keyBox.get(), (Component*) scaleBox.get(), (Component*) modeSwitch.get() })
        pitchPanel.addAndMakeVisible (c);

    // MATRIX
    grid = std::make_unique<StepGrid> (p);
    matrixPanel.addAndMakeVisible (*grid);
    randomButton.setButtonText (U ("СЛУЧАЙ / RANDOM"));
    randomButton.getProperties().set ("style", "red");
    randomButton.onClick = [this] { proc.randomize(); };
    randomButton.setTooltip (U ("Würfelt Slices, Reverse, Repeats und Tonhöhen – immer in der gewählten Tonart"));
    matrixPanel.addAndMakeVisible (randomButton);
    rndAmount = std::make_unique<Knob> (p, pid::rndAmount, U ("СИЛА"), "AMOUNT", true);
    matrixPanel.addAndMakeVisible (*rndAmount);

    // MODULE 03
    halfSwitch = std::make_unique<Switch> (p, pid::timHalf, U ("ПОЛТЕМПА / HALF"), colours::ochreLight);
    lockSwitch = std::make_unique<Switch> (p, pid::timLock, U ("ФИКС. ТОН / LOCK"), colours::ochreLight);
    stretch = std::make_unique<Knob> (p, pid::timStretch, U ("РАСТЯЖЕНИЕ"), "STRETCH");
    tapeButton = std::make_unique<MomentaryButton> (p, pid::timStop, U ("СТОП / TAPE STOP"));
    stopDur = std::make_unique<Knob> (p, pid::timStopDur, U ("ДЛИТЕЛЬН."), "STOP TIME");
    for (Component* c : { (Component*) halfSwitch.get(), (Component*) lockSwitch.get(), (Component*) stretch.get(),
                          (Component*) tapeButton.get(), (Component*) stopDur.get() })
        timePanel.addAndMakeVisible (c);

    // MODULE 04
    grnSize    = std::make_unique<Knob> (p, pid::grnSize, U ("РАЗМЕР"), "SIZE");
    grnDensity = std::make_unique<Knob> (p, pid::grnDensity, U ("ПЛОТНОСТЬ"), "DENSITY");
    grnPosJit  = std::make_unique<Knob> (p, pid::grnPosJit, U ("РАЗБРОС"), "POS JITTER");
    grnMix     = std::make_unique<Knob> (p, pid::grnMix, U ("СМЕСЬ"), "MIX");
    grnPitJit  = std::make_unique<Knob> (p, pid::grnPitJit, U ("ТОН"), "PITCH JITTER");
    grnSpread  = std::make_unique<Knob> (p, pid::grnSpread, U ("ШИРИНА"), "SPREAD");
    grnQuant   = std::make_unique<Switch> (p, pid::grnQuant, U ("ЛАД / QUANT"), colours::ochreLight);
    for (Component* c : { (Component*) grnSize.get(), (Component*) grnDensity.get(), (Component*) grnPosJit.get(),
                          (Component*) grnMix.get(), (Component*) grnPitJit.get(), (Component*) grnSpread.get(),
                          (Component*) grnQuant.get() })
        grainPanel.addAndMakeVisible (c);

    // MODULE 05
    revSize  = std::make_unique<Knob> (p, pid::revSize, U ("РАЗМЕР"), "SIZE");
    revDecay = std::make_unique<Knob> (p, pid::revDecay, U ("ЗАТУХАНИЕ"), "DECAY");
    revDamp  = std::make_unique<Knob> (p, pid::revDamp, U ("ДЕМПФ."), "DAMPING");
    revMix   = std::make_unique<Knob> (p, pid::revMix, U ("ХОЛЛ"), "REVERB MIX");
    revFreeze = std::make_unique<Switch> (p, pid::revFreeze, U ("ЗАМОРОЗКА"), colours::ochreLight);
    dlyTime  = std::make_unique<Knob> (p, pid::dlyTime, U ("ВРЕМЯ"), "TIME");
    dlyFb    = std::make_unique<Knob> (p, pid::dlyFb, U ("ОБР. СВЯЗЬ"), "FEEDBACK");
    dlyMix   = std::make_unique<Knob> (p, pid::dlyMix, U ("ЭХО"), "DELAY MIX");
    dlyPP    = std::make_unique<Switch> (p, pid::dlyPP, U ("ПИНГ-ПОНГ"), colours::ochreLight);
    for (Component* c : { (Component*) revSize.get(), (Component*) revDecay.get(), (Component*) revDamp.get(),
                          (Component*) revMix.get(), (Component*) revFreeze.get(), (Component*) dlyTime.get(),
                          (Component*) dlyFb.get(), (Component*) dlyMix.get(), (Component*) dlyPP.get() })
        spacePanel.addAndMakeVisible (c);

    // MODULE 06
    macros = std::make_unique<MacroPanel> (p);
    macroPanel.addAndMakeVisible (*macros);

    proc.presets.addChangeListener (this);
    setSize (W, H);
}

MainView::~MainView()
{
    proc.presets.removeChangeListener (this);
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
    auto* w = new AlertWindow (U ("СОХРАНИТЬ ПРЕСЕТ / SAVE PRESET"), U ("Имя / Name:"), MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.presets.getCurrentName().upToFirstOccurrenceOf (" *", false, false));
    w->addButton (U ("СОХРАНИТЬ / SAVE"), 1, KeyPress (KeyPress::returnKey));
    w->addButton (U ("ОТМЕНА / CANCEL"), 0, KeyPress (KeyPress::escapeKey));
    w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int result)
    {
        if (result == 1)
        {
            const auto name = w->getTextEditorContents ("name");
            if (! proc.presets.saveUser (name))
                AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "BETONFX",
                                                  U ("Speichern fehlgeschlagen / Save failed:\n") + proc.presets.userFolder().getFullPathName());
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
        AlertWindow::showMessageBoxAsync (MessageBoxIconType::InfoIcon, "BETONFX",
                                          U ("Nur Benutzer-Presets können gelöscht werden.\nOnly user presets can be deleted."));
        return;
    }
    AlertWindow::showOkCancelBox (MessageBoxIconType::QuestionIcon, U ("УДАЛИТЬ / DELETE"),
                                  U ("Preset löschen / Delete preset?\n") + name, U ("УДАЛИТЬ / DELETE"), U ("ОТМЕНА / CANCEL"), this,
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
    prevButton.setBounds (356, 82, 34, 28);
    nextButton.setBounds (394, 82, 34, 28);
    saveButton.setBounds (436, 82, 104, 28);
    deleteButton.setBounds (544, 82, 96, 28);
    for (int i = 0; i < 3; ++i)
        scaleKeys[i].setBounds (652 + i * 42, 82, 40, 28);
    vuIn.setBounds (786, 14, 152, 116);
    vuOut.setBounds (946, 14, 152, 116);
    dryWet.setBounds (1104, 16, 80, 112);
    outGain.setBounds (1184, 16, 80, 112);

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
        auto right = r.removeFromRight (86);
        modeSwitch->setBounds (right);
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
    {   // MODULE 03
        auto r = timePanel.getContentArea();
        auto row1 = r.removeFromTop (r.getHeight() / 2);
        halfSwitch->setBounds (row1.removeFromLeft (84));
        lockSwitch->setBounds (row1.removeFromLeft (84));
        stretch->setBounds (row1);
        auto row2 = r;
        stopDur->setBounds (row2.removeFromRight (88));
        tapeButton->setBounds (row2.withSizeKeepingCentre (row2.getWidth() - 12, 46).translated (0, -10));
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
        spacePanel.addCaption (row1.removeFromTop (12), U ("РЕВЕРБЕРАЦИЯ / REVERB"));
        spacePanel.addCaption (r.removeFromTop (12), U ("ЗАДЕРЖКА / DELAY"));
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

    Textures::drawRegion (g, lf->textures().wall(), getLocalBounds().toFloat(), getLocalBounds().toFloat());

    // ---- logo block: black painted field with stencil lettering
    auto logo = Rectangle<float> (16.0f, 14.0f, 326.0f, 116.0f);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRect (logo.translated (2.0f, 3.0f));
    g.setColour (Colour (0xff171615));
    g.fillRect (logo);
    g.setFillType (FillType (lf->textures().grime(), AffineTransform::scale (0.8f)));
    g.setOpacity (0.18f);
    g.fillRect (logo);
    g.setOpacity (1.0f);
    lf->drawStencilText (g, "BETONFX", logo.withTrimmedBottom (38.0f).reduced (14.0f, 4.0f), 60.0f,
                         colours::paint, Justification::centredLeft, false, 0.3f, true);
    auto band = logo.removeFromBottom (34.0f).reduced (8.0f, 6.0f);
    g.setColour (colours::signalRed);
    g.fillRect (band);
    g.setFont (lf->grotesk (11.0f));
    g.setColour (colours::paint);
    g.drawFittedText (U ("ПРЕОБРАЗОВАТЕЛЬ МЕЛОДИЙ  ·  MELODY TRANSFORMER"), band.reduced (6.0f, 0.0f).toNearestInt(), Justification::centredLeft, 1, 0.7f);
    g.setColour (colours::ochreLight);
    g.setFont (lf->stencilFont (11.0f));
    g.drawText ("SERIES 1", Rectangle<float> (logo.getRight() - 84.0f, logo.getY() + 8.0f, 70.0f, 14.0f).toNearestInt(), Justification::centredRight);

    // ---- painted labels on the wall
    lf->drawStencilText (g, U ("ПРЕСЕТ"), { 356.0f, 16.0f, 120.0f, 22.0f }, 15.0f, colours::black.withAlpha (0.88f),
                         Justification::bottomLeft, true, 0.35f);
    g.setFont (lf->grotesk (10.0f));
    g.setColour (colours::black.withAlpha (0.65f));
    g.drawText ("PRESET", Rectangle<int> (436, 20, 80, 18), Justification::bottomLeft);
    g.drawText (U ("МАСШТАБ / SIZE"), Rectangle<int> (652, 112, 124, 14), Justification::centredLeft);

    // red hazard stripe along the bottom edge (industrial marking)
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
    }

}
} // namespace gui

//==============================================================================
BetonEditor::BetonEditor (BetonProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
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
