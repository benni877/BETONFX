#include "Textures.h"
#include "dsp/Common.h"

namespace beton::gui
{
namespace
{
    inline uint32_t hash (int x, int y, uint32_t seed) noexcept
    {
        uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u + seed * 2246822519u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return h ^ (h >> 16);
    }
    inline float rnd (int x, int y, uint32_t seed) noexcept { return (float) (hash (x, y, seed) & 0xffffff) / 16777215.0f; }

    float valueNoise (float x, float y, uint32_t seed) noexcept
    {
        const int xi = (int) std::floor (x), yi = (int) std::floor (y);
        float fx = x - (float) xi, fy = y - (float) yi;
        fx = fx * fx * (3.0f - 2.0f * fx);
        fy = fy * fy * (3.0f - 2.0f * fy);
        const float a = rnd (xi, yi, seed), b = rnd (xi + 1, yi, seed);
        const float c = rnd (xi, yi + 1, seed), d = rnd (xi + 1, yi + 1, seed);
        return juce::jmap (fy, juce::jmap (fx, a, b), juce::jmap (fx, c, d));
    }

    float fbm (float x, float y, int octaves, uint32_t seed) noexcept
    {
        float sum = 0.0f, amp = 0.5f, norm = 0.0f;
        for (int o = 0; o < octaves; ++o)
        {
            sum += amp * valueNoise (x, y, seed + (uint32_t) o * 101u);
            norm += amp;
            x *= 2.03f; y *= 2.03f; amp *= 0.5f;
        }
        return sum / norm;
    }

    struct ConcreteStyle
    {
        float base;          // overall brightness 0..1
        float boardHeight;   // formwork board height (base px)
        float panelWidth;    // formwork panel width (base px)
        uint32_t seed;
        bool tieHoles;
    };

    juce::Image makeConcrete (int w, int h, float res, const ConcreteStyle& st)
    {
        juce::Image img (juce::Image::RGB, w, h, false);
        {
            juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
            const float boardH = st.boardHeight * res;
            const float inv = 1.0f / res;

            // Low-frequency structure (clouds, mottling, board grain) on a coarse grid,
            // bilinearly interpolated: ~10x faster than evaluating fBm per pixel.
            constexpr int cell = 4;
            const int gw = w / cell + 2, gh = h / cell + 2;
            std::vector<float> field ((size_t) (gw * gh));
            for (int gy = 0; gy < gh; ++gy)
                for (int gx = 0; gx < gw; ++gx)
                {
                    const float bx = (float) (gx * cell) * inv, by = (float) (gy * cell) * inv;
                    const float clouds = fbm (bx * 0.0065f, by * 0.0065f, 4, st.seed);
                    const float mottling = fbm (bx * 0.045f, by * 0.045f, 3, st.seed + 17u);
                    const float wood = fbm (bx * 0.004f, by * 0.32f, 2, st.seed + 53u);
                    field[(size_t) (gy * gw + gx)] = (clouds - 0.5f) * 0.16f + (mottling - 0.5f) * 0.07f + (wood - 0.5f) * 0.03f;
                }

            for (int y = 0; y < h; ++y)
            {
                const int board = (int) ((float) y / boardH);
                const float boardTone = (rnd (board, 7, st.seed) - 0.5f) * 0.035f;
                const int gy = y / cell;
                const float fy = (float) (y - gy * cell) / (float) cell;
                const float* row0 = field.data() + gy * gw;
                const float* row1 = row0 + gw;
                auto* line = bd.getLinePointer (y);
                for (int x = 0; x < w; ++x)
                {
                    const float bx = (float) x * inv;
                    const int panel = (int) (bx / st.panelWidth);
                    const float panelTone = (rnd (panel, board, st.seed + 3u) - 0.5f) * 0.02f;

                    const int gx = x / cell;
                    const float fx = (float) (x - gx * cell) / (float) cell;
                    const float a = row0[gx] + (row0[gx + 1] - row0[gx]) * fx;
                    const float b = row1[gx] + (row1[gx + 1] - row1[gx]) * fx;
                    const float lowFreq = a + (b - a) * fy;

                    const float grain = rnd (x, y, st.seed + 31u);   // sand grain
                    float v = st.base + boardTone + panelTone + lowFreq + (grain - 0.5f) * 0.055f;

                    // aggregate specks: sparse darker / lighter dots
                    const float speck = rnd (x / 2, y / 2, st.seed + 77u);
                    if (speck > 0.985f) v -= 0.08f * (speck - 0.985f) / 0.015f;
                    else if (speck < 0.006f) v += 0.05f;

                    v = juce::jlimit (0.0f, 1.0f, v);
                    const auto r = (uint8_t) juce::jlimit (0, 255, (int) (v * 255.0f + 2.0f));
                    const auto g = (uint8_t) juce::jlimit (0, 255, (int) (v * 255.0f * 0.985f));
                    const auto bl = (uint8_t) juce::jlimit (0, 255, (int) (v * 255.0f * 0.95f));
                    reinterpret_cast<juce::PixelRGB*> (line + x * bd.pixelStride)->setARGB (255, r, g, bl);
                }
            }
        }

        juce::Graphics g (img);
        g.addTransform (juce::AffineTransform::scale (res));
        dsp::Rng rng;
        rng.seed (st.seed * 7919u + 1u);
        const float bw = (float) w / res, bh = (float) h / res;

        // pour marks / water stains running down from board joints
        for (float y = st.boardHeight; y < bh; y += st.boardHeight)
        {
            for (int k = 0; k < (int) (bw / 70.0f); ++k)
            {
                if (rng.uni() > 0.55f) continue;
                const float x = rng.uni() * bw;
                const float len = 20.0f + rng.uni() * 90.0f;
                const float width = 2.0f + rng.uni() * 9.0f;
                juce::ColourGradient cg (juce::Colours::black.withAlpha (0.10f + rng.uni() * 0.08f), x, y,
                                         juce::Colours::transparentBlack, x, y + len, false);
                g.setGradientFill (cg);
                g.fillRect (x, y, width, len);
            }
        }

        // formwork joints (Schalungsfugen): dark line + light lip
        for (float y = st.boardHeight; y < bh; y += st.boardHeight)
        {
            g.setColour (juce::Colours::black.withAlpha (0.20f));
            g.fillRect (0.0f, y - 0.5f, bw, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.10f));
            g.fillRect (0.0f, y + 0.5f, bw, 1.0f);
        }
        for (float x = st.panelWidth; x < bw; x += st.panelWidth)
        {
            g.setColour (juce::Colours::black.withAlpha (0.26f));
            g.fillRect (x - 0.75f, 0.0f, 1.5f, bh);
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.fillRect (x + 0.75f, 0.0f, 1.0f, bh);
        }

