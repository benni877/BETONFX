#include "PluginProcessor.h"
#include "Randomizer.h"
#include "dsp/Scale.h"

#if ! BETONFX_GENERIC_EDITOR
 #include "gui/PluginEditor.h"
#endif

namespace beton
{
BetonProcessor::BetonProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BETONFX", createParameterLayout()),
      presets (*this),
      generator (*this)
{
    for (int i = 0; i < pid::numParams; ++i)
    {
        params[(size_t) i] = apvts.getParameter (pid::id (i));
        jassert (params[(size_t) i] != nullptr);
    }

    for (int i = 0; i < numUiStyles; ++i)
        uiStyle[(size_t) i].store (defaultUiStyle[i]);

    presets.loadFactory (0);
    startTimerHz (25);
}

BetonProcessor::~BetonProcessor()
{
    stopTimer();
}

//==============================================================================
bool BetonProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return in == out;
}

void BetonProcessor::prepareToPlay (double sr, int /*samplesPerBlock*/)
{
    sampleRate = sr;

    engine.prepare (sr);
    shifter.prepare (sr);
    detector.prepare (sr);
    granular.prepare (sr);
    delay.prepare (sr);
    reverb.prepare (sr);

    latency = shifter.getLatency();
    setLatencySamples (latency);

    dryRing.prepare (latency + chunkSize + 16);
    dryT = 0;

    scratchL.assign (chunkSize, 0.0f);
    scratchR.assign (chunkSize, 0.0f);
    dryL.assign (chunkSize, 0.0f);
    dryR.assign (chunkSize, 0.0f);
    detectBuf.assign ((size_t) detector.rawSamplesNeeded(), 0.0f);
    // fast tracker: ~29 ms window, lowest pitch ~75 Hz, a new measurement every 10 ms.
    // Window + hop stay below the shifter's 50 ms lookahead, so a new note is known before it sounds.
    tracker.prepare (sr, 384, 320);
    trackBuf.assign ((size_t) tracker.rawSamplesNeeded(), 0.0f);
    trackRing.assign ((size_t) dsp::nextPow2 (tracker.rawSamplesNeeded() + chunkSize * 2), 0.0f);
    trackMask = (int64_t) trackRing.size() - 1;
    trackHop = std::max (128, (int) std::lround (0.010 * sr));
    samplesSinceTrack = 0;
    unvoicedSamples = 0;
    lastScheduledTime = 0;
    lastDetected = -1.0f;
    noteHistory.assign ((size_t) dsp::nextPow2 ((int) (6.0 * sr / noteBlock)), -1.0f);
    noteMask = (int) noteHistory.size() - 1;

    updateSnapshot();
    wetSmooth.setTime (sr, 0.02);
    gainSmooth.setTime (sr, 0.02);
    wetSmooth.snap (snap.b (pid::masterBypass) ? 0.0f : snap.f (pid::dryWet) * 0.01f);
    gainSmooth.snap (snap.b (pid::masterBypass) ? 1.0f : juce::Decibels::decibelsToGain (snap.f (pid::outGain)));

    haveLastEvent = false;
    lastScheduledSemis = 0.0f;
    internalPpq = 0.0;
}

//==============================================================================
void BetonProcessor::updateSnapshot() noexcept
{
    for (int i = 0; i < pid::numParams; ++i)
        normScratch[(size_t) i] = params[(size_t) i]->getValue();

    const float macroValues[4] = { normScratch[pid::macro1], normScratch[pid::macro2],
                                   normScratch[pid::macro3], normScratch[pid::macro4] };
    macros.apply (normScratch.data(), macroValues);

    for (int i = 0; i < pid::numParams; ++i)
        snap.v[(size_t) i] = params[(size_t) i]->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, normScratch[(size_t) i]));
}

