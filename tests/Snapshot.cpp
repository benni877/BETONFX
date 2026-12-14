// Renders the BETONFX editor into PNG files (used to check the GUI without a DAW).
#include "PluginProcessor.h"
#include "gui/PluginEditor.h"

namespace
{
    struct Head : juce::AudioPlayHead
    {
        double ppq = 0.0;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo i;
            i.setBpm (120.0); i.setPpqPosition (ppq); i.setIsPlaying (true);
            i.setTimeSignature (TimeSignature { 4, 4 });
            return i;
        }
    };

    /** Renders an animation: audio runs through the plugin while the editor is captured at 30 fps. */
    int renderAnimation (const juce::File& dir)
    {
        dir.createDirectory();
        const double sr = 48000.0;
        auto proc = std::make_unique<beton::BetonProcessor>();
        Head head;
        proc->setPlayConfigDetails (2, 2, sr, 1600);
        proc->setPlayHead (&head);
        proc->prepareToPlay (sr, 1600);
        proc->uiScalePercent = 150;
        proc->selectFactoryPreset (22);
        proc->setParamValue (beton::pid::revMix, 25.0f);
        proc->setParamValue (beton::pid::grnMix, 35.0f);
        proc->setParamValue (beton::pid::dlyMix, 30.0f);
        proc->setParamValue (beton::pid::dlyPP, 1.0f);

        std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
        auto* editor = dynamic_cast<beton::BetonEditor*> (ed.get());
        editor->setVisible (true);

        const int notes[] = { 69, 72, 76, 74, 72, 71, 69, 67, 69, 76, 74, 72, 71, 72, 74, 76 };
        const int eighth = (int) (sr / 4.0);
        double phase = 0.0, lp = 0.0;
        int64_t sample = 0;
        juce::AudioBuffer<float> buf (2, 1600);
        juce::MidiBuffer midi;
        const int frames = 30 * 14;

        for (int f = 0; f < frames; ++f)
        {
            if (f == 75)  editor->randomizeAnimated();                       // 2.5 s: RANDOMIZE
            if (f == 150) proc->selectFactoryPreset (42);                    // 5.0 s: preset change (Steel Stutter)
            if (f == 165) proc->setParamValue (beton::pid::macro1, 0.8f);    // macro sweep
            if (f == 210) proc->setParamValue (beton::pid::timStop, 1.0f);   // 7.0 s: tape stop
            if (f == 250) proc->setParamValue (beton::pid::timStop, 0.0f);
            if (f == 270) { proc->generator.generate(); editor->showMonitorTab (2); }   // 9.0 s: GENERATE, recipe
            if (f == 315) editor->showMonitorTab (1);                                   // 10.5 s: scope
            if (f == 360) editor->showMonitorTab (3);                                   // 12.0 s: presets
            if (f == 400) editor->showMonitorTab (0);

            for (int i = 0; i < 1600; ++i, ++sample)
            {
                const int n = (int) ((sample / eighth) % 16);
                const int pos = (int) (sample % eighth);
                phase += 440.0 * std::pow (2.0, (notes[n] - 69) / 12.0) / sr;
                phase -= std::floor (phase);
                const double env = std::min (1.0, pos / 200.0) * std::exp (-pos / (sr * 0.35)) * std::min (1.0, (eighth - pos) / 300.0);
                lp += ((2.0 * phase - 1.0) - lp) * 0.18;
                buf.setSample (0, i, (float) (lp * env * 0.4));
                buf.setSample (1, i, (float) (lp * env * 0.4));
            }
            proc->processBlock (buf, midi);
            head.ppq += 1600.0 / (sr * 0.5);

            editor->advanceAnimations (1.0f / 30.0f);
            auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
            juce::PNGImageFormat png;
            auto file = dir.getChildFile ("frame_" + juce::String (f).paddedLeft ('0', 4) + ".png");
            file.deleteFile();
            juce::FileOutputStream out (file);
            png.writeImageToStream (img, out);
        }
        std::printf ("wrote %d frames to %s\n", frames, dir.getFullPathName().toRawUTF8());
        return 0;
    }
}

