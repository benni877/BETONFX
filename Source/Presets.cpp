#include "Presets.h"
#include "PluginProcessor.h"
#include <tuple>

namespace beton
{
namespace
{
    /** A factory preset: values in "real" units for the parameters that differ from the defaults. */
    struct Factory
    {
        juce::String name;
        std::vector<std::pair<int, float>> values;
        std::vector<std::tuple<int, int, int, float>> macros;   // macro, slot, target, depth

        Factory& set (int index, float v) { values.emplace_back (index, v); return *this; }
        Factory& step (int s, int field, float v) { return set (pid::step (s, field), v); }
        Factory& slices (std::initializer_list<int> l) { int s = 0; for (int v : l) step (s++, pid::fSlice, (float) v); return *this; }
        Factory& pitches (std::initializer_list<int> l) { int s = 0; for (int v : l) step (s++, pid::fPitch, (float) v); return *this; }
        Factory& reps (std::initializer_list<int> l)    { int s = 0; for (int v : l) step (s++, pid::fRep, (float) v); return *this; }
        Factory& revs (std::initializer_list<int> l)    { int s = 0; for (int v : l) step (s++, pid::fRev, (float) v); return *this; }
        Factory& mutes (std::initializer_list<int> l)   { int s = 0; for (int v : l) step (s++, pid::fMute, (float) v); return *this; }
        Factory& macro (int m, int slot, int target, float depth) { macros.emplace_back (m, slot, target, depth); return *this; }
    };

    // choice indices
    constexpr float bars1 = 0, bars2 = 1, bars4 = 2;
    constexpr float steps8 = 0, steps16 = 1, steps32 = 2;
    constexpr int rep2 = 1, rep4 = 2;
    enum Key { C = 0, D = 2, E = 4, F = 5, G = 7, A = 9 };
    enum ScaleIdx { Major = 0, Minor, Dorian, Phrygian, HarmMinor, PentaMajor, PentaMinor };
    enum Dly { d32 = 0, d16T, d16, d16D, d8T, d8, d8D, d4T, d4, d4D, d2, d2D, d1 };

    /** Default macro layout used by every factory preset unless it sets its own. */
    void defaultMacros (Factory& f)
    {
        f.macro (0, 0, pid::grnMix, 0.6f).macro (0, 1, pid::revMix, 0.45f)      // ATMOSPHERE
         .macro (1, 0, pid::timStretch, 0.5f)                                   // STRETCH
         .macro (2, 0, pid::dlyMix, 0.5f).macro (2, 1, pid::dlyFb, 0.35f)       // ECHO
         .macro (3, 0, pid::grnPitJit, 0.6f).macro (3, 1, pid::grnPosJit, 0.5f); // CHAOS
    }

