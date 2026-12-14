// Renders the BETONFX editor into PNG files (used to check the GUI without a DAW).
#include "PluginProcessor.h"
#include "gui/PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    outDir.createDirectory();

    auto proc = std::make_unique<beton::BetonProcessor>();
    proc->setPlayConfigDetails (2, 2, 48000.0, 512);
    proc->prepareToPlay (48000.0, 512);
    if (argc > 2)
        proc->setCurrentProgram (juce::String (argv[2]).getIntValue());

    // simulate some activity for the meters / lamps
    proc->inputLevel[0] = proc->inputLevel[1] = 0.09f;
    proc->outputLevel[0] = proc->outputLevel[1] = 0.12f;

    for (int scale : { 100, 150, 200 })
    {
        proc->uiScalePercent = scale;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        std::unique_ptr<juce::AudioProcessorEditor> editor (proc->createEditor());
        std::printf ("editor created in %.0f ms\n", juce::Time::getMillisecondCounterHiRes() - t0);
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
        lf.drawStencilText (g, juce::String::fromUTF8 ("МАТРИЦА / ВРЕМЯ / ROBOT 08"), { 10.0f, 10.0f, 880.0f, 90.0f }, 70.0f,
                            juce::Colours::black, juce::Justification::centredLeft, true, 0.3f);
        lf.drawStencilText (g, juce::String::fromUTF8 ("ВЫСОТА БЕТОН"), { 10.0f, 110.0f, 880.0f, 80.0f }, 60.0f,
                            beton::gui::colours::signalRed, juce::Justification::centredLeft, true, 0.3f);
        juce::PNGImageFormat png;
        auto file = outDir.getChildFile ("stencil.png");
        file.deleteFile();
        juce::FileOutputStream out (file);
        png.writeImageToStream (img, out);
    }
    return 0;
}