/** Renders every design element in all its variants (crops at 150 %). */
int renderVariants (const juce::File& dir)
{
    using LF = beton::gui::BetonLookAndFeel;
    dir.createDirectory();

    // region of the window (100 % coordinates) that shows each element best
    const juce::Rectangle<int> crops[LF::numStyleElements] = {
        { 0, 0, 1280, 800 },        // concrete: whole window
        { 306, 490, 370, 294 },     // knobs: GRAIN module
        { 16, 490, 280, 294 },      // toggles: TIME module
        { 296, 142, 520, 338 },     // step keys: matrix (left part)
        { 296, 142, 520, 338 },     // lamps: matrix (left part)
        { 16, 142, 270, 338 },      // nameplates: SLICER + PITCH
        { 296, 142, 520, 338 },     // counters: matrix (left part)
        { 786, 14, 312, 116 },      // VU meters
        { 16, 14, 330, 116 },       // logo
        { 306, 490, 750, 294 },     // lettering: GRAIN + SPACE
    };

    for (int e = 0; e < LF::numStyleElements; ++e)
        for (int v = 0; v < LF::numVariants; ++v)
        {
            auto proc = std::make_unique<beton::BetonProcessor>();
            proc->setPlayConfigDetails (2, 2, 48000.0, 512);
            proc->prepareToPlay (48000.0, 512);
            proc->selectFactoryPreset (22);
            for (int st : { 1, 4, 9 })  proc->setParamValue (beton::pid::step (st, beton::pid::fRev), 1.0f);
            for (int st : { 2, 6 })     proc->setParamValue (beton::pid::step (st, beton::pid::fRep), 1.0f);
            proc->setParamValue (beton::pid::step (5, beton::pid::fMute), 1.0f);
            proc->setParamValue (beton::pid::step (7, beton::pid::fStop), 1.0f);
            proc->setParamValue (beton::pid::grnMix, 35.0f);
            proc->setParamValue (beton::pid::revMix, 25.0f);
            proc->setParamValue (beton::pid::timHalf, 1.0f);
            proc->inputLevel[0] = proc->inputLevel[1] = 0.09f;
            proc->outputLevel[0] = proc->outputLevel[1] = 0.12f;
            proc->uiScalePercent = 150;
            proc->uiStyle[(size_t) e] = v;

            std::unique_ptr<juce::AudioProcessorEditor> editor (proc->createEditor());
            editor->setVisible (true);
            if (auto* be = dynamic_cast<beton::BetonEditor*> (editor.get()))
                be->advanceAnimations (0.8f);
            const auto crop = (crops[e].toFloat() * 1.5f).toNearestInt();
            auto img = editor->createComponentSnapshot (crop, true, 1.0f);
            juce::PNGImageFormat png;
            auto file = dir.getChildFile ("e" + juce::String (e) + "_v" + juce::String (v) + ".png");
            file.deleteFile();
            juce::FileOutputStream out (file);
            png.writeImageToStream (img, out);
            std::printf ("%d|%d|%s|%s|%s\n", e, v, LF::elementName (e), LF::variantName (e, v), file.getFullPathName().toRawUTF8());
        }
    return 0;
}