    const std::vector<Factory>& factoryPresets()
    {
        static const std::vector<Factory> presets = []
        {
            std::vector<Factory> v;

            { Factory f; f.name = juce::String::fromUTF8 ("Init / ИСХОДНЫЙ"); defaultMacros (f); v.push_back (f); }

            { Factory f; f.name = juce::String::fromUTF8 ("Slab Shuffle / ПЛИТА");
              f.set (pid::pitKey, A).set (pid::pitScale, Minor)
               .slices ({ 1, 3, 2, 4, 9, 11, 6, 8, 5, 7, 10, 12, 13, 2, 15, 14 })
               .pitches ({ 0, 0, 3, 0, 7, 0, -2, 0, 0, 5, 0, 3, 12, 0, 7, 0 })
               .revs ({ 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0 })
               .set (pid::revMix, 12.0f);
              defaultMacros (f); v.push_back (f); }

            { Factory f; f.name = juce::String::fromUTF8 ("Crane Ratchet / КРАН");
              f.reps ({ 0, 0, 0, rep2, 0, 0, 0, rep2, 0, 0, rep2, 0, 0, rep2, 0, rep4 })
               .slices ({ 1, 2, 3, 3, 5, 6, 7, 7, 9, 10, 11, 12, 13, 13, 15, 16 })
               .pitches ({ 0, 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 0, 0, 0, 12, 12 })
               .set (pid::dlyMix, 18.0f).set (pid::dlyTime, d16).set (pid::dlyFb, 30.0f);
              defaultMacros (f); v.push_back (f); }

            { Factory f; f.name = juce::String::fromUTF8 ("Stairway / ЛЕСТНИЦА");
              f.set (pid::slcSteps, steps8).set (pid::pitKey, C).set (pid::pitScale, Major)
               .slices ({ 1, 1, 2, 2, 3, 3, 4, 4 })
               .pitches ({ 0, 2, 4, 5, 7, 9, 11, 12 })
               .set (pid::revMix, 22.0f).set (pid::revSize, 60.0f);
              defaultMacros (f); v.push_back (f); }

            { Factory f; f.name = juce::String::fromUTF8 ("Half Factory / ПОЛТЕМПА");
              f.set (pid::timHalf, 1.0f).set (pid::timLock, 0.0f)
               .set (pid::revMix, 30.0f).set (pid::revSize, 70.0f).set (pid::revDecay, 4.0f)
               .set (pid::grnMix, 15.0f).set (pid::grnSize, 140.0f);
              defaultMacros (f); v.push_back (f); }

            { Factory f; f.name = juce::String::fromUTF8 ("Tape Stop Bar / ОСТАНОВКА");
              f.set (pid::slcSteps, steps8)
               .revs ({ 0, 0, 0, 0, 1, 1, 0, 0 })
               .step (7, pid::fStop, 1.0f)
               .set (pid::timStopDur, 380.0f);
              defaultMacros (f); v.push_back (f); }

            { Factory f; f.name = juce::String::fromUTF8 ("Grain Concrete / ЗЕРНОБЕТОН");
              f.set (pid::grnMix, 60.0f).set (pid::grnSize, 120.0f).set (pid::grnDensity, 30.0f)
               .set (pid::grnPitJit, 7.0f).set (pid::grnQuant, 1.0f).set (pid::grnSpread, 90.0f)
               .set (pid::grnPosJit, 45.0f).set (pid::revMix, 25.0f)
               .set (pid::pitScale, PentaMinor);
              defaultMacros (f); v.push_back (f); }

            { Factory f; f.name = juce::String::fromUTF8 ("Launch Pad / КОСМОДРОМ");
              f.set (pid::timHalf, 1.0f).set (pid::timLock, 1.0f)
               .set (pid::revSize, 95.0f).set (pid::revDecay, 12.0f).set (pid::revMix, 45.0f).set (pid::revDamp, 25.0f)
               .set (pid::dlyTime, d4D).set (pid::dlyPP, 1.0f).set (pid::dlyFb, 55.0f).set (pid::dlyMix, 30.0f)
               .set (pid::grnMix, 25.0f).set (pid::grnPitJit, 12.0f).set (pid::grnSize, 220.0f)
               .set (pid::pitScale, Major);
              defaultMacros (f); v.push_back (f); }

            { Factory f; f.name = juce::String::fromUTF8 ("Signal Minor / СИГНАЛ");
              f.set (pid::pitKey, A).set (pid::pitScale, Minor).set (pid::pitMode, 1.0f)
               .slices ({ 1, 5, 2, 6, 3, 7, 4, 8, 9, 13, 10, 14, 11, 15, 12, 16 })
               .pitches ({ 0, -5, 3, 0, 7, 0, -2, 5, 0, 3, 7, 10, 12, 7, 3, 0 })
               .set (pid::dlyMix, 15.0f).set (pid::dlyTime, d8D);
              defaultMacros (f); v.push_back (f); }

            { Factory f; f.name = juce::String::fromUTF8 ("Metro Echo / МЕТРО");
              f.revs ({ 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 1 })
               .set (pid::dlyTime, d8D).set (pid::dlyPP, 1.0f).set (pid::dlyFb, 60.0f).set (pid::dlyMix, 35.0f)
               .set (pid::revMix, 15.0f);
              defaultMacros (f); v.push_back (f); }

            { Factory f; f.name = juce::String::fromUTF8 ("Steel Stutter / СТАЛЕПРОКАТ");
              f.set (pid::slcSteps, steps32).set (pid::slcBars, bars2).set (pid::slcXfade, 1.0f);
              for (int s = 0; s < 32; ++s)
              {
                  if (s % 8 == 6) f.step (s, pid::fRep, rep4);
                  if (s % 4 == 3) f.step (s, pid::fRep, rep2);
                  if (s % 16 == 13) f.step (s, pid::fMute, 1.0f);
                  if (s % 8 == 7) f.step (s, pid::fSlice, (float) (s - 6));
              }
              defaultMacros (f); v.push_back (f); }

            { Factory f; f.name = juce::String::fromUTF8 ("Dorian Drift / ДРЕЙФ");
              f.set (pid::pitKey, D).set (pid::pitScale, Dorian).set (pid::pitMode, 1.0f)
               .set (pid::timStretch, 1.5f).set (pid::timLock, 1.0f)
               .pitches ({ 0, 0, 2, 0, 5, 0, 3, 0, 7, 0, 5, 0, 10, 0, 7, 0 })
               .set (pid::revMix, 28.0f).set (pid::revDecay, 5.0f).set (pid::grnMix, 12.0f);
              defaultMacros (f); v.push_back (f); }

            { Factory f; f.name = juce::String::fromUTF8 ("Panel Reverse / ПАНЕЛЬ");
              f.set (pid::slcBars, bars2).set (pid::slcSteps, steps8)
               .revs ({ 1, 1, 1, 1, 1, 1, 1, 1 })
               .slices ({ 8, 7, 6, 5, 4, 3, 2, 1 })
               .pitches ({ 0, 0, -12, 0, 0, 0, -12, 0 })
               .set (pid::revMix, 20.0f);
              defaultMacros (f); v.push_back (f); }

            { Factory f; f.name = juce::String::fromUTF8 ("Phrygian Yard / ДВОР");
              f.set (pid::pitKey, E).set (pid::pitScale, Phrygian).set (pid::slcBars, bars4)
               .slices ({ 1, 2, 9, 10, 5, 6, 13, 14, 3, 4, 11, 12, 7, 8, 15, 16 })
               .pitches ({ 0, 1, 0, -2, 0, 1, 3, 0, 0, 1, 0, -2, 5, 3, 1, 0 })
               .reps ({ 0, 0, 0, 0, 0, 0, 0, rep2, 0, 0, 0, 0, 0, 0, rep2, rep4 })
               .set (pid::grnMix, 10.0f).set (pid::dlyMix, 12.0f).set (pid::dlyTime, d16D);
              defaultMacros (f); v.push_back (f); }

            return v;
        }();
        return presets;
    }
}

PresetManager::PresetManager (BetonProcessor& p) : proc (p) {}

int PresetManager::numFactory() const noexcept { return (int) factoryPresets().size(); }

juce::String PresetManager::factoryName (int index) const
{
    const auto& f = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) f.size()) ? f[(size_t) index].name : juce::String();
}

