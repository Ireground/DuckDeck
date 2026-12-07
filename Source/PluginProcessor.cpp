#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

static const StringArray divisionNames { "1/16", "1/8", "1/4", "1/2", "1/1" };
static const double divisionQuarters[] { 0.25, 0.5, 1.0, 2.0, 4.0 };

AudioProcessorValueTreeState::ParameterLayout DuckDeckProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto pct = [] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; };

    float a0, b0;
    shapes::findZone (shapes::presets().t[0], a0, b0);

    StringArray shapeNames;
    for (int i = 0; i < shapes::total; ++i) shapeNames.add (shapeName (i));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::mix, 1 }, "Mix",
        NormalisableRange<float> (0.0f, 1.0f), 1.0f, AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::division, 1 }, "Division", divisionNames, 2));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::feel, 1 }, "Feel",
        StringArray { "Straight", "Dotted", "Triplet" }, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::trigger, 1 }, "Trigger",
        StringArray { "Sync", "MIDI", "Audio" }, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::shape, 1 }, "Shape", shapeNames, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::zoneStart, 1 }, "Zone Start",
        NormalisableRange<float> (0.0f, 1.0f), a0, AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::zoneEnd, 1 }, "Zone End",
        NormalisableRange<float> (0.0f, 1.0f), b0, AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::lengthMode, 1 }, "Length Mode",
        StringArray { "Tempo", "Milliseconds" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::lengthMs, 1 }, "Length",
        NormalisableRange<float> (10.0f, 2000.0f, 0.0f, 0.4f), 300.0f,
        AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " ms"; })));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::band, 1 }, "Band", false));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::bandFreq, 1 }, "Band Frequency",
        NormalisableRange<float> (30.0f, 2000.0f, 0.0f, 0.3f), 150.0f,
        AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (roundToInt (v)) + " Hz"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ParamIDs::threshold, 1 }, "Threshold",
        NormalisableRange<float> (-60.0f, 0.0f), -24.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::listen, 1 }, "Listen", false));
    return { p.begin(), p.end() };
}

DuckDeckProcessor::DuckDeckProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "DuckDeck", createLayout())
{
    for (int s = 0; s < shapes::numCustom; ++s) resetCustom (s);
    for (auto& v : inWave) v = 0.0f;
    for (auto& v : scWave) v = 0.0f;
}

bool DuckDeckProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != AudioChannelSet::mono() && sc != AudioChannelSet::stereo()) return false;
    }
    return true;
}

void DuckDeckProcessor::prepareToPlay (double sampleRate, int)
{
    fs = sampleRate > 0 ? sampleRate : 48000.0;
    gainCoef = 1.0f - std::exp (-1.0f / (0.0002f * (float) fs));   // ~1 ms to settle on a jump: no clicks
    scRelease = std::exp (-1.0f / (0.010f * (float) fs));
    scHoldLen = (int) (0.012 * fs);
    scLvlRel = std::exp (-1.0f / (0.05f * (float) fs));
    {
        const double w0 = MathConstants<double>::twoPi * 100.0 / fs, cw = std::cos (w0), alpha = std::sin (w0) / MathConstants<double>::sqrt2;
        const double a0 = 1.0 + alpha;
        scHp.b0 = (float) ((1.0 + cw) * 0.5 / a0); scHp.b1 = (float) (-(1.0 + cw) / a0); scHp.b2 = scHp.b0;
        scHp.a1 = (float) (-2.0 * cw / a0); scHp.a2 = (float) ((1.0 - alpha) / a0);
    }
    scBaseAtt = std::exp (-1.0f / (0.040f * (float) fs));
    scBaseRel = std::exp (-1.0f / (0.060f * (float) fs));
    gain = 1.0f;
    envT = 1.0f; envStarted = false;
    lastPhase = -1.0f; lastBucket = -1;
    scEnv = 0.0f; scBase = 0.0f; scHold = 0; sz1 = sz2 = scLvl = 0.0f; scArmed = true; samplesSinceTrigger = 1 << 30;
    hpFreq = -1.0f;
    updateHp (getParam (ParamIDs::bandFreq));
    z1[0] = z1[1] = z2[0] = z2[1] = 0.0f;
}