        // tie holes (Ankerloecher), regular grid inside each panel
        if (st.tieHoles)
        {
            for (float x = st.panelWidth * 0.25f; x < bw; x += st.panelWidth * 0.5f)
                for (float y = st.boardHeight * 1.5f; y < bh; y += st.boardHeight * 3.0f)
                {
                    const float r = 5.5f;
                    g.setColour (juce::Colours::black.withAlpha (0.10f));
                    g.fillEllipse (x - r - 2.0f, y - r - 2.0f, (r + 2.0f) * 2.0f, (r + 2.0f) * 2.0f);
                    juce::ColourGradient cg (juce::Colour (0xff2a2826), x - r * 0.3f, y - r * 0.4f,
                                             juce::Colour (0xff6b6762), x + r, y + r, true);
                    g.setGradientFill (cg);
                    g.fillEllipse (x - r, y - r, r * 2.0f, r * 2.0f);
                    g.setColour (juce::Colours::white.withAlpha (0.15f));
                    g.drawEllipse (x - r, y - r + 0.6f, r * 2.0f, r * 2.0f, 0.8f);
                }
        }

        // bug holes (Lunker): small air pockets
        const int holes = (int) (bw * bh / 2600.0f);
        for (int i = 0; i < holes; ++i)
        {
            const float x = rng.uni() * bw, y = rng.uni() * bh;
            const float r = 0.5f + rng.uni() * rng.uni() * 2.6f;
            g.setColour (juce::Colour (0xff3b3835).withAlpha (0.55f + rng.uni() * 0.35f));
            g.fillEllipse (x - r, y - r * 0.8f, r * 2.0f, r * 1.6f);
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.drawEllipse (x - r, y - r * 0.8f + 0.5f, r * 2.0f, r * 1.6f, 0.5f);
        }

        // hairline cracks
        for (int i = 0; i < 5; ++i)
        {
            juce::Path crack;
            float x = rng.uni() * bw, y = rng.uni() * bh;
            crack.startNewSubPath (x, y);
            for (int s = 0; s < 14; ++s)
            {
                x += rng.bi() * 7.0f; y += 4.0f + rng.uni() * 6.0f;
                crack.lineTo (x, y);
            }
            g.setColour (juce::Colours::black.withAlpha (0.16f));
            g.strokePath (crack, juce::PathStrokeType (0.6f));
        }
        return img;
    }

    juce::Image makeGrime (int size, uint32_t seed)
    {
        juce::Image img (juce::Image::ARGB, size, size, true);
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x)
            {
                // tileable noise: wrap coordinates
                const float n = fbm ((float) x * 0.06f, (float) y * 0.06f, 3, seed);
                const float g = rnd (x, y, seed + 9u);
                float a = juce::jlimit (0.0f, 1.0f, (n - 0.52f) * 3.2f) * 0.55f + (g > 0.93f ? 0.5f : 0.0f);
                a = juce::jlimit (0.0f, 0.85f, a);
                const auto v = (uint8_t) (150 + (int) (g * 40.0f));
                bd.setPixelColour (x, y, juce::Colour (v, (uint8_t) (v - 3), (uint8_t) (v - 9), a));
            }
        return img;
    }
}

Textures::Textures()
{
    const int w = juce::roundToInt (baseWidth * resolution);
    const int h = juce::roundToInt (baseHeight * resolution);
    wallImage = makeConcrete (w, h, resolution, { 0.60f, 46.0f, 427.0f, 1234u, true });
    slabImage = makeConcrete (w, h, resolution, { 0.68f, 1000.0f, 2000.0f, 98765u, false });
    grimeImage = makeGrime (128, 4242u);
}

void Textures::drawRegion (juce::Graphics& g, const juce::Image& tex, juce::Rectangle<float> dest,
                           juce::Rectangle<float> areaInEditor, float opacity)
{
    const float sx = (float) tex.getWidth() / (float) baseWidth;
    const float sy = (float) tex.getHeight() / (float) baseHeight;
    const auto src = juce::Rectangle<float> (areaInEditor.getX() * sx, areaInEditor.getY() * sy,
                                             areaInEditor.getWidth() * sx, areaInEditor.getHeight() * sy)
                         .getIntersection (tex.getBounds().toFloat());
    if (src.isEmpty())
        return;
    juce::Graphics::ScopedSaveState save (g);
    juce::Path clip;
    clip.addRectangle (dest);
    g.reduceClipRegion (clip);
    g.setOpacity (opacity);
    const auto t = juce::AffineTransform::translation (-src.getX(), -src.getY())
                       .scaled (dest.getWidth() / src.getWidth(), dest.getHeight() / src.getHeight())
                       .translated (dest.getX(), dest.getY());
    g.drawImageTransformed (tex, t);
}
} // namespace beton::gui