void PresetManager::loadFactory (int index)
{
    const auto& all = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) all.size()))
        return;
    const auto& f = all[(size_t) index];

    std::array<float, (size_t) pid::numParams> values {};
    for (int i = 0; i < pid::numParams; ++i)
    {
        auto* p = proc.param (i);
        values[(size_t) i] = p->convertFrom0to1 (p->getDefaultValue());
    }
    for (const auto& [i, val] : f.values)
        values[(size_t) i] = val;

    for (int i = 0; i < pid::numParams; ++i)
    {
        if (i == pid::masterBypass || i == pid::rndTrigger)
            continue;
        auto* p = proc.param (i);
        const float norm = p->convertTo0to1 (values[(size_t) i]);
        if (std::abs (p->getValue() - norm) > 1.0e-6f)
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (norm);
            p->endChangeGesture();
        }
    }

    proc.macros.clearAll();
    for (const auto& [m, s, target, depth] : f.macros)
        proc.macros.setSlot (m, s, target, depth);

    setCurrentName (f.name);
}

//==============================================================================
juce::File PresetManager::userFolder() const
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("BETONFX").getChildFile ("Presets");
}

juce::Array<juce::File> PresetManager::userPresets() const
{
    auto files = userFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
    files.sort();
    return files;
}

juce::ValueTree PresetManager::capture() const
{
    juce::ValueTree preset ("BETONFX_PRESET");
    for (int i = 0; i < pid::numParams; ++i)
    {
        if (i == pid::masterBypass || i == pid::rndTrigger)
            continue;
        auto* p = proc.param (i);
        juce::ValueTree v ("PARAM");
        v.setProperty ("id", pid::id (i), nullptr);
        v.setProperty ("value", p->convertFrom0to1 (p->getValue()), nullptr);
        preset.appendChild (v, nullptr);
    }
    preset.appendChild (proc.macros.toValueTree(), nullptr);
    return preset;
}

void PresetManager::apply (const juce::ValueTree& preset)
{
    std::array<float, (size_t) pid::numParams> values {};
    for (int i = 0; i < pid::numParams; ++i)
    {
        auto* p = proc.param (i);
        values[(size_t) i] = p->convertFrom0to1 (p->getDefaultValue());
    }
    for (const auto& child : preset)
        if (child.hasType ("PARAM"))
        {
            const int i = pid::indexOf (child.getProperty ("id").toString());
            if (i >= 0)
                values[(size_t) i] = (float) child.getProperty ("value");
        }

    for (int i = 0; i < pid::numParams; ++i)
    {
        if (i == pid::masterBypass || i == pid::rndTrigger)
            continue;
        auto* p = proc.param (i);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (values[(size_t) i]));
        p->endChangeGesture();
    }
    proc.macros.fromValueTree (preset.getChildWithName (MacroManager::treeType));
}

bool PresetManager::saveUser (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty())
        return false;
    auto folder = userFolder();
    if (! folder.createDirectory())
        return false;

    auto tree = capture();
    tree.setProperty ("name", rawName.trim(), nullptr);
    auto xml = tree.createXml();
    if (xml == nullptr || ! xml->writeTo (folder.getChildFile (name + fileExtension)))
        return false;
    setCurrentName (rawName.trim());
    return true;
}

bool PresetManager::loadUser (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName ("BETONFX_PRESET"))
        return false;
    auto tree = juce::ValueTree::fromXml (*xml);
    apply (tree);
    setCurrentName (tree.getProperty ("name", file.getFileNameWithoutExtension()).toString());
    return true;
}

bool PresetManager::deleteUser (const juce::File& file)
{
    return file.existsAsFile() && file.getParentDirectory() == userFolder() && file.deleteFile();
}
} // namespace beton