/** Renders the editor after a few generated presets, plus the generator panel. */
int renderGenerator (const juce::File& dir)
{
    dir.createDirectory();
    auto proc = std::make_unique<beton::BetonProcessor>();
    proc->setPlayConfigDetails (2, 2, 48000.0, 512);
    proc->prepareToPlay (48000.0, 512);
    proc->uiScalePercent = 150;
    proc->generator.settings.character = beton::PresetGenerator::cRhythm;
    proc->generator.settings.wildness = 0.6f;
    proc->generator.settings.locks[beton::PresetGenerator::mSpace] = true;
    for (int i = 0; i < 3; ++i) proc->generator.generate();

    std::unique_ptr<juce::AudioProcessorEditor> editor (proc->createEditor());
    editor->setVisible (true);
    if (auto* be = dynamic_cast<beton::BetonEditor*> (editor.get()))
        be->advanceAnimations (0.8f);
    juce::PNGImageFormat png;
    auto write = [&] (const juce::Image& img, const juce::String& name)
    {
        auto file = dir.getChildFile (name);
        file.deleteFile();
        juce::FileOutputStream out (file);
        png.writeImageToStream (img, out);
        std::printf ("wrote %s\n", file.getFullPathName().toRawUTF8());
    };
    write (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f), "generator_editor.png");

    // the module preset panel opened from the SPACE nameplate, in place
    if (auto* mainView = editor->findChildWithID ("main"))
    {
        auto* content = new beton::gui::ModulePresetPanel (*proc, beton::PresetGenerator::mSpace);
        juce::CallOutBox box (*content, juce::Rectangle<int> (686, 490, 370, 54), mainView);
        if (auto* be = dynamic_cast<beton::BetonEditor*> (editor.get())) be->advanceAnimations (0.2f);
        write (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f), "module_presets_open.png");
        mainView->removeChildComponent (&box);
        delete content;
    }

    // the call-out panel on its dark background, at 150 %
    beton::gui::BetonLookAndFeel lf;
    for (int e = 0; e < beton::gui::BetonLookAndFeel::numStyleElements; ++e) lf.setStyle (e, proc->uiStyle[(size_t) e]);
    beton::gui::GeneratorPanel panel (*proc, nullptr);
    panel.setLookAndFeel (&lf);
    juce::Image img (juce::Image::RGB, (int) (panel.getWidth() * 1.5f), (int) (panel.getHeight() * 1.5f), true);
    {
        juce::Graphics g (img);
        g.addTransform (juce::AffineTransform::scale (1.5f));
        g.fillAll (juce::Colour (0xff2b2a27));
        panel.paintEntireComponent (g, true);
    }
    write (img, "generator_panel.png");
    {
        beton::gui::ModulePresetPanel mp (*proc, beton::PresetGenerator::mSpace);
        mp.setLookAndFeel (&lf);
        juce::Image im2 (juce::Image::RGB, (int) (mp.getWidth() * 1.5f), (int) (mp.getHeight() * 1.5f), true);
        {
            juce::Graphics g2 (im2);
            g2.addTransform (juce::AffineTransform::scale (1.5f));
            g2.fillAll (juce::Colour (0xff2b2a27));
            mp.paintEntireComponent (g2, true);
        }
        write (im2, "module_presets.png");
        mp.setLookAndFeel (nullptr);
    }
    panel.setLookAndFeel (nullptr);
    std::printf ("recipe: %s\n", proc->generator.getRecipeText().toRawUTF8());
    return 0;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 2 && juce::String (argv[1]) == "--generator")
        return renderGenerator (juce::File (juce::String (argv[2])));
    if (argc > 2 && juce::String (argv[1]) == "--variants")
        return renderVariants (juce::File (juce::String (argv[2])));
    if (argc > 2 && juce::String (argv[1]) == "--anim")
        return renderAnimation (juce::File (juce::String (argv[2])));
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    outDir.createDirectory();

    auto proc = std::make_unique<beton::BetonProcessor>();
    proc->setPlayConfigDetails (2, 2, 48000.0, 512);
    proc->prepareToPlay (48000.0, 512);
    if (argc > 2)
        proc->setCurrentProgram (juce::String (argv[2]).getIntValue());
    if (argc > 3)   // turn macro 1 up to show modulation markers
        proc->setParamValue (beton::pid::macro1, juce::String (argv[3]).getFloatValue());

    // play a short melody through the plugin so the screens, meters and reels have something to show
    {
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        double phase = 0.0;
        const double notes[] = { 220.0, 261.6, 329.6, 293.7, 246.9, 196.0 };
        for (int b = 0; b < 300; ++b)
        {
            const double f = notes[(b / 12) % 6];
            for (int i = 0; i < 512; ++i)
            {
                phase += f / 48000.0;
                const float v = 0.3f * (float) std::sin (phase * juce::MathConstants<double>::twoPi);
                buf.setSample (0, i, v); buf.setSample (1, i, v);
            }
            proc->processBlock (buf, midi);
        }
    }
    // simulate some activity for the meters / lamps
    proc->inputLevel[0] = proc->inputLevel[1] = 0.09f;
    proc->outputLevel[0] = proc->outputLevel[1] = 0.12f;

    for (int scale : { 100, 150, 200 })
    {
        proc->uiScalePercent = scale;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        std::unique_ptr<juce::AudioProcessorEditor> editor (proc->createEditor());
        std::printf ("editor created in %.0f ms\n", juce::Time::getMillisecondCounterHiRes() - t0);
        if (auto* be = dynamic_cast<beton::BetonEditor*> (editor.get()))
        {
            const auto t1 = juce::Time::getMillisecondCounterHiRes();
            be->advanceAnimations (1.0f);
            std::printf ("one frame of animation: %.1f ms\n", (juce::Time::getMillisecondCounterHiRes() - t1) / 30.0);
        }
        editor->setVisible (true);
        auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        if (scale == 200)
            if (auto* be = dynamic_cast<beton::BetonEditor*> (editor.get()))
                for (int t = 1; t < 4; ++t)
                {
                    be->showMonitorTab (t);
                    auto tabImg = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
                    auto tf = outDir.getChildFile ("tab_" + juce::String (t) + ".png");
                    tf.deleteFile();
                    juce::FileOutputStream tout (tf);
                    juce::PNGImageFormat ().writeImageToStream (tabImg, tout);
                    be->showMonitorTab (0);
                }
        auto file = outDir.getChildFile ("betonfx_" + juce::String (scale) + ".png");
        file.deleteFile();
        juce::FileOutputStream out (file);
        png.writeImageToStream (img, out);
        std::printf ("wrote %s (%dx%d)\n", file.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
    }
    // stencil lettering test sheet
    {
        beton::gui::BetonLookAndFeel lf;
        juce::Image img (juce::Image::RGB, 900, 200, true);
        juce::Graphics g (img);
        g.fillAll (juce::Colour (0xffa9a59c));
        lf.drawStencilText (g, juce::String ("PROBE / STOP / BOARD 08"), { 10.0f, 10.0f, 880.0f, 90.0f }, 70.0f,
                            juce::Colours::black, juce::Justification::centredLeft, true, 0.3f);
        lf.drawStencilText (g, juce::String ("DROP FORGE ROBOT"), { 10.0f, 110.0f, 880.0f, 80.0f }, 60.0f,
                            beton::gui::colours::signalRed, juce::Justification::centredLeft, true, 0.3f);
        juce::PNGImageFormat png;
        auto file = outDir.getChildFile ("stencil.png");
        file.deleteFile();
        juce::FileOutputStream out (file);
        png.writeImageToStream (img, out);
    }
    return 0;
}
