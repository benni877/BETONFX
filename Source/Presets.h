#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"

namespace beton
{
class BetonProcessor;

/** Factory presets (compiled in) + user presets (XML files in the user's documents folder). */
class PresetManager : public juce::ChangeBroadcaster
{
public:
    explicit PresetManager (BetonProcessor& p);

    static constexpr int presetsPerCategory = 20;

    int numFactory() const noexcept;                         // "Init" + 6 categories x 20
    juce::String factoryName (int index) const;
    juce::String factoryCategory (int index) const;          // empty for "Init"
    juce::String factoryProgramName (int index) const;       // "Category - Name" (host program list)
    static juce::StringArray categories();
    void loadFactory (int index);
    void applyDefaultMacros();   // ATMOSPHERE / STRETCH / ECHO / CHAOS

    juce::File userFolder() const;
    juce::Array<juce::File> userPresets() const;
    bool saveUser (const juce::String& name);
    bool loadUser (const juce::File& file);
    bool deleteUser (const juce::File& file);

    juce::String getCurrentName() const { return currentName; }
    void setCurrentName (const juce::String& n) { currentName = n; sendChangeMessage(); }

    static constexpr const char* fileExtension = ".betonfx";

private:
    juce::ValueTree capture() const;
    void apply (const juce::ValueTree& preset);

    BetonProcessor& proc;
    juce::String currentName { "Init" };
};
} // namespace beton