void DuckDeckProcessor::updateHp (float freq)
{
    freq = jlimit (20.0f, (float) fs * 0.45f, freq);
    if (std::abs (freq - hpFreq) < 0.01f) return;
    hpFreq = freq;
    const double w0 = MathConstants<double>::twoPi * freq / fs;
    const double cw = std::cos (w0), alpha = std::sin (w0) / (2.0 * MathConstants<double>::sqrt2 * 0.5);   // Q = 0.7071
    const double a0 = 1.0 + alpha;
    hp.b0 = (float) ((1.0 + cw) * 0.5 / a0);
    hp.b1 = (float) (-(1.0 + cw) / a0);
    hp.b2 = hp.b0;
    hp.a1 = (float) (-2.0 * cw / a0);
    hp.a2 = (float) ((1.0 - alpha) / a0);
}

double DuckDeckProcessor::divisionBeats() const
{
    const int d = jlimit (0, 4, getChoice (ParamIDs::division));
    const int f = getChoice (ParamIDs::feel);
    return divisionQuarters[d] * (f == 1 ? 1.5 : (f == 2 ? 2.0 / 3.0 : 1.0));
}

String DuckDeckProcessor::shapeName (int shape)
{
    return shape < shapes::numPresets ? String (shapes::presetName (shape)) : "My Shape " + String (shape - shapes::numPresets + 1);
}

float DuckDeckProcessor::rawShapeValue (int shape, float u) const
{
    if (! isCustom (shape)) return shapes::lookup (shapes::presets().t[jlimit (0, shapes::numPresets - 1, shape)], u);
    return shapes::lookup (custom[(size_t) jlimit (0, shapes::numCustom - 1, shape - shapes::numPresets)], u);
}

void DuckDeckProcessor::shapeZone (int shape, float& a, float& b) const
{
    if (! isCustom (shape)) { shapes::findZone (shapes::presets().t[jlimit (0, shapes::numPresets - 1, shape)], a, b); return; }
    float tmp[shapes::N];
    const auto& c = custom[(size_t) jlimit (0, shapes::numCustom - 1, shape - shapes::numPresets)];
    for (int i = 0; i < shapes::N; ++i) tmp[i] = c[(size_t) i].load (std::memory_order_relaxed);
    shapes::findZone (tmp, a, b);
}

float DuckDeckProcessor::shapeValueAt (int shape, float t, float zs, float ze) const
{
    float a, b;
    shapeZone (shape, a, b);
    return rawShapeValue (shape, shapes::warp (t, zs, ze, a, b));
}

void DuckDeckProcessor::selectShape (int shape)
{
    float a, b;
    shapeZone (shape, a, b);
    setParamAsGesture (ParamIDs::shape, (float) shape);
    setParamAsGesture (ParamIDs::zoneStart, a);
    setParamAsGesture (ParamIDs::zoneEnd, b);
}

void DuckDeckProcessor::resetZone() { selectShape (getChoice (ParamIDs::shape)); }

void DuckDeckProcessor::setCustom (int slot, int i, float v)
{
    custom[(size_t) jlimit (0, shapes::numCustom - 1, slot)][(size_t) jlimit (0, shapes::N - 1, i)]
        .store (jlimit (0.0f, 1.0f, v), std::memory_order_relaxed);
}

void DuckDeckProcessor::bakeIntoCustom (int slot)
{
    const int shape = getChoice (ParamIDs::shape);
    const float zs = getParam (ParamIDs::zoneStart), ze = getParam (ParamIDs::zoneEnd);
    float tmp[shapes::N];
    for (int i = 0; i < shapes::N; ++i) tmp[i] = shapeValueAt (shape, (float) i / (float) (shapes::N - 1), zs, ze);
    for (int i = 0; i < shapes::N; ++i) setCustom (slot, i, tmp[i]);
}