float BetonProcessor::stepSemitones (int step, float soundingNote, double speed) const noexcept
{
    // soundingNote: detected pitch of the material as it leaves the slicer/time stage
    // (fractional MIDI note, <= 0 if unknown). speed: read speed of the time module.
    if (transportStopped)
        return 0.0f;   // pass-through while the host is stopped
    const float speedSemis = speed > 0.0 ? (float) (12.0 * std::log2 (speed)) : 0.0f;   // pitch change of the time module
    const float lockSemis = (snap.b (pid::timOn) && snap.b (pid::timLock)) ? -speedSemis : 0.0f;
    if (snap.b (pid::pitOn))
    {
        const int offset = snap.n (pid::step (step, pid::fPitch));
        const int scale = snap.n (pid::pitScale);
        const int key = snap.n (pid::pitKey);

        if (snap.n (pid::pitMode) == 1 && soundingNote > 0.0f)
        {
            // KEY mode: the result always lands on a note of the key.
            // - the original's own intonation (cents, vibrato) is kept,
            // - any detuning by the time module (e.g. stretch 1.1x = -1.65 st) is removed,
            // - an in-key note with offset 0 passes untouched.
            const float original = soundingNote - speedSemis;
            const float cents = original - std::round (original);
            const int base = (int) std::lround (soundingNote + lockSemis - cents);
            const int target = dsp::Scale::snapNote ((float) (base + offset), key, scale);
            return (float) target + cents - soundingNote;
        }
        return (float) dsp::Scale::snapInterval (offset, scale) + lockSemis;
    }
    return lockSemis;
}

void BetonProcessor::scheduleSemis (int64_t time, float semis) noexcept
{
    time = std::max (time, lastScheduledTime);   // the shifter queue must stay in order
    lastScheduledTime = time;
    lastScheduledSemis = semis;
    shifter.schedule (time, semis);
}

float BetonProcessor::detectSource (const dsp::LoopEngine::StepEvent& e) noexcept
{
    const int needed = (int) detectBuf.size();
    const int64_t newest = engine.sampleIndex();
    auto start = (int64_t) std::floor (e.srcStart + std::min (e.srcExtent * 0.15, 0.03 * sampleRate));
    if (start + needed > newest)
        start = newest - needed;
    engine.readMono (start, needed, detectBuf.data());
    return detector.detect (detectBuf.data());
}

