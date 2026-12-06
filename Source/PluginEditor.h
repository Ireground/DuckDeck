#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

namespace Pal
{
    const juce::Colour bgTop { 0xff22303f }, bgBottom { 0xff111a23 }, panel { 0xff0e161f }, panelEdge { 0xff2a3a4b },
        text { 0xffe9eef3 }, dim { 0xff8394a6 }, faint { 0xff3b4d60 }, blue { 0xff5ab4e8 }, gold { 0xfff2c14e },
        knobTop { 0xff3c4c5e }, knobBottom { 0xff17212b }, badge { 0xff0d151d }, graphBg { 0xff0a1118 };
}

juce::Font uiFont (float h, bool bold = false);

//==============================================================================
class ProRLook : public juce::LookAndFeel_V4
{
public:
    ProRLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    juce::Font getPopupMenuFont() override;
    float uiScale = 1.0f;
};

//==============================================================================
class Knob : public juce::Component, private juce::Slider::Listener
{
public:
    Knob (DuckDeckProcessor&, const juce::String& paramId, const juce::String& title);
    ~Knob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Slider slider;
private:
    void sliderValueChanged (juce::Slider*) override { repaint(); }
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::String title;
};

//==============================================================================
// Horizontal slider with its name on the left and value on the right
class HSlider : public juce::Component, public juce::SettableTooltipClient, private juce::Slider::Listener
{
public:
    HSlider (DuckDeckProcessor&, const juce::String& paramId, const juce::String& title);
    ~HSlider() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Slider slider;
    float uiScale = 1.0f;
private:
    void sliderValueChanged (juce::Slider*) override { repaint(); }
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::String title;
};

//==============================================================================
// A row of pill buttons. get() returns the lit pill (-1 = none), set(i) is called on click.
class PillRow : public juce::Component, public juce::SettableTooltipClient
{
public:
    PillRow (juce::StringArray labels, std::function<int()> get, std::function<void (int)> set);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void refresh() { const int v = get(); if (v != shown) { shown = v; repaint(); } }
    float uiScale = 1.0f;
    bool accent = false;    // gold instead of blue
private:
    int indexAt (juce::Point<float>) const;
    juce::Rectangle<float> pillBounds (int i) const;
    juce::StringArray labels;
    std::function<int()> get;
    std::function<void (int)> set;
    int shown = -2, hover = -1;
};

//==============================================================================
class EnvelopeView : public juce::Component
{
public:
    explicit EnvelopeView (DuckDeckProcessor&);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    bool drawMode = false;
    float uiScale = 1.0f;

private:
    enum class Hit { none, move, left, right, reset };
    Hit hitZone (juce::Point<float>) const;
    juce::Rectangle<float> plot() const;
    juce::Rectangle<float> resetButton() const;
    float xFor (float t) const;
    float tFor (float x) const;
    float yFor (float v) const;
    void drawAt (juce::Point<float> p);

    DuckDeckProcessor& proc;
    Hit hover = Hit::none, drag = Hit::none;
    float grabT = 0.0f, startZs = 0.0f, startZe = 0.0f;
    juce::Point<float> lastDraw;
    bool drawing = false;
};

//==============================================================================
class ShapeGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ShapeGrid (DuckDeckProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    std::function<void()> onShapeChosen;
    float uiScale = 1.0f;
private:
    juce::Rectangle<float> cell (int shape) const;
    int shapeAt (juce::Point<float>) const;
    DuckDeckProcessor& proc;
    int hover = -1;
};

//==============================================================================
class DuckDeckEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DuckDeckEditor (DuckDeckProcessor&);
    ~DuckDeckEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void savePreset();
    void loadPreset();
    void updateVisibility();

    DuckDeckProcessor& proc;
    ProRLook look;

    Knob mix;
    HSlider bandFreq, lengthMs, threshold;
    PillRow division, feel, trigger, band, listen, lengthMode, drawPills, presetPills;
    EnvelopeView envelope;
    ShapeGrid grid;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;

    juce::Rectangle<int> headerArea, meterArea, depthArea, optionsArea, statusArea, ledArea;
    float sc = 1.0f;
    float meterGain = 1.0f;
    int lastTriggerCount = 0, ledFrames = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DuckDeckEditor)
};