void DuckDeckProcessor::finishCustomEdit (int slot)
{
    if (getChoice (ParamIDs::shape) == shapes::numPresets + slot)
        selectShape (shapes::numPresets + slot);
}

void DuckDeckProcessor::smoothCustom (int slot)
{
    // three passes of a moving average about 4 % of the cycle wide (close to a Gaussian blur),
    // so every press visibly rounds off corners and wobbles; press again for more
    constexpr int radius = 10;
    float cur[shapes::N], tmp[shapes::N];
    for (int i = 0; i < shapes::N; ++i) cur[i] = getCustom (slot, i);
    for (int pass = 0; pass < 3; ++pass)
    {
        for (int i = 0; i < shapes::N; ++i)
        {
            float sum = 0.0f;
            for (int k = -radius; k <= radius; ++k) sum += cur[jlimit (0, shapes::N - 1, i + k)];
            tmp[i] = sum / (float) (2 * radius + 1);
        }
        std::copy (tmp, tmp + shapes::N, cur);
    }
    for (int i = 0; i < shapes::N; ++i) setCustom (slot, i, cur[i]);
    finishCustomEdit (slot);
}

void DuckDeckProcessor::resetCustom (int slot)
{
    for (int i = 0; i < shapes::N; ++i) setCustom (slot, i, shapes::presets().t[0][i]);
}

void DuckDeckProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    auto main = getBusBuffer (buffer, true, 0);
    const int numCh = jmin (2, main.getNumChannels());
    if (n == 0 || numCh == 0) return;

    // sidechain
    const float* sc[2] { nullptr, nullptr };
    int numSc = 0;
    if (getBusCount (true) > 1 && getBus (true, 1)->isEnabled())
    {
        auto scBuf = getBusBuffer (buffer, true, 1);
        numSc = jmin (2, scBuf.getNumChannels());
        for (int c = 0; c < numSc; ++c) sc[c] = scBuf.getReadPointer (c);
    }
    sidechainConnected = numSc > 0;

    // parameters
    const auto mode = (TriggerMode) jlimit (0, 2, getChoice (ParamIDs::trigger));
    const float mix = getParam (ParamIDs::mix);
    const int shape = jlimit (0, shapes::total - 1, getChoice (ParamIDs::shape));
    float zs = jlimit (0.0f, 1.0f - shapes::minZone, getParam (ParamIDs::zoneStart));
    float ze = jlimit (zs + shapes::minZone, 1.0f, getParam (ParamIDs::zoneEnd));
    float za, zb;
    shapeZone (shape, za, zb);
    const bool bandOn = getParam (ParamIDs::band) > 0.5f;
    const bool listen = getParam (ParamIDs::listen) > 0.5f;
    const float thr = Decibels::decibelsToGain (getParam (ParamIDs::threshold));
    updateHp (getParam (ParamIDs::bandFreq));

    // tempo / transport
    double ppq = 0.0; bool playing = false; bool hasPpq = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            playing = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) { ppq = *q; hasPpq = true; }
        }
    transportPlaying = playing;
    const double divBeats = divisionBeats();
    const double beatsPerSample = bpm.load() / 60.0 / fs;
    const bool useMs = getChoice (ParamIDs::lengthMode) == 1;
    const double lengthSec = useMs ? getParam (ParamIDs::lengthMs) / 1000.0 : divBeats * 60.0 / bpm.load();
    const float envStep = (float) (1.0 / jmax (1.0, lengthSec * fs));
    const int minGap = (int) (0.03 * fs);

    auto midiIt = midi.cbegin();
    float minGain = 1.0f;
    float* ch[2] { main.getWritePointer (0), numCh > 1 ? main.getWritePointer (1) : nullptr };

    for (int i = 0; i < n; ++i)
    {
        bool triggered = false;
        float t = -1.0f;   // -1: nothing running, no ducking

        if (mode == TriggerMode::sync)
        {
            if (playing && hasPpq)
            {
                const double q = ppq + i * beatsPerSample;
                double ph = std::fmod (q / divBeats, 1.0);
                if (ph < 0) ph += 1.0;
                t = (float) ph;
                if (lastPhase < 0.0f || t < lastPhase) triggered = true;
                lastPhase = t;
            }
            else lastPhase = -1.0f;
        }
        else
        {
            if (mode == TriggerMode::midi)
            {
                while (midiIt != midi.cend() && (*midiIt).samplePosition <= i)
                {
                    if ((*midiIt).getMessage().isNoteOn()) triggered = true;
                    ++midiIt;
                }
            }
            else
            {
                // level (full range) decides "loud enough"; the attack detector listens above 100 Hz,
                // where each kick's start stands out even when earlier kicks are still booming
                float pk = 0.0f, mono = 0.0f;
                for (int c = 0; c < numSc; ++c) { pk = jmax (pk, std::abs (sc[c][i])); mono += sc[c][i]; }
                if (numSc > 1) mono *= 0.5f;
                scLvl = jmax (pk, scLvl * scLvlRel);
                const float h = scHp.b0 * mono + sz1;
                sz1 = scHp.b1 * mono - scHp.a1 * h + sz2;
                sz2 = scHp.b2 * mono - scHp.a2 * h;
                const float hp = std::abs (h);
                if (hp >= scEnv) { scEnv = hp; scHold = scHoldLen; }
                else if (scHold > 0) --scHold;
                else scEnv = jmax (hp, scEnv * scRelease);
                const float bc = scEnv > scBase ? scBaseAtt : scBaseRel;
                scBase = scEnv + (scBase - scEnv) * bc;
                ++samplesSinceTrigger;
                if (scArmed && scLvl >= thr && scEnv > scBase * 1.5f && scEnv >= thr * 0.3f && samplesSinceTrigger > minGap)
                {
                    triggered = true;
                    scArmed = false;
                }
                else if (! scArmed && scEnv < scBase * 1.1f) scArmed = true;
            }

            if (triggered) { envT = 0.0f; envStarted = true; samplesSinceTrigger = 0; }
            if (envStarted)
            {
                t = envT;
                envT = jmin (1.0f, envT + envStep);
            }
        }

        float target = 1.0f;
        if (t >= 0.0f)
        {
            const float v = rawShapeValue (shape, shapes::warp (t, zs, ze, za, zb));
            target = 1.0f - mix * (1.0f - v);
        }

        gain += (target - gain) * gainCoef;
        if (std::abs (target - gain) < 1.0e-6f) gain = target;
        minGain = jmin (minGain, gain);

        // kick view: last cycle's input and sidechain levels
        float inPk = 0.0f;
        for (int c = 0; c < numCh; ++c) inPk = jmax (inPk, std::abs (ch[c][i]));
        if (t >= 0.0f)
        {
            const int bkt = jlimit (0, numBuckets - 1, (int) (t * numBuckets));
            if (bkt != lastBucket)
            {
                inWave[(size_t) bkt].store (0.0f, std::memory_order_relaxed);
                scWave[(size_t) bkt].store (0.0f, std::memory_order_relaxed);
                lastBucket = bkt;
            }
            float scPk = 0.0f;
            for (int c = 0; c < numSc; ++c) scPk = jmax (scPk, std::abs (sc[c][i]));
            auto& iw = inWave[(size_t) bkt]; if (inPk > iw.load (std::memory_order_relaxed)) iw.store (inPk, std::memory_order_relaxed);
            auto& sw = scWave[(size_t) bkt]; if (scPk > sw.load (std::memory_order_relaxed)) sw.store (scPk, std::memory_order_relaxed);
        }
        if (triggered) ++triggerCount;

        // apply
        for (int c = 0; c < numCh; ++c)
        {
            const float x = ch[c][i];
            float hpOut = 0.0f;
            if (bandOn || hpFreq > 0.0f)
            {
                // keep the filter running all the time so switching Band on never clicks
                hpOut = hp.b0 * x + z1[c];
                z1[c] = hp.b1 * x - hp.a1 * hpOut + z2[c];
                z2[c] = hp.b2 * x - hp.a2 * hpOut;
            }
            if (gain == 1.0f && ! listen) continue;   // untouched: the sound passes bit-for-bit
            const float y = bandOn ? gain * x + (1.0f - gain) * hpOut : gain * x;
            ch[c][i] = listen ? x - y : y;
        }

        if (i == n - 1) playPos = t;
    }

    liveGain = gain;
    if (minGain < minGainHold.load()) minGainHold = minGain;
    float scPk = 0.0f;
    for (int c = 0; c < numSc; ++c) scPk = jmax (scPk, buffer.getMagnitude (getChannelIndexInProcessBlockBuffer (true, 1, c), 0, n));
    scLevel = jmax (scPk, scLevel.load() * 0.9f);
}