void BetonProcessor::processChunk (float* L, float* R, int n, double ppq, double bpm, double beatsPerBar) noexcept
{
    // ---- latency-compensated dry path
    for (int i = 0; i < n; ++i)
    {
        dryRing.write (dryT, L[i], R[i]);
        dryL[(size_t) i] = dryRing.rawL (dryT - latency);
        dryR[(size_t) i] = dryRing.rawR (dryT - latency);
        ++dryT;
    }

    // ---- MODULE 01 + 03: slicer & time
    dsp::LoopEngine::Clock clock { bpm, ppq, beatsPerBar };
    const int numEvents = engine.process (L, R, scratchL.data(), scratchR.data(), n, clock, engineSettings, events.data());

    // ---- MODULE 02: pitch per step, aligned with the step boundaries
    const bool detectMode = snap.b (pid::pitOn) && snap.n (pid::pitMode) == 1;
    for (int k = 0; k < numEvents; ++k)
    {
        const auto& e = events[(size_t) k];
        lastEvent = e;
        haveLastEvent = true;
        if (detectMode)
        {
            // analyse the source slice (recorded at original speed) and convert to the sounding pitch
            const float srcNote = detectSource (e);
            if (srcNote > 0.0f)
            {
                lastDetected = srcNote + (float) (12.0 * std::log2 (std::max (0.01, e.speed)));
                unvoicedSamples = 0;
            }
        }
        scheduleSemis (e.time, stepSemitones (e.step, detectMode ? lastDetected : -1.0f, e.speed));
    }

    // continuous pitch tracking of the material that is about to be shifted: the shifter
    // delays by 50 ms, so a note change inside a step is caught before it is heard
    {
        const int64_t end = engine.sampleIndex();
        for (int i = 0; i < n; ++i)
            trackRing[(size_t) ((end - n + i) & trackMask)] = 0.5f * (scratchL[(size_t) i] + scratchR[(size_t) i]);
        samplesSinceTrack += n;
        if (detectMode && haveLastEvent && samplesSinceTrack >= trackHop)
        {
            samplesSinceTrack = 0;
            const int needed = (int) trackBuf.size();
            const int64_t start = end - needed;
            for (int i = 0; i < needed; ++i)
                trackBuf[(size_t) i] = trackRing[(size_t) ((start + i) & trackMask)];
            const float note = tracker.detect (trackBuf.data());
            // windows that straddle two notes are less periodic: ignore them
            const bool confident = note > 0.0f && tracker.getLastAperiodicity() <= 0.1f;
            int64_t when = start;
            if (confident)
            {
                unvoicedSamples = 0;
                if (lastDetected > 0.0f && std::abs (note - lastDetected) < 0.4f)
                {
                    lastDetected = note;          // same note continues
                    pendingNote = -1.0f;
                }
                else if (pendingNote > 0.0f && std::abs (note - pendingNote) < 0.4f)
                {
                    lastDetected = note;          // new note confirmed by two measurements:
                    when = pendingStart;          // apply from the first one (still inside the lookahead)
                    pendingNote = -1.0f;
                }
                else
                {
                    pendingNote = note;           // candidate, wait for confirmation
                    pendingStart = start;
                }
            }
            else if (note <= 0.0f && (unvoicedSamples += trackHop) > (int) (0.25 * sampleRate))
            {
                lastDetected = -1.0f;   // no pitch for a while: fall back to interval snapping
                pendingNote = -1.0f;
            }
            const float sNow = stepSemitones (lastEvent.step, lastDetected, lastEvent.speed);
            if (std::abs (sNow - lastScheduledSemis) > 1.0e-3f)
                scheduleSemis (when, sNow);
            if (when < start && lastDetected > 0.0f && ! noteHistory.empty())
            {
                // a new note was confirmed late: it really started at 'when' - fix the history
                const float sounding = lastDetected + sNow;
                for (int64_t b = (when + latency) / noteBlock; b <= (end + latency) / noteBlock; ++b)
                    noteHistory[(size_t) (b & noteMask)] = sounding;
            }
        }
    }

    if (numEvents == 0 && haveLastEvent)
    {
        // a pitch setting changed in the middle of a step: apply it right away
        const float sNow = stepSemitones (lastEvent.step, detectMode ? lastDetected : -1.0f, lastEvent.speed);
        if (std::abs (sNow - lastScheduledSemis) > 1.0e-3f)
            scheduleSemis (engine.sampleIndex() - n, sNow);
    }
    shifter.process (scratchL.data(), scratchR.data(), n);

    // ---- MODULE 04: granular
    {
        dsp::Granular::Params gp;
        gp.sizeMs = snap.f (pid::grnSize);
        gp.density = snap.f (pid::grnDensity);
        gp.posJitter = snap.f (pid::grnPosJit) * 0.01f;
        gp.pitchJitter = snap.f (pid::grnPitJit);
        gp.spread = snap.f (pid::grnSpread) * 0.01f;
        gp.mix = snap.b (pid::grnOn) ? snap.f (pid::grnMix) * 0.01f : 0.0f;
        gp.quantize = snap.b (pid::grnQuant);
        gp.scale = snap.n (pid::pitScale);
        gp.key = snap.n (pid::pitKey);
        gp.spawn = ! transportStopped;
        gp.sourceNote = (detectMode && lastDetected > 0.0f) ? lastDetected + lastScheduledSemis : -1.0f;
        // note history: what sounds at time t was analysed 'latency' samples earlier
        {
            const int64_t soundsAt = engine.sampleIndex() + latency;
            noteHistory[(size_t) ((soundsAt / noteBlock) & noteMask)] = gp.sourceNote;
        }
        gp.noteHistory = detectMode ? noteHistory.data() : nullptr;
        gp.noteMask = noteMask;
        gp.noteBlock = noteBlock;
        gp.noteLead = latency;
        granular.process (scratchL.data(), scratchR.data(), n, gp);
    }

    // ---- MODULE 05: space (delay -> reverb)
    {
        const bool on = snap.b (pid::spcOn);
        dsp::SyncDelay::Params dp;
        dp.beats = choices::delayBeats (snap.n (pid::dlyTime));
        dp.bpm = bpm;
        dp.feedback = snap.f (pid::dlyFb) * 0.01f;
        dp.pingPong = snap.b (pid::dlyPP);
        dp.mix = on ? snap.f (pid::dlyMix) * 0.01f : 0.0f;
        delay.process (scratchL.data(), scratchR.data(), n, dp);

        dsp::FdnReverb::Params rp;
        rp.size = snap.f (pid::revSize) * 0.01f;
        rp.decay = snap.f (pid::revDecay);
        rp.damping = snap.f (pid::revDamp) * 0.01f;
        rp.freeze = snap.b (pid::revFreeze);
        rp.mix = on ? snap.f (pid::revMix) * 0.01f : 0.0f;
        reverb.process (scratchL.data(), scratchR.data(), n, rp);
    }

    // ---- dry / wet, output gain, bypass
    const bool bypass = snap.b (pid::masterBypass);
    wetSmooth.target = bypass ? 0.0f : snap.f (pid::dryWet) * 0.01f;
    gainSmooth.target = bypass ? 1.0f : juce::Decibels::decibelsToGain (snap.f (pid::outGain));
    for (int i = 0; i < n; ++i)
    {
        const float w = wetSmooth.next();
        const float g = gainSmooth.next();
        L[i] = dsp::sanitize ((dryL[(size_t) i] * (1.0f - w) + scratchL[(size_t) i] * w) * g);
        R[i] = dsp::sanitize ((dryR[(size_t) i] * (1.0f - w) + scratchR[(size_t) i] * w) * g);
    }
}

void BetonProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, n);
    if (n == 0 || buffer.getNumChannels() == 0 || scratchL.empty())
        return;

    updateSnapshot();

    // ---- host clock. When the host reports a stopped transport, BETONFX passes the
    // input straight through (slicer/time/pitch idle, no new grains) so nothing keeps
    // playing after pause; reverb and delay tails ring out. Hosts without transport
    // information get a free-running internal clock instead.
    double bpm = 120.0, beatsPerBar = 4.0, ppq = internalPpq;
    bool stopped = false;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) if (*b > 1.0) bpm = *b;
            if (auto ts = pos->getTimeSignature())
                if (ts->numerator > 0 && ts->denominator > 0)
                    beatsPerBar = ts->numerator * 4.0 / ts->denominator;
            if (pos->getIsPlaying())
            {
                if (auto q = pos->getPpqPosition())
                    ppq = *q;
            }
            else
            {
                stopped = true;
            }
        }
    }
    transportStopped = stopped;
    const double spb = 60.0 / bpm * sampleRate;
    internalPpq = ppq + n / spb;

    // ---- engine settings from the snapshot
    auto& es = engineSettings;
    es.slicerOn = snap.b (pid::slcOn) && ! stopped;
    es.timeOn = snap.b (pid::timOn) && ! stopped;
    es.bars = choices::barsValue (snap.n (pid::slcBars));
    es.steps = choices::stepsValue (snap.n (pid::slcSteps));
    es.xfadeMs = snap.f (pid::slcXfade);
    es.halfTime = snap.b (pid::timHalf);
    es.stretch = snap.f (pid::timStretch);
    es.tapeButton = snap.b (pid::timStop);
    es.tapeMs = snap.f (pid::timStopDur);
    for (int s = 0; s < pid::maxSteps; ++s)
    {
        auto& st = es.step[(size_t) s];
        st.slice = snap.n (pid::step (s, pid::fSlice));
        st.reverse = snap.b (pid::step (s, pid::fRev));
        st.repeat = choices::repeatValue (snap.n (pid::step (s, pid::fRep)));
        st.mute = snap.b (pid::step (s, pid::fMute));
        st.stop = snap.b (pid::step (s, pid::fStop));
    }
    activeSteps.store (es.steps, std::memory_order_relaxed);

    float* chL = buffer.getWritePointer (0);
    float* chR = numOut > 1 && buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    // ---- input meter
    {
        const float rl = buffer.getRMSLevel (0, 0, n);
        const float rr = chR != nullptr ? buffer.getRMSLevel (1, 0, n) : rl;
        inputLevel[0].store (rl); inputLevel[1].store (rr);
        int w = scopeWrite.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
            scopeIn[(size_t) ((w + i) % scopeSize)].store (chR != nullptr ? 0.5f * (chL[i] + chR[i]) : chL[i], std::memory_order_relaxed);
    }

    float monoR[chunkSize];
    for (int done = 0; done < n;)
    {
        const int m = std::min (chunkSize, n - done);
        float* l = chL + done;
        float* r = chR != nullptr ? chR + done : monoR;
        if (chR == nullptr)
            std::copy (l, l + m, monoR);

        processChunk (l, r, m, ppq + done / spb, bpm, beatsPerBar);

        if (chR == nullptr)
            for (int i = 0; i < m; ++i) l[i] = 0.5f * (l[i] + monoR[i]);
        done += m;
    }

    // ---- output meter
    {
        const float rl = buffer.getRMSLevel (0, 0, n);
        const float rr = chR != nullptr ? buffer.getRMSLevel (1, 0, n) : rl;
        outputLevel[0].store (rl); outputLevel[1].store (rr);
        const int w = scopeWrite.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
            scopeOut[(size_t) ((w + i) % scopeSize)].store (chR != nullptr ? 0.5f * (chL[i] + chR[i]) : chL[i], std::memory_order_relaxed);
        scopeWrite.store ((w + n) % scopeSize, std::memory_order_relaxed);
    }
}

