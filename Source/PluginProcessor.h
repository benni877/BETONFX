#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "Macros.h"
#include "Presets.h"
#include "PresetGenerator.h"
#include "dsp/LoopEngine.h"
#include "dsp/PitchShifter.h"
#include "dsp/PitchDetector.h"
#include "dsp/Granular.h"
#include "dsp/Space.h"

namespace beton
{
class BetonProcessor : public juce::AudioProcessor,
                       private juce::Timer
{
public:
    BetonProcessor();
    ~BetonProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "BETONFX"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return params[(size_t) pid::masterBypass]; }

    //==============================================================================
    juce::RangedAudioParameter* param (int index) const noexcept { return params[(size_t) index]; }
    void setParamValue (int index, float realValue);   // message thread, with host notification
    void selectFactoryPreset (int index);               // always loads (GUI)

    /** Rolls new slices / reverses / repeats / pitches (message thread). */
    void randomize();

    juce::AudioProcessorValueTreeState apvts;
    MacroManager macros;
    PresetManager presets;
    PresetGenerator generator;

    // ---- values for the GUI (written by the audio thread)
    std::atomic<float> inputLevel[2]  { 0.0f, 0.0f };   // RMS, linear
    std::atomic<float> outputLevel[2] { 0.0f, 0.0f };
    std::atomic<int>   activeSteps { 16 };

    // ---- oscilloscope: the last scopeSize samples of input and output (mono), written lock-free by the audio thread
    static constexpr int scopeSize = 4096;
    std::array<std::atomic<float>, scopeSize> scopeIn {}, scopeOut {};
    std::atomic<int> scopeWrite { 0 };
    /** Sample relative to the newest one (offset <= 0). */
    float scopeSample (bool input, int offset) const noexcept
    {
        const int pos = scopeWrite.load (std::memory_order_relaxed) + offset - 1;
        const int i = ((pos % scopeSize) + scopeSize) % scopeSize;
        return (input ? scopeIn : scopeOut)[(size_t) i].load (std::memory_order_relaxed);
    }
    int getCurrentStep() const noexcept { return engine.displayStep.load (std::memory_order_relaxed); }
    float getHeadSpeed() const noexcept { return engine.displaySpeed.load (std::memory_order_relaxed); }

    // ---- editor settings (stored in the plugin state)
    std::atomic<int> uiScalePercent { 100 };
    static constexpr int numUiStyles = 10;                // design elements, see gui::BetonLookAndFeel::StyleElement
    std::array<std::atomic<int>, numUiStyles> uiStyle {};  // chosen variant (0..3) per element

    /** Default look: concrete B, knobs B, toggles C (rocker), keys D, lamps A, plates B, counters A, VU A, logo A, lettering A. */
    static constexpr int defaultUiStyle[numUiStyles] = { 1, 1, 2, 3, 0, 1, 0, 0, 0, 0 };

private:
    void timerCallback() override;
    void updateSnapshot() noexcept;
    void processChunk (float* L, float* R, int n, double ppq, double bpm, double beatsPerBar) noexcept;
    float stepSemitones (int step, float soundingNote, double speed) const noexcept;
    void scheduleSemis (int64_t time, float semis) noexcept;
    float detectSource (const dsp::LoopEngine::StepEvent& e) noexcept;

    std::array<juce::RangedAudioParameter*, (size_t) pid::numParams> params {};
    ParamSnapshot snap;
    std::array<float, (size_t) pid::numParams> normScratch {};

    dsp::LoopEngine engine;
    dsp::LoopEngine::Settings engineSettings;
    std::array<dsp::LoopEngine::StepEvent, dsp::LoopEngine::maxEvents> events {};
    dsp::PitchShifter shifter;
    dsp::PitchDetector detector;
    dsp::Granular granular;
    dsp::SyncDelay delay;
    dsp::FdnReverb reverb;

    dsp::StereoRing dryRing;
    int64_t dryT = 0;
    int latency = 0;

    static constexpr int chunkSize = 128;
    std::vector<float> scratchL, scratchR, dryL, dryR, detectBuf;

    dsp::Smooth wetSmooth, gainSmooth;
    double sampleRate = 44100.0;
    double internalPpq = 0.0;

    // current step bookkeeping for re-evaluating the pitch when settings change
    dsp::LoopEngine::StepEvent lastEvent {};
    bool  haveLastEvent = false;
    float lastDetected = -1.0f;
    float lastScheduledSemis = 0.0f;
    int64_t lastScheduledTime = 0;
    dsp::PitchDetector tracker;            // fast pitch tracker (KEY mode)
    std::vector<float> trackBuf;
    std::vector<float> trackRing;          // mono copy of the slicer output for pitch tracking
    int64_t trackMask = 0;
    int trackHop = 1024, samplesSinceTrack = 0, unvoicedSamples = 0;
    float pendingNote = -1.0f;
    std::vector<float> noteHistory;        // sounding note per block, for the granular module
    int noteMask = 0;
    static constexpr int noteBlock = 128;
    int64_t pendingStart = 0;

    bool lastRndTrigger = false;
    bool transportStopped = false;   // host reports a stopped transport: pass-through
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BetonProcessor)
};
} // namespace beton