void DuckDeckProcessor::setParam (const String& id, float realValue)
{
    if (auto* p = apvts.getParameter (id))
    {
        const float norm = p->convertTo0to1 (realValue);
        if (std::abs (norm - p->getValue()) > 1.0e-6f)
            p->setValueNotifyingHost (norm);
    }
}

void DuckDeckProcessor::setParamAsGesture (const String& id, float realValue)
{
    if (auto* p = apvts.getParameter (id))
        if (std::abs (p->convertTo0to1 (realValue) - p->getValue()) > 1.0e-6f)
        {
            p->beginChangeGesture();
            setParam (id, realValue);
            p->endChangeGesture();
        }
}

//==============================================================================
ValueTree DuckDeckProcessor::makeState (bool includeEditor)
{
    auto state = apvts.copyState();
    for (int s = 0; s < shapes::numCustom; ++s)
    {
        MemoryBlock mb;
        for (int i = 0; i < shapes::N; ++i) { const float v = getCustom (s, i); mb.append (&v, sizeof (float)); }
        state.setProperty ("custom" + String (s), mb.toBase64Encoding(), nullptr);
    }
    if (includeEditor)
    {
        state.setProperty ("editorW", editorWidth, nullptr);
        state.setProperty ("editorH", editorHeight, nullptr);
    }
    return state;
}

void DuckDeckProcessor::applyState (const ValueTree& state, bool includeEditor)
{
    for (int s = 0; s < shapes::numCustom; ++s)
    {
        MemoryBlock mb;
        if (mb.fromBase64Encoding (state.getProperty ("custom" + String (s)).toString())
            && mb.getSize() == sizeof (float) * shapes::N)
        {
            auto* f = static_cast<const float*> (mb.getData());
            for (int i = 0; i < shapes::N; ++i) setCustom (s, i, f[i]);
        }
    }
    if (includeEditor)
    {
        editorWidth = (int) state.getProperty ("editorW", editorWidth);
        editorHeight = (int) state.getProperty ("editorH", editorHeight);
    }
    auto copy = state.createCopy();
    for (int s = 0; s < shapes::numCustom; ++s) copy.removeProperty ("custom" + String (s), nullptr);
    copy.removeProperty ("editorW", nullptr);
    copy.removeProperty ("editorH", nullptr);
    apvts.replaceState (copy);
}

void DuckDeckProcessor::getStateInformation (MemoryBlock& destData)
{
    if (auto xml = makeState (true).createXml())
        copyXmlToBinary (*xml, destData);
}

void DuckDeckProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            applyState (ValueTree::fromXml (*xml), true);
}

bool DuckDeckProcessor::savePresetFile (const File& f)
{
    if (auto xml = makeState (false).createXml())
        return xml->writeTo (f);
    return false;
}

bool DuckDeckProcessor::loadPresetFile (const File& f)
{
    if (auto xml = parseXML (f))
        if (xml->hasTagName (apvts.state.getType()))
        {
            const auto state = ValueTree::fromXml (*xml);
            applyState (state, false);
            // tell the host about every parameter so undo/automation see the change
            for (auto* p : getParameters())
                if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
                    rp->sendValueChangedMessageToListeners (rp->getValue());
            return true;
        }
    return false;
}

AudioProcessorEditor* DuckDeckProcessor::createEditor() { return new DuckDeckEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DuckDeckProcessor(); }