//==============================================================================
void BetonProcessor::timerCallback()
{
    const bool trig = params[(size_t) pid::rndTrigger]->getValue() > 0.5f;
    if (trig && ! lastRndTrigger)
        randomize();
    lastRndTrigger = trig;
}

void BetonProcessor::setParamValue (int index, float realValue)
{
    auto* p = params[(size_t) index];
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (realValue));
    p->endChangeGesture();
}

void BetonProcessor::randomize()
{
    const auto seed = (uint64_t) juce::Time::getHighResolutionTicks() ^ (uint64_t) juce::Random::getSystemRandom().nextInt64();
    Randomizer::apply (*this, params[(size_t) pid::rndAmount]->convertFrom0to1 (params[(size_t) pid::rndAmount]->getValue()) * 0.01f, seed);
}

//==============================================================================
int BetonProcessor::getNumPrograms() { return presets.numFactory(); }
int BetonProcessor::getCurrentProgram() { return currentProgram; }
void BetonProcessor::setCurrentProgram (int index)
{
    // Hosts may re-send the current program after restoring a project:
    // only an actual change loads a factory preset (keeps the user's edits).
    if (index < 0 || index >= presets.numFactory() || index == currentProgram)
        return;
    selectFactoryPreset (index);
}

void BetonProcessor::selectFactoryPreset (int index)
{
    if (index < 0 || index >= presets.numFactory()) return;
    currentProgram = index;
    presets.loadFactory (index);
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}
const juce::String BetonProcessor::getProgramName (int index) { return presets.factoryProgramName (index); }

void BetonProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.removeChild (state.getChildWithName (MacroManager::treeType), nullptr);
    state.appendChild (macros.toValueTree(), nullptr);
    state.setProperty ("uiScale", uiScalePercent.load(), nullptr);
    {
        juce::StringArray st;
        for (auto& v : uiStyle) st.add (juce::String (v.load()));
        state.setProperty ("uiStyle", st.joinIntoString (","), nullptr);
    }
    state.setProperty ("presetName", presets.getCurrentName(), nullptr);
    state.setProperty ("program", currentProgram, nullptr);
    state.removeChild (state.getChildWithName ("GENERATOR"), nullptr);
    state.appendChild (generator.toValueTree(), nullptr);
    state.setProperty ("version", BETONFX_VERSION_STRING, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void BetonProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto tree = juce::ValueTree::fromXml (*xml);
    macros.fromValueTree (tree.getChildWithName (MacroManager::treeType));
    uiScalePercent.store (juce::jlimit (100, 200, (int) tree.getProperty ("uiScale", 100)));
    {
        const auto st = juce::StringArray::fromTokens (tree.getProperty ("uiStyle").toString(), ",", "");
        for (int i = 0; i < numUiStyles && i < st.size(); ++i)
            uiStyle[(size_t) i].store (juce::jlimit (0, 3, st[i].getIntValue()));
    }
    presets.setCurrentName (tree.getProperty ("presetName", "Init").toString());
    currentProgram = juce::jlimit (0, presets.numFactory() - 1, (int) tree.getProperty ("program", 0));
    generator.fromValueTree (tree.getChildWithName ("GENERATOR"));
    tree.removeChild (tree.getChildWithName (MacroManager::treeType), nullptr);
    tree.removeChild (tree.getChildWithName ("GENERATOR"), nullptr);
    apvts.replaceState (tree);

    // APVTS skips discrete parameters whose rounded value did not change, which
    // leaves e.g. a bool at a normalised 0.87. Set every parameter explicitly.
    for (int i = 0; i < pid::numParams; ++i)
    {
        auto child = tree.getChildWithProperty ("id", pid::id (i));
        if (! child.isValid())
            continue;
        auto* p = params[(size_t) i];
        const float norm = p->convertTo0to1 ((float) child.getProperty ("value"));
        if (std::abs (p->getValue() - norm) > 1.0e-7f)
            p->setValueNotifyingHost (norm);
    }
}

juce::AudioProcessorEditor* BetonProcessor::createEditor()
{
   #if BETONFX_GENERIC_EDITOR
    return new juce::GenericAudioProcessorEditor (*this);
   #else
    return new BetonEditor (*this);
   #endif
}
} // namespace beton

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new beton::BetonProcessor();
}
