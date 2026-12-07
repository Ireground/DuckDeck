#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include "Shapes.h"

namespace ParamIDs
{
    static const juce::String mix = "mix", division = "division", feel = "feel", trigger = "trigger",
        shape = "shape", zoneStart = "zoneStart", zoneEnd = "zoneEnd", lengthMode = "lengthMode",
        lengthMs = "lengthMs", band = "band", bandFreq = "bandFreq", threshold = "threshold", listen = "listen";
}

enum class TriggerMode { sync = 0, midi = 1, audio = 2 };

class DuckDeckProcessor : public juce::AudioProcessor
{
public:
    DuckDeckProcessor();
    ~DuckDeckProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "DuckDeck"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // presets (Save As / Load)
    bool savePresetFile (const juce::File&);
    bool loadPresetFile (const juce::File&);

    // ---- helpers for the GUI ----
    float getParam (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }
    int getChoice (const juce::String& id) const { return juce::roundToInt (getParam (id)); }
    void setParam (const juce::String& id, float realValue);
    void setParamAsGesture (const juce::String& id, float realValue);
    void beginGesture (const juce::String& id) { if (auto* p = apvts.getParameter (id)) p->beginChangeGesture(); }
    void endGesture (const juce::String& id)   { if (auto* p = apvts.getParameter (id)) p->endChangeGesture(); }

    // shapes
    float rawShapeValue (int shape, float u) const;                    // unwarped
    float shapeValueAt (int shape, float t, float zs, float ze) const; // warped through the zone
    void shapeZone (int shape, float& a, float& b) const;
    void selectShape (int shape);          // also moves the zone to the shape's own default
    void resetZone();
    float getCustom (int slot, int i) const { return custom[(size_t) slot][(size_t) i].load (std::memory_order_relaxed); }
    void setCustom (int slot, int i, float v);
    void bakeIntoCustom (int slot);        // copies the curve you see now (zone included) into a slot
    void finishCustomEdit (int slot);      // after drawing: recompute the zone so the drawing shows as drawn
    void smoothCustom (int slot);
    void resetCustom (int slot);
    static bool isCustom (int shape) { return shape >= shapes::numPresets; }
    static juce::String shapeName (int shape);

    double divisionBeats() const;          // length of the selected division in quarter notes
    double currentBpm() const { return bpm.load(); }

    juce::AudioProcessorValueTreeState apvts;

    // live info for the GUI
    static constexpr int numBuckets = 256;
    std::array<std::atomic<float>, numBuckets> inWave {}, scWave {};
    std::atomic<float> playPos { -1.0f };      // 0..1 position in the envelope, -1 when idle
    std::atomic<float> liveGain { 1.0f };
    std::atomic<float> minGainHold { 1.0f };   // lowest gain since the GUI last looked
    std::atomic<float> scLevel { 0.0f };       // sidechain peak, for the "signal" light
    std::atomic<int> triggerCount { 0 };
    std::atomic<bool> transportPlaying { false };
    std::atomic<bool> sidechainConnected { false };

    int editorWidth = 980, editorHeight = 580;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    juce::ValueTree makeState (bool includeEditor);
    void applyState (const juce::ValueTree& state, bool includeEditor);

    std::array<std::array<std::atomic<float>, shapes::N>, shapes::numCustom> custom;

    // DSP state
    double fs = 48000.0;
    float gain = 1.0f, gainCoef = 0.0f;
    float envT = 1.0f;              // MIDI / Audio: position in the envelope (1 = finished)
    bool envStarted = false;
    float lastPhase = -1.0f;
    int lastBucket = -1;
    float scEnv = 0.0f, scRelease = 0.0f;           // fast envelope: follows each hit
    int scHold = 0, scHoldLen = 0;                   // peak hold, so low kick waves don't ripple the envelope
    float scBase = 0.0f, scBaseAtt = 0.0f, scBaseRel = 0.0f;   // slow envelope: the recent background level
    bool scArmed = true;
    int samplesSinceTrigger = 1 << 30;
    std::atomic<double> bpm { 120.0 };

    // band: 2nd-order Butterworth high-pass. Output = g*x + (1-g)*HP(x): exactly the input at rest,
    // a clean high-pass at full duck, never louder than the input in between.
    struct Biquad { float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
    Biquad hp;
    float hpFreq = -1.0f;
    Biquad scHp;                                    // sidechain detector: 100 Hz high-pass, hears each kick's attack
    float sz1 = 0.0f, sz2 = 0.0f, scLvl = 0.0f, scLvlRel = 0.0f;   // scLvl: full-range level, for the threshold
    float z1[2] {}, z2[2] {};
    void updateHp (float freq);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DuckDeckProcessor)
};
