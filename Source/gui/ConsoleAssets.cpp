#include "ConsoleAssets.h"
#include "ConsoleLayout.h"
#include "BinaryData.h"

namespace beton::gui
{
using namespace juce;

namespace
{
    const char* findResource (const String& filename, int& size)
    {
        for (int i = 0; i < BetonData::namedResourceListSize; ++i)
            if (filename == BetonData::getNamedResourceOriginalFilename (BetonData::namedResourceList[i]))
                return BetonData::getNamedResource (BetonData::namedResourceList[i], size);
        size = 0;
        return nullptr;
    }

    Typeface::Ptr loadFont (const String& filename)
    {
        int size = 0;
        if (auto* data = findResource (filename, size))
            return Typeface::createSystemTypefaceFor (data, (size_t) size);
        return {};
    }
}

Image ConsoleAssets::load (const String& filename)
{
    int size = 0;
    if (auto* data = findResource (filename, size))
    {
        auto img = ImageCache::getFromMemory (data, size);
        if (img.isValid())
            return img.convertedToFormat (Image::ARGB);
    }
    jassertfalse;
    return Image (Image::ARGB, 4, 4, true);
}

ConsoleAssets::ConsoleAssets()
{
    bg = load ("bg.jpg");
    lit = load ("lit.jpg");
    knobBig = load ("knob_big.png");
    knobSmall = load ("knob_small.png");
    reelFull = load ("reel_full.png");
    reelEmpty = load ("reel_empty.png");
    vuFace[0] = load ("vuface_IN.png");
    vuFace[1] = load ("vuface_OUT.png");
    stepKeys[0] = load ("stepkeys_8.png");
    stepKeys[1] = load ("stepkeys_16.png");
    stepKeys[2] = load ("stepkeys_32.png");
    for (auto id : { "film", "radio", "deck", "grain", "echo" })
        windowBase[id] = load (String ("winbase_") + id + ".png");

    for (const auto& g : layout::glass)
    {
        Glass gl;
        gl.a = load (String ("glassA_") + g.id + ".png");
        gl.m = load (String ("glassM_") + g.id + ".png");
        gl.area = { roundToInt ((g.x) * layout::assetScale), roundToInt ((g.y) * layout::assetScale),
                    gl.a.getWidth(), gl.a.getHeight() };
        glass[g.id] = gl;
    }

    bold = loadFont ("Oswald-Bold.ttf");
    semiBold = loadFont ("Oswald-SemiBold.ttf");
    medium = loadFont ("Oswald-Medium.ttf");
    mono = loadFont ("VT323.ttf");
}

Font ConsoleAssets::font (Typeface::Ptr t, float px, float extraKerning)
{
    // The design renderer sizes fonts by em (PIL); JUCE's height includes ascent + descent.
    FontOptions opts = t != nullptr ? FontOptions (t) : FontOptions();
    return Font (opts.withPointHeight (px)).withExtraKerningFactor (extraKerning);
}
} // namespace beton::gui
