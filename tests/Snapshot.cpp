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
        proc->uiScalePercent = 100;
        proc->selectFactoryPreset (22);
        proc->setParamValue (beton::pid::revMix, 25.0f);

        std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
        auto* editor = dynamic_cast<beton::BetonEditor*> (ed.get());
        editor->setVisible (true);

        const int notes[] = { 69, 72, 76, 74, 72, 71, 69, 67, 69, 76, 74, 72, 71, 72, 74, 76 };
        const int eighth = (int) (sr / 4.0);
        double phase = 0.0, lp = 0.0;
        int64_t sample = 0;
        juce::AudioBuffer<float> buf (2, 1600);
        juce::MidiBuffer midi;
        const int frames = 30 * 9;

        for (int f = 0; f < frames; ++f)
        {
            if (f == 75)  editor->randomizeAnimated();                       // 2.5 s: RANDOMIZE
            if (f == 150) proc->selectFactoryPreset (42);                    // 5.0 s: preset change (Steel Stutter)
            if (f == 165) proc->setParamValue (beton::pid::macro1, 0.8f);    // macro sweep
            if (f == 210) proc->setParamValue (beton::pid::timStop, 1.0f);   // 7.0 s: tape stop
            if (f == 250) proc->setParamValue (beton::pid::timStop, 0.0f);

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

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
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
            be->advanceAnimations (0.6f);
        editor->setVisible (true);
        auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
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
