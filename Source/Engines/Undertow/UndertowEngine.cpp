#include "UndertowEngine.h"

namespace bass
{
//==============================================================================
// UndertowReader

struct UndertowReader::Ptrs
{
    std::atomic<float>
        *subLevel, *subHarm, *subDrive, *subA, *subD, *subS, *subR,
        *split, *clickLevel, *clickTone, *clickDecay,
        *topTable, *topMorph, *topLevel, *topCoarse, *topFine,
        *uniCount, *uniDetune, *uniSpread,
        *fltCutoff, *fltReso, *fltEnv, *fltTrack,
        *ampA, *ampD, *ampS, *ampR, *modA, *modD, *modMorph,
        *dropAmt, *dropTime, *glide, *trigMode,
        *driveDb, *driveMode, *choAmt, *dlyTime, *dlyFb, *dlyMix,
        *revMix, *revSize, *airShelf, *airNoise, *width, *outGain,
        *macWeight, *macMorph, *macCrunch, *macAir, *macSpace, *macSlide,
        *rumble;
};

UndertowReader::UndertowReader (juce::AudioProcessorValueTreeState& apvts)
    : ptrs (std::make_unique<Ptrs>())
{
    auto raw = [&] (const char* paramId)
    {
        auto* p = apvts.getRawParameterValue (paramId);
        jassert (p != nullptr);
        return p;
    };
    auto& q = *ptrs;
    q.subLevel = raw (id::subLevel);   q.subHarm = raw (id::subHarm);
    q.subDrive = raw (id::subDrive);
    q.subA = raw (id::subA); q.subD = raw (id::subD);
    q.subS = raw (id::subS); q.subR = raw (id::subR);
    q.split = raw (id::split);
    q.clickLevel = raw (id::clickLevel); q.clickTone = raw (id::clickTone);
    q.clickDecay = raw (id::clickDecay);
    q.topTable = raw (id::topTable); q.topMorph = raw (id::topMorph);
    q.topLevel = raw (id::topLevel); q.topCoarse = raw (id::topCoarse);
    q.topFine = raw (id::topFine);
    q.uniCount = raw (id::uniCount); q.uniDetune = raw (id::uniDetune);
    q.uniSpread = raw (id::uniSpread);
    q.fltCutoff = raw (id::fltCutoff); q.fltReso = raw (id::fltReso);
    q.fltEnv = raw (id::fltEnv); q.fltTrack = raw (id::fltTrack);
    q.ampA = raw (id::ampA); q.ampD = raw (id::ampD);
    q.ampS = raw (id::ampS); q.ampR = raw (id::ampR);
    q.modA = raw (id::modA); q.modD = raw (id::modD);
    q.modMorph = raw (id::modMorph);
    q.dropAmt = raw (id::dropAmt); q.dropTime = raw (id::dropTime);
    q.glide = raw (id::glide); q.trigMode = raw (id::trigMode);
    q.driveDb = raw (id::driveDb); q.driveMode = raw (id::driveMode);
    q.choAmt = raw (id::choAmt);
    q.dlyTime = raw (id::dlyTime); q.dlyFb = raw (id::dlyFb); q.dlyMix = raw (id::dlyMix);
    q.revMix = raw (id::revMix); q.revSize = raw (id::revSize);
    q.airShelf = raw (id::airShelf); q.airNoise = raw (id::airNoise);
    q.width = raw (id::width); q.outGain = raw (id::outGain);
    q.macWeight = raw (id::macWeight); q.macMorph = raw (id::macMorph);
    q.macCrunch = raw (id::macCrunch); q.macAir = raw (id::macAir);
    q.macSpace = raw (id::macSpace); q.macSlide = raw (id::macSlide);
    q.rumble = raw (id::rumble);
}

UndertowReader::~UndertowReader() = default;

void UndertowReader::buildSnapshot (UndertowSnapshot& s) const
{
    const auto& q = *ptrs;
    auto ms = [] (std::atomic<float>* p) { return p->load() * 0.001f; };
    auto pc = [] (std::atomic<float>* p) { return p->load() * 0.01f; };
    auto ix = [] (std::atomic<float>* p) { return (int) std::lround (p->load()); };
    auto lerp = [] (float a, float b, float t) { return a + t * (b - a); };
    auto clamp01 = [] (float v) { return juce::jlimit (0.0f, 1.0f, v); };

    // ---- raw values in DSP units -------------------------------------------
    s.subLevel = q.subLevel->load();
    s.subHarm = pc (q.subHarm);
    s.subDriveDb = q.subDrive->load();
    s.rumble01 = pc (q.rumble);
    s.subA = ms (q.subA); s.subD = ms (q.subD);
    s.subS = q.subS->load(); s.subR = ms (q.subR);

    s.splitHz = q.split->load();
    s.clickLevel = q.clickLevel->load();
    s.clickToneHz = q.clickTone->load();
    s.clickDecaySec = ms (q.clickDecay);

    s.topTable = juce::jlimit (0, 3, ix (q.topTable));
    s.topMorph = q.topMorph->load();
    s.topLevel = q.topLevel->load();
    s.topCoarseSemis = topCoarseSemis[(size_t) juce::jlimit (0, 4, ix (q.topCoarse))];
    s.topFineCents = q.topFine->load();
    s.uniCount = uniCounts[(size_t) juce::jlimit (0, 4, ix (q.uniCount))];
    s.uniDetuneCents = q.uniDetune->load();
    s.uniSpread = pc (q.uniSpread);

    s.fltCutoffHz = q.fltCutoff->load();
    const float reso01 = pc (q.fltReso);
    s.fltQ = 0.5f + 7.5f * reso01 * reso01;
    s.fltEnvOct = pc (q.fltEnv) * 4.0f;
    s.fltTrack = pc (q.fltTrack);

    s.ampA = ms (q.ampA); s.ampD = ms (q.ampD);
    s.ampS = q.ampS->load(); s.ampR = ms (q.ampR);
    s.modA = ms (q.modA); s.modD = ms (q.modD);
    s.modMorph = pc (q.modMorph) * 0.5f;

    s.dropSemis = q.dropAmt->load();
    s.dropTimeSec = ms (q.dropTime);
    s.glideSec = ms (q.glide);
    s.trigMode = ix (q.trigMode);
    s.lfoPitchCents = 0.0f;

    s.driveDb = q.driveDb->load();
    s.driveMode = juce::jlimit (0, 2, ix (q.driveMode));
    s.choAmt = pc (q.choAmt);
    s.dlyDiv = juce::jlimit (0, (int) delayDivBeats.size() - 1, ix (q.dlyTime));
    s.dlyFb = pc (q.dlyFb);          // 0..90 % -> exact loop gain <= 0.9
    s.dlyMix = pc (q.dlyMix);
    s.revMix = pc (q.revMix);
    s.revSize = pc (q.revSize);
    s.airShelfDb = q.airShelf->load();
    s.airNoise = pc (q.airNoise);
    s.width = pc (q.width);
    s.outGainDb = q.outGain->load();

    // ---- macros (lerp-to-target composition) -------------------------------
    const float tW = clamp01 (q.macWeight->load());
    const float tM = clamp01 (q.macMorph->load());
    const float tC = clamp01 (q.macCrunch->load());
    const float tA = clamp01 (q.macAir->load());
    const float tS = clamp01 (q.macSpace->load());
    const float tL = clamp01 (q.macSlide->load());

    // WEIGHT: sub forward, thicker harm, deeper drive, rumble floor, at least
    // a 2 st drop, more click. All pushes are monotonic (audit fix 13).
    if (tW > 0.0f)
    {
        const float baseDrop = s.dropSemis;
        s.subLevel = lerp (s.subLevel, juce::jmax (s.subLevel, 0.92f), tW);
        s.subHarm = clamp01 (s.subHarm + 0.45f * tW);
        s.subDriveDb = lerp (s.subDriveDb, juce::jmax (s.subDriveDb, 8.0f), tW);
        s.rumble01 = lerp (s.rumble01, juce::jmax (s.rumble01, 0.55f), tW);
        s.dropSemis = juce::jmax (s.dropSemis, 2.0f * tW);
        if (baseDrop < 0.01f)
            s.dropTimeSec = 0.05f;
        s.clickLevel = clamp01 (s.clickLevel + 0.15f * tW);
    }

    // MORPH: push the wavetable position toward the far frame.
    s.topMorph = lerp (s.topMorph, 1.0f, tM);

    // CRUNCH + AIR: cutoff offsets summed in LOG space, then clamped.
    float cutOct = 0.0f;
    if (tC > 0.0f)
    {
        s.driveDb = lerp (s.driveDb, juce::jmax (s.driveDb, 18.0f), tC);
        cutOct += 0.4f * tC;
    }
    if (tA > 0.0f)
    {
        s.airShelfDb = lerp (s.airShelfDb, juce::jmax (s.airShelfDb, 9.0f), tA);
        s.airNoise = clamp01 (s.airNoise + 0.20f * tA);
        cutOct += 0.5f * tA;
    }
    if (cutOct != 0.0f)
        s.fltCutoffHz = juce::jlimit (100.0f, 18000.0f, s.fltCutoffHz * std::exp2 (cutOct));

    // SPACE: delay/verb floors, wider image, extra ensemble.
    if (tS > 0.0f)
    {
        s.dlyMix = lerp (s.dlyMix, juce::jmax (s.dlyMix, 0.32f), tS);
        s.revMix = lerp (s.revMix, juce::jmax (s.revMix, 0.15f), tS);
        s.width = lerp (s.width, juce::jmax (s.width, 1.35f), tS);   // monotonic (fix 13)
        s.choAmt = clamp01 (s.choAmt + 0.20f * tS);
    }

    // SLIDE: glide toward 150 ms (log-lerp, 5 ms floor), longer drop.
    if (tL > 0.0f)
    {
        const float g0 = juce::jmax (s.glideSec, 0.005f);
        s.glideSec = std::exp (lerp (std::log (g0), std::log (0.150f), tL));
        s.dropTimeSec *= 1.0f + 2.0f * tL;
    }
}

//==============================================================================
// UndertowEngine

void UndertowEngine::bindParameters (juce::AudioProcessorValueTreeState& apvts)
{
    reader = std::make_unique<UndertowReader> (apvts);

    jassert (lfoStore != nullptr);   // attachLfoStore must precede binding
    players[0].bind (apvts, "bass_lfo1", lfoStore->publisherFor (2));
    players[1].bind (apvts, "bass_lfo2", lfoStore->publisherFor (3));

    auto raw = [&] (const char* paramId) { return apvts.getRawParameterValue (paramId); };
    d1Morph = raw (id::lfo1Morph);   d1Cutoff = raw (id::lfo1Cutoff);
    d1Pitch = raw (id::lfo1Pitch);
    d2Drive = raw (id::lfo2Drive);   d2Width = raw (id::lfo2Width);
    d2Sub = raw (id::lfo2Sub);       d2Air = raw (id::lfo2Air);
}

void UndertowEngine::prepare (double sampleRate, int maxBlockSize)
{
    wavetables.prepare();   // generates once; sample-rate independent
    voice.prepare (sampleRate, maxBlockSize, 0x0badcafe);
    fx.prepare (sampleRate, maxBlockSize);
    fx.setSubPathLatencySamples (voice.subPathLatency());   // lane alignment (fix 10)
    for (auto& p : players)
        p.prepare (sampleRate);
    laneSub.setSize (1, juce::jmax (16, maxBlockSize));
    laneTop.setSize (2, juce::jmax (16, maxBlockSize));
    noteStack.clear();
    currentTopSerial = 0;
}

void UndertowEngine::reset() noexcept
{
    voice.hardStop();
    fx.reset();
    noteStack.clear();
    currentTopSerial = 0;
}

void UndertowEngine::beginBlock (const host::TransportInfo& t)
{
    transport = t;
    if (reader != nullptr)
        reader->buildSnapshot (baseSnapshot);
}

void UndertowEngine::applyLfoMods (UndertowSnapshot& s)
{
    auto dep = [] (std::atomic<float>* p) { return p != nullptr ? p->load() * 0.01f : 0.0f; };
    const float v1 = players[0].valueBipolar();
    const float v2 = players[1].valueBipolar();

    // LFO1 "motion": morph +-0.5, cutoff +-3 oct, pitch +-50 ct.
    s.topMorph = juce::jlimit (0.0f, 1.0f, s.topMorph + dep (d1Morph) * v1 * 0.5f);
    const float cutOct = dep (d1Cutoff) * v1 * 3.0f;
    if (cutOct != 0.0f)
        s.fltCutoffHz = juce::jlimit (20.0f, 20000.0f, s.fltCutoffHz * std::exp2 (cutOct));
    s.lfoPitchCents = dep (d1Pitch) * v1 * 50.0f;

    // LFO2 "space/dynamics": drive +-12 dB, width +-60 %, sub duck 0..-18 dB.
    s.driveDb = juce::jlimit (0.0f, 48.0f, s.driveDb + dep (d2Drive) * v2 * 12.0f);
    s.width = juce::jlimit (0.0f, 1.5f, s.width + dep (d2Width) * v2 * 0.6f);
    const float duck = juce::jlimit (0.0f, 1.0f, dep (d2Sub) * v2);
    if (duck > 0.0f)
        s.subLevel *= juce::Decibels::decibelsToGain (-18.0f * duck);
    // AIR shimmer amount, modulatable full-scale (owner feel pass).
    s.airNoise = juce::jlimit (0.0f, 1.0f, s.airNoise + dep (d2Air) * v2);
}

void UndertowEngine::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
    {
        const bool fresh = voice.isSilent();
        const bool wasEmpty = noteStack.top() == nullptr;
        noteStack.noteOn (m.getChannel(), m.getNoteNumber(), m.getFloatVelocity());
        if (const auto* top = noteStack.top())
        {
            currentTopSerial = top->serial;
            // (LFO fresh-note retriggers are pre-scanned in processChunk so
            // the chunk containing the note already renders phase 0.)
            // A note landing on a releasing tail re-gates even in Legato mode
            // (nothing was held); a held-note overlap re-gates only in Retrig.
            const bool retrig = current.trigMode == 0 || wasEmpty;
            voice.noteOn (top->note, top->velocity, fresh, retrig);
        }
    }
    else if (m.isNoteOff())
    {
        noteStack.noteOff (m.getChannel(), m.getNoteNumber());
        if (const auto* top = noteStack.top())
        {
            if (top->serial != currentTopSerial)
            {
                // Held-note return: legato transition with the returned note's
                // ORIGINAL velocity; in Retrig mode it DOES retrigger.
                currentTopSerial = top->serial;
                voice.noteOn (top->note, top->velocity, voice.isSilent(),
                              current.trigMode == 0);
            }
        }
        else
        {
            currentTopSerial = 0;
            voice.noteOff();
        }
    }
    else if (m.isSustainPedalOn())
    {
        noteStack.setSustain (true);
    }
    else if (m.isSustainPedalOff())
    {
        noteStack.setSustain (false);
        if (const auto* top = noteStack.top())
        {
            if (top->serial != currentTopSerial)
            {
                currentTopSerial = top->serial;
                voice.noteOn (top->note, top->velocity, voice.isSilent(),
                              current.trigMode == 0);
            }
        }
        else
        {
            currentTopSerial = 0;
            voice.noteOff();
        }
    }
    else if (m.isAllSoundOff())
    {
        noteStack.clear();
        currentTopSerial = 0;
        voice.hardStop();
    }
    else if (m.isAllNotesOff())
    {
        noteStack.clear();
        currentTopSerial = 0;
        voice.noteOff();
    }
}

void UndertowEngine::processChunk (juce::AudioBuffer<float>& stereo, juce::MidiBuffer& midi)
{
    const int n = stereo.getNumSamples();

    // Fresh-note LFO retrigger, pre-scanned BEFORE the LFO update so the
    // chunk containing the note renders the restarted phase (0) immediately
    // (audit fix 6). Granularity is the chunk, not the exact sample offset —
    // a documented approximation: the drawn LFOs are evaluated once per chunk
    // (<= the prepared block size), so sub-chunk retrigger timing is not
    // representable; the error is bounded by one chunk length.
    if (voice.isSilent())
        for (const auto meta : midi)
            if (meta.getMessage().isNoteOn())
            {
                players[0].noteOn();
                players[1].noteOn();
                break;
            }

    players[0].update (transport, n);
    players[1].update (transport, n);

    current = baseSnapshot;
    applyLfoMods (current);
    current.topEnabled = current.topLevel > 1.0e-4f;
    current.airGate = voice.topEnvLevel() * voice.velocity();
    voice.setSnapshot (&current);
    fx.setVoiceFrequency (voice.currentFrequency());   // keytracked AIR band-pass
    fx.setParams (current, transport.hasTempo ? transport.bpm : 120.0);

    if (n == 0)
    {
        for (const auto meta : midi)
            handleMidi (meta.getMessage());
        return;
    }

    laneSub.clear (0, 0, n);
    laneTop.clear (0, 0, n);
    laneTop.clear (1, 0, n);

    // Segment the chunk at MIDI event boundaries so note timing stays
    // sample-accurate through the mono voice.
    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (pos, n, meta.samplePosition);
        if (at > pos)
        {
            voice.render (laneSub, laneTop, pos, at - pos);
            pos = at;
        }
        handleMidi (meta.getMessage());
    }
    if (pos < n)
        voice.render (laneSub, laneTop, pos, n - pos);

    fx.process (laneSub, laneTop, n);

    stereo.copyFrom (0, 0, laneTop, 0, 0, n);
    stereo.copyFrom (1, 0, laneTop, 1, 0, n);
}

} // namespace bass
