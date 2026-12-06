#include "PluginEditor.h"

using namespace juce;

Font uiFont (float h, bool bold)
{
    auto o = FontOptions (h);
    return Font (bold ? o.withStyle ("Bold") : o);
}

static String fmtDb (float gainLin)
{
    if (gainLin <= 0.0001f) return "-inf dB";
    const float db = Decibels::gainToDecibels (gainLin);
    return (std::abs (db) < 0.05f ? String ("0.0") : String (db, 1)) + " dB";
}

//==============================================================================
ProRLook::ProRLook()
{
    setColour (PopupMenu::backgroundColourId, Pal::panel);
    setColour (PopupMenu::textColourId, Pal::text);
    setColour (PopupMenu::highlightedBackgroundColourId, Pal::blue.withAlpha (0.35f));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (TooltipWindow::backgroundColourId, Pal::panel);
    setColour (TooltipWindow::textColourId, Pal::text);
    setColour (TooltipWindow::outlineColourId, Pal::panelEdge);
}

Font ProRLook::getPopupMenuFont() { return uiFont (14.0f * uiScale); }

void ProRLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& s)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f * 0.78f;
    const auto c = b.getCentre();
    const float angle = start + pos * (end - start);

    g.setColour (Pal::faint);
    for (int i = 0; i < 21; ++i)
    {
        const float a = start + (float) i / 20.0f * (end - start);
        const auto p = c.getPointOnCircumference (r * 1.2f, a);
        g.fillEllipse (p.x - 1.2f * uiScale, p.y - 1.2f * uiScale, 2.4f * uiScale, 2.4f * uiScale);
    }
    {
        Path arc;
        arc.addCentredArc (c.x, c.y, r * 1.08f, r * 1.08f, 0.0f, start, angle, true);
        g.setColour (Pal::blue.withAlpha (s.isMouseOverOrDragging() ? 1.0f : 0.8f));
        g.strokePath (arc, PathStrokeType (3.0f * uiScale, PathStrokeType::curved, PathStrokeType::rounded));
    }
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillEllipse (c.x - r, c.y - r + 2.0f * uiScale, r * 2, r * 2);
    g.setGradientFill (ColourGradient (Pal::knobTop, c.x, c.y - r, Pal::knobBottom, c.x, c.y + r, false));
    g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    g.setColour (Colours::white.withAlpha (0.12f));
    g.drawEllipse (c.x - r + 0.5f, c.y - r + 0.5f, r * 2 - 1, r * 2 - 1, 1.0f);
    const float ri = r * 0.82f;
    g.setColour (Colour (0xff131c26));
    g.fillEllipse (c.x - ri, c.y - ri, ri * 2, ri * 2);
    g.setColour (Pal::text);
    g.setFont (uiFont (r * 0.32f, true));
    g.drawText (s.getTextFromValue (s.getValue()), Rectangle<float> (c.x - ri, c.y - r * 0.2f, ri * 2, r * 0.4f), Justification::centred);

    const auto p1 = c.getPointOnCircumference (r * 0.86f, angle);
    const auto p2 = c.getPointOnCircumference (r * 0.97f, angle);
    g.setColour (Colours::white);
    g.drawLine ({ p1, p2 }, 3.0f * uiScale);
}

void ProRLook::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider& s)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float cy = b.getCentreY();
    const float th = 4.0f * uiScale;
    const float alpha = s.isEnabled() ? 1.0f : 0.35f;
    g.setColour (Pal::faint.withAlpha (alpha));
    g.fillRoundedRectangle (b.getX(), cy - th * 0.5f, b.getWidth(), th, th * 0.5f);
    g.setColour (Pal::blue.withAlpha ((s.isMouseOverOrDragging() ? 1.0f : 0.8f) * alpha));
    g.fillRoundedRectangle (b.getX(), cy - th * 0.5f, pos - b.getX(), th, th * 0.5f);
    const float tw = 10.0f * uiScale, tH = 18.0f * uiScale;
    g.setColour (Colours::black.withAlpha (0.5f * alpha));
    g.fillRoundedRectangle (pos - tw * 0.5f, cy - tH * 0.5f + 1.5f, tw, tH, tw * 0.5f);
    g.setColour (Pal::gold.withAlpha (alpha));
    g.fillRoundedRectangle (pos - tw * 0.5f, cy - tH * 0.5f, tw, tH, tw * 0.5f);
}

//==============================================================================
Knob::Knob (DuckDeckProcessor& p, const String& paramId, const String& t) : title (t)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
    slider.setMouseDragSensitivity (260);
    addAndMakeVisible (slider);
    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, paramId, slider);
    if (auto* param = p.apvts.getParameter (paramId))
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    slider.addListener (this);
}

Knob::~Knob() { slider.removeListener (this); }

void Knob::resized()
{
    auto b = getLocalBounds();
    b.removeFromBottom (jmax (14, getHeight() / 8));
    slider.setBounds (b);
}

void Knob::paint (Graphics& g)
{
    const int labelH = jmax (14, getHeight() / 8);
    g.setColour (Pal::text);
    g.setFont (uiFont (labelH * 0.8f, true));
    g.drawText (title, getLocalBounds().removeFromBottom (labelH), Justification::centred);
}

//==============================================================================
HSlider::HSlider (DuckDeckProcessor& p, const String& paramId, const String& t) : title (t)
{
    slider.setSliderStyle (Slider::LinearHorizontal);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible (slider);
    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, paramId, slider);
    if (auto* param = p.apvts.getParameter (paramId))
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    slider.addListener (this);
}

HSlider::~HSlider() { slider.removeListener (this); }

void HSlider::resized()
{
    auto b = getLocalBounds();
    b.removeFromTop (getHeight() * 2 / 5);
    slider.setBounds (b);
}

void HSlider::paint (Graphics& g)
{
    auto top = getLocalBounds().removeFromTop (getHeight() * 2 / 5).toFloat();
    const float a = isEnabled() ? 1.0f : 0.4f;
    g.setFont (uiFont (11.0f * uiScale, true));
    g.setColour (Pal::dim.withAlpha (a));
    g.drawText (title, top, Justification::centredLeft);
    g.setColour (Pal::blue.withAlpha (a));
    g.drawText (slider.getTextFromValue (slider.getValue()), top, Justification::centredRight);
}

//==============================================================================
PillRow::PillRow (StringArray l, std::function<int()> gt, std::function<void (int)> st)
    : labels (std::move (l)), get (std::move (gt)), set (std::move (st)) {}

Rectangle<float> PillRow::pillBounds (int i) const
{
    const float gap = 4.0f * uiScale;
    const float w = ((float) getWidth() - gap * (float) (labels.size() - 1)) / (float) labels.size();
    return { (float) i * (w + gap), 0.0f, w, (float) getHeight() };
}

int PillRow::indexAt (Point<float> p) const
{
    for (int i = 0; i < labels.size(); ++i)
        if (pillBounds (i).contains (p)) return i;
    return -1;
}

void PillRow::paint (Graphics& g)
{
    const int lit = get();
    const auto col = accent ? Pal::gold : Pal::blue;
    for (int i = 0; i < labels.size(); ++i)
    {
        auto r = pillBounds (i).reduced (0.5f);
        const bool on = i == lit;
        g.setColour (on ? col : (hover == i ? Colour (0xff1a2633) : Pal::panel));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        if (! on)
        {
            g.setColour (hover == i ? col.withAlpha (0.7f) : Pal::panelEdge);
            g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
        }
        g.setColour (on ? Pal::badge : (hover == i ? Pal::text : Pal::dim));
        g.setFont (uiFont (jmin (12.0f * uiScale, r.getHeight() * 0.5f), true));
        g.drawText (labels[i], r, Justification::centred);
    }
}

void PillRow::mouseDown (const MouseEvent& e)
{
    const int i = indexAt (e.position);
    if (i >= 0) { set (i); shown = -2; refresh(); }
}

void PillRow::mouseMove (const MouseEvent& e)
{
    const int i = indexAt (e.position);
    if (i != hover) { hover = i; repaint(); }
}

//==============================================================================
EnvelopeView::EnvelopeView (DuckDeckProcessor& p) : proc (p) {}

Rectangle<float> EnvelopeView::plot() const
{
    return getLocalBounds().toFloat().reduced (14.0f * uiScale, 12.0f * uiScale).withTrimmedTop (24.0f * uiScale);
}

Rectangle<float> EnvelopeView::resetButton() const
{
    const float s = 24.0f * uiScale;
    auto pl = plot();
    return { pl.getRight() - s - 4.0f * uiScale, pl.getBottom() - s - 4.0f * uiScale, s, s };
}

float EnvelopeView::xFor (float t) const { auto pl = plot(); return pl.getX() + t * pl.getWidth(); }
float EnvelopeView::tFor (float x) const { auto pl = plot(); return (x - pl.getX()) / pl.getWidth(); }
float EnvelopeView::yFor (float v) const { auto pl = plot(); return pl.getBottom() - v * pl.getHeight(); }

EnvelopeView::Hit EnvelopeView::hitZone (Point<float> p) const
{
    if (resetButton().expanded (2.0f).contains (p)) return Hit::reset;
    if (! plot().expanded (6.0f * uiScale, 0).contains (p)) return Hit::none;
    const float x0 = xFor (proc.getParam (ParamIDs::zoneStart)), x1 = xFor (proc.getParam (ParamIDs::zoneEnd));
    const float tol = 7.0f * uiScale;
    if (std::abs (p.x - x0) <= tol && std::abs (p.x - x0) <= std::abs (p.x - x1)) return Hit::left;
    if (std::abs (p.x - x1) <= tol) return Hit::right;
    if (p.x > x0 && p.x < x1) return Hit::move;
    return Hit::none;
}

void EnvelopeView::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Pal::graphBg);
    g.fillRoundedRectangle (r, 8.0f * uiScale);
    g.setColour (drawMode ? Pal::gold.withAlpha (0.8f) : Pal::panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f * uiScale, drawMode ? 1.6f * uiScale : 1.0f);

    const auto pl = plot();
    const auto mode = (TriggerMode) proc.getChoice (ParamIDs::trigger);
    const int shape = proc.getChoice (ParamIDs::shape);
    const float zs = proc.getParam (ParamIDs::zoneStart), ze = proc.getParam (ParamIDs::zoneEnd);
    const float mix = proc.getParam (ParamIDs::mix);
    float za, zb;
    proc.shapeZone (shape, za, zb);

    // grid
    for (int i = 1; i < 4; ++i)
    {
        g.setColour (Pal::faint.withAlpha (0.35f));
        g.drawVerticalLine ((int) xFor (i * 0.25f), pl.getY(), pl.getBottom());
    }
    g.setColour (Pal::faint.withAlpha (0.6f));
    g.drawHorizontalLine ((int) yFor (0.5f), pl.getX(), pl.getRight());
    g.setColour (Pal::dim.withAlpha (0.7f));
    g.setFont (uiFont (9.5f * uiScale, true));
    g.drawText ("-6 dB", Rectangle<float> (pl.getX() + 4, yFor (0.5f) - 13 * uiScale, 50 * uiScale, 11 * uiScale), Justification::centredLeft);

    // kick view: the track's own signal (blue) and the sidechain (gold) over the last cycle
    {
        const int nb = DuckDeckProcessor::numBuckets;
        const float bw = pl.getWidth() / (float) nb;
        for (int b = 0; b < nb; ++b)
        {
            const float x = pl.getX() + b * bw;
            const float iv = jmin (1.0f, proc.inWave[(size_t) b].load (std::memory_order_relaxed));
            if (iv > 0.002f)
            {
                g.setColour (Pal::blue.withAlpha (0.16f));
                const float hh = iv * pl.getHeight() * 0.5f;
                g.fillRect (x, pl.getCentreY() - hh, bw + 0.6f, hh * 2.0f);
            }
            if (mode == TriggerMode::audio)
            {
                const float sv = jmin (1.0f, proc.scWave[(size_t) b].load (std::memory_order_relaxed));
                if (sv > 0.002f)
                {
                    g.setColour (Pal::gold.withAlpha (0.22f));
                    const float hh = sv * pl.getHeight() * 0.5f;
                    g.fillRect (x, pl.getCentreY() - hh, bw + 0.6f, hh * 2.0f);
                }
            }
        }
    }

    // the zone you can drag
    if (! drawMode)
    {
        const float x0 = xFor (zs), x1 = xFor (ze);
        const bool active = drag != Hit::none;
        const bool over = hover == Hit::move || hover == Hit::left || hover == Hit::right;
        auto zr = Rectangle<float> (x0, pl.getY(), x1 - x0, pl.getHeight());
        g.setColour (Pal::blue.withAlpha (active ? 0.2f : (over ? 0.14f : 0.06f)));
        g.fillRect (zr);
        const float dash[] = { 3.0f * uiScale, 3.0f * uiScale };
        for (auto [x, which] : { std::pair<float, Hit> { x0, Hit::left }, { x1, Hit::right } })
        {
            const bool hot = hover == which || drag == which || drag == Hit::move || hover == Hit::move;
            g.setColour ((hot ? Pal::gold : Pal::blue).withAlpha (hot ? 0.95f : 0.35f));
            g.drawDashedLine (Line<float> (x, pl.getY(), x, pl.getBottom()), dash, 2, (hover == which || drag == which ? 2.0f : 1.2f) * uiScale);
            if (over || active)
            {
                const float hw = 5.0f * uiScale, hh = 22.0f * uiScale;
                g.setColour ((hover == which || drag == which) ? Pal::gold : Pal::dim);
                g.fillRoundedRectangle (x - hw * 0.5f, pl.getCentreY() - hh * 0.5f, hw, hh, hw * 0.5f);
            }
        }
        if (over || active)
        {
            g.setColour (Pal::text.withAlpha (0.8f));
            g.setFont (uiFont (10.5f * uiScale, true));
            const String txt = (hover == Hit::left || hover == Hit::right || drag == Hit::left || drag == Hit::right)
                                   ? "STRETCH" : "DRAG LEFT / RIGHT";
            g.drawFittedText (txt, zr.removeFromBottom (18 * uiScale).toNearestInt(), Justification::centred, 1, 0.7f);
        }
    }

    // the curve
    Path curve, fill, real;
    const int steps = jmax (64, (int) pl.getWidth());
    for (int i = 0; i <= steps; ++i)
    {
        const float t = (float) i / (float) steps;
        const float u = drawMode ? t : shapes::warp (t, zs, ze, za, zb);
        const float v = proc.rawShapeValue (shape, u);
        const Point<float> pt (xFor (t), yFor (v));
        const Point<float> pr (xFor (t), yFor (1.0f - mix * (1.0f - v)));
        if (i == 0) { curve.startNewSubPath (pt); real.startNewSubPath (pr); } else { curve.lineTo (pt); real.lineTo (pr); }
    }
    fill = curve;
    fill.lineTo (pl.getRight(), pl.getBottom());
    fill.lineTo (pl.getX(), pl.getBottom());
    fill.closeSubPath();
    g.setGradientFill (ColourGradient (Pal::blue.withAlpha (0.22f), 0, pl.getY(), Pal::blue.withAlpha (0.02f), 0, pl.getBottom(), false));
    g.fillPath (fill);
    if (mix < 0.995f)
    {
        Path dashed;
        const float dl[] = { 4.0f * uiScale, 3.0f * uiScale };
        PathStrokeType (1.2f * uiScale).createDashedStroke (dashed, real, dl, 2);
        g.setColour (Pal::dim.withAlpha (0.8f));
        g.fillPath (dashed);
    }
    g.setColour (drawMode ? Pal::gold : Pal::blue);
    g.strokePath (curve, PathStrokeType (2.6f * uiScale, PathStrokeType::curved, PathStrokeType::rounded));

    // playhead
    const float pp = proc.playPos.load();
    if (pp >= 0.0f)
    {
        const float x = xFor (pp);
        g.setColour (Colours::white.withAlpha (0.35f));
        g.drawVerticalLine ((int) x, pl.getY(), pl.getBottom());
        const float y = yFor (proc.liveGain.load());
        g.setColour (Pal::gold);
        g.fillEllipse (x - 4.5f * uiScale, y - 4.5f * uiScale, 9 * uiScale, 9 * uiScale);
    }

    // labels
    auto labelRow = Rectangle<float> (pl.getX(), 8.0f * uiScale, pl.getWidth(), 20.0f * uiScale);
    const auto nameFont = uiFont (11.5f * uiScale, true);
    const String name = DuckDeckProcessor::shapeName (shape).toUpperCase();
    g.setFont (nameFont);
    g.setColour (Pal::text.withAlpha (0.85f));
    g.drawText (name, labelRow, Justification::centredLeft);
    labelRow.removeFromLeft (GlyphArrangement::getStringWidth (nameFont, name) + 16.0f * uiScale);

    String status;
    if (drawMode) status = "DRAW MODE: click and drag to draw your shape";
    else if (mode == TriggerMode::sync && ! proc.transportPlaying.load()) status = "Press play: Sync follows REAPER's playback";
    else if (mode == TriggerMode::midi && pp < 0.0f) status = "Waiting for MIDI notes on this track";
    else if (mode == TriggerMode::audio && proc.scLevel.load() < 1.0e-5f)
        status = "No sidechain signal: send your kick to this track's channels 3/4";
    if (status.isNotEmpty())
    {
        g.setColour ((drawMode ? Pal::gold : Pal::dim).withAlpha (0.95f));
        g.setFont (uiFont (11.0f * uiScale, true));
        g.drawText (status, labelRow, Justification::centredLeft);
    }

    // reset button
    if (! drawMode)
    {
        auto rb = resetButton();
        g.setColour (hover == Hit::reset ? Colour (0xff1a2633) : Pal::panel);
        g.fillRoundedRectangle (rb, 5.0f * uiScale);
        g.setColour (hover == Hit::reset ? Pal::blue : Pal::panelEdge);
        g.drawRoundedRectangle (rb, 5.0f * uiScale, 1.0f);
        const auto c = rb.getCentre();
        const float rr = rb.getWidth() * 0.28f;
        Path arc;
        arc.addCentredArc (c.x, c.y, rr, rr, 0.0f, 0.9f, MathConstants<float>::twoPi * 0.95f, true);
        g.setColour (hover == Hit::reset ? Pal::text : Pal::dim);
        g.strokePath (arc, PathStrokeType (1.6f * uiScale));
        const auto tip = c.getPointOnCircumference (rr, 0.9f);
        Path head;
        head.addTriangle (tip.x - 3.5f * uiScale, tip.y - 2.5f * uiScale, tip.x + 2.5f * uiScale, tip.y - 3.0f * uiScale, tip.x, tip.y + 3.0f * uiScale);
        g.fillPath (head);
    }
}

void EnvelopeView::mouseMove (const MouseEvent& e)
{
    const Hit h = drawMode ? Hit::none : hitZone (e.position);
    if (h != hover) { hover = h; repaint(); }
    if (drawMode) setMouseCursor (MouseCursor::CrosshairCursor);
    else if (h == Hit::left || h == Hit::right) setMouseCursor (MouseCursor::LeftRightResizeCursor);
    else if (h == Hit::move) setMouseCursor (MouseCursor::DraggingHandCursor);
    else if (h == Hit::reset) setMouseCursor (MouseCursor::PointingHandCursor);
    else setMouseCursor (MouseCursor::NormalCursor);
}

void EnvelopeView::mouseExit (const MouseEvent&)
{
    if (drag == Hit::none) { hover = Hit::none; repaint(); }
}

void EnvelopeView::drawAt (Point<float> p)
{
    const int shape = proc.getChoice (ParamIDs::shape);
    if (! DuckDeckProcessor::isCustom (shape)) return;
    const int slot = shape - shapes::numPresets;
    auto pl = plot();
    auto toIdx = [&] (float x) { return jlimit (0, shapes::N - 1, roundToInt (tFor (x) * (shapes::N - 1))); };
    auto toVal = [&] (float y) { return jlimit (0.0f, 1.0f, (pl.getBottom() - y) / pl.getHeight()); };
    const int i0 = toIdx (lastDraw.x), i1 = toIdx (p.x);
    const float v0 = toVal (lastDraw.y), v1 = toVal (p.y);
    if (i0 == i1) proc.setCustom (slot, i1, v1);
    else
    {
        const int step = i1 > i0 ? 1 : -1;
        for (int i = i0; i != i1 + step; i += step)
            proc.setCustom (slot, i, v0 + (v1 - v0) * (float) (i - i0) / (float) (i1 - i0));
    }
    lastDraw = p;
    repaint();
}

void EnvelopeView::mouseDown (const MouseEvent& e)
{
    if (drawMode)
    {
        drawing = true;
        lastDraw = e.position;
        drawAt (e.position);
        return;
    }
    const Hit h = hitZone (e.position);
    if (h == Hit::reset) { proc.resetZone(); repaint(); return; }
    if (h == Hit::none) return;
    drag = h;
    grabT = tFor (e.position.x);
    startZs = proc.getParam (ParamIDs::zoneStart);
    startZe = proc.getParam (ParamIDs::zoneEnd);
    proc.beginGesture (ParamIDs::zoneStart);
    proc.beginGesture (ParamIDs::zoneEnd);
    repaint();
}

void EnvelopeView::mouseDrag (const MouseEvent& e)
{
    if (drawing) { drawAt (e.position); return; }
    if (drag == Hit::none) return;
    float dt = tFor (e.position.x) - grabT;
    if (e.mods.isShiftDown()) dt *= 0.25f;   // fine adjust
    const float minW = shapes::minZone;
    float zs = startZs, ze = startZe;
    if (drag == Hit::move)
    {
        const float w = startZe - startZs;
        zs = jlimit (0.0f, 1.0f - w, startZs + dt);
        ze = zs + w;
    }
    else if (drag == Hit::left)  zs = jlimit (0.0f, startZe - minW, startZs + dt);
    else if (drag == Hit::right) ze = jlimit (startZs + minW, 1.0f, startZe + dt);
    proc.setParam (ParamIDs::zoneStart, zs);
    proc.setParam (ParamIDs::zoneEnd, ze);
    repaint();
}

void EnvelopeView::mouseUp (const MouseEvent& e)
{
    if (drawing)
    {
        drawing = false;
        const int shape = proc.getChoice (ParamIDs::shape);
        if (DuckDeckProcessor::isCustom (shape)) proc.finishCustomEdit (shape - shapes::numPresets);
        repaint();
        return;
    }
    if (drag != Hit::none)
    {
        proc.endGesture (ParamIDs::zoneStart);
        proc.endGesture (ParamIDs::zoneEnd);
        drag = Hit::none;
        mouseMove (e);
    }
}

void EnvelopeView::mouseDoubleClick (const MouseEvent& e)
{
    if (! drawMode && hitZone (e.position) != Hit::none) { proc.resetZone(); repaint(); }
}

//==============================================================================
ShapeGrid::ShapeGrid (DuckDeckProcessor& p) : proc (p) {}

Rectangle<float> ShapeGrid::cell (int s) const
{
    const float gap = 5.0f * uiScale, groupGap = 16.0f * uiScale;
    const float w = ((float) getWidth() - gap * 8.0f - groupGap) / 10.0f;
    const float h = ((float) getHeight() - gap) / 2.0f;
    int col, row;
    float extra = 0.0f;
    if (s < shapes::numPresets) { col = s % 8; row = s / 8; }
    else { const int k = s - shapes::numPresets; col = 8 + k % 2; row = k / 2; extra = groupGap - gap; }
    return { (float) col * (w + gap) + extra, (float) row * (h + gap), w, h };
}

int ShapeGrid::shapeAt (Point<float> p) const
{
    for (int s = 0; s < shapes::total; ++s)
        if (cell (s).contains (p)) return s;
    return -1;
}

void ShapeGrid::paint (Graphics& g)
{
    const int sel = proc.getChoice (ParamIDs::shape);
    for (int s = 0; s < shapes::total; ++s)
    {
        auto r = cell (s);
        const bool on = s == sel, custom = DuckDeckProcessor::isCustom (s);
        const auto accent = custom ? Pal::gold : Pal::blue;
        g.setColour (on ? accent : (hover == s ? Colour (0xff1a2633) : Pal::panel));
        g.fillRoundedRectangle (r, 5.0f * uiScale);
        if (! on)
        {
            g.setColour (hover == s ? accent.withAlpha (0.7f) : (custom ? Pal::gold.withAlpha (0.3f) : Pal::panelEdge));
            g.drawRoundedRectangle (r.reduced (0.5f), 5.0f * uiScale, 1.0f);
        }
        auto inner = r.reduced (r.getWidth() * 0.16f, r.getHeight() * 0.22f);
        Path p;
        for (int i = 0; i <= 40; ++i)
        {
            const float u = (float) i / 40.0f;
            const Point<float> pt (inner.getX() + u * inner.getWidth(), inner.getBottom() - proc.rawShapeValue (s, u) * inner.getHeight());
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        g.setColour (on ? Pal::badge : (hover == s ? Pal::text : Pal::dim));
        g.strokePath (p, PathStrokeType (1.6f * uiScale, PathStrokeType::curved, PathStrokeType::rounded));
        if (custom)
        {
            g.setFont (uiFont (9.0f * uiScale, true));
            g.setColour (on ? Pal::badge : Pal::gold.withAlpha (0.8f));
            g.drawText (String (s - shapes::numPresets + 1), r.reduced (4.0f * uiScale, 2.0f * uiScale), Justification::topLeft);
        }
    }
}

void ShapeGrid::mouseMove (const MouseEvent& e)
{
    const int s = shapeAt (e.position);
    if (s != hover)
    {
        hover = s;
        String tip;
        if (s >= 0)
            tip = DuckDeckProcessor::isCustom (s) ? DuckDeckProcessor::shapeName (s) + " (right-click to copy a curve here)"
                                                  : DuckDeckProcessor::shapeName (s);
        setTooltip (tip);
        repaint();
    }
}

void ShapeGrid::mouseDown (const MouseEvent& e)
{
    const int s = shapeAt (e.position);
    if (s < 0) return;
    if (e.mods.isPopupMenu())
    {
        if (! DuckDeckProcessor::isCustom (s)) return;
        const int slot = s - shapes::numPresets;
        PopupMenu m;
        m.addItem (1, "Copy the current curve here");
        m.addItem (2, "Reset this slot");
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMousePosition(),
                         [safe = Component::SafePointer<ShapeGrid> (this), slot, s] (int r)
                         {
                             if (safe == nullptr || r == 0) return;
                             auto& pr = safe->proc;
                             if (r == 1) pr.bakeIntoCustom (slot); else pr.resetCustom (slot);
                             pr.selectShape (s);
                             if (safe->onShapeChosen) safe->onShapeChosen();
                             safe->repaint();
                         });
        return;
    }
    proc.selectShape (s);
    if (onShapeChosen) onShapeChosen();
    repaint();
}

//==============================================================================
static std::function<int()> choiceGetter (DuckDeckProcessor& p, const String& id) { return [&p, id] { return p.getChoice (id); }; }
static std::function<void (int)> choiceSetter (DuckDeckProcessor& p, const String& id) { return [&p, id] (int i) { p.setParamAsGesture (id, (float) i); }; }
static std::function<int()> boolGetter (DuckDeckProcessor& p, const String& id) { return [&p, id] { return p.getParam (id) > 0.5f ? 0 : -1; }; }
static std::function<void (int)> boolToggler (DuckDeckProcessor& p, const String& id)
{ return [&p, id] (int) { p.setParamAsGesture (id, p.getParam (id) > 0.5f ? 0.0f : 1.0f); }; }

DuckDeckEditor::DuckDeckEditor (DuckDeckProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      mix (p, ParamIDs::mix, "MIX"),
      bandFreq (p, ParamIDs::bandFreq, "DUCK BELOW"),
      lengthMs (p, ParamIDs::lengthMs, "LENGTH"),
      threshold (p, ParamIDs::threshold, "THRESHOLD"),
      division ({ "1/16", "1/8", "1/4", "1/2", "1/1" }, choiceGetter (p, ParamIDs::division), choiceSetter (p, ParamIDs::division)),
      feel ({ "STRAIGHT", "DOTTED", "TRIPLET" }, choiceGetter (p, ParamIDs::feel), choiceSetter (p, ParamIDs::feel)),
      trigger ({ "SYNC", "MIDI", "AUDIO" }, choiceGetter (p, ParamIDs::trigger), choiceSetter (p, ParamIDs::trigger)),
      band ({ "BAND" }, boolGetter (p, ParamIDs::band), boolToggler (p, ParamIDs::band)),
      listen ({ "LISTEN" }, boolGetter (p, ParamIDs::listen), boolToggler (p, ParamIDs::listen)),
      lengthMode ({ "TEMPO", "MS" }, choiceGetter (p, ParamIDs::lengthMode), choiceSetter (p, ParamIDs::lengthMode)),
      drawPills ({ "DRAW", "SMOOTH", "RESET" }, [this] { return envelope.drawMode ? 0 : -1; },
                 [this] (int i)
                 {
                     const int shape = proc.getChoice (ParamIDs::shape);
                     if (! DuckDeckProcessor::isCustom (shape)) return;
                     const int slot = shape - shapes::numPresets;
                     if (i == 0)
                     {
                         if (! envelope.drawMode)
                         {
                             // keep what you see: bake the current zone into the drawing first
                             proc.bakeIntoCustom (slot);
                             proc.finishCustomEdit (slot);
                         }
                         envelope.drawMode = ! envelope.drawMode;
                     }
                     else if (i == 1) proc.smoothCustom (slot);
                     else { proc.resetCustom (slot); proc.finishCustomEdit (slot); }
                     envelope.repaint(); grid.repaint();
                 }),
      presetPills ({ "SAVE", "LOAD" }, [] { return -1; }, [this] (int i) { i == 0 ? savePreset() : loadPreset(); }),
      envelope (p), grid (p)
{
    setLookAndFeel (&look);
    for (auto* c : std::initializer_list<Component*> { &mix, &bandFreq, &lengthMs, &threshold, &division, &feel, &trigger, &band,
                                                       &listen, &lengthMode, &envelope, &grid, &drawPills, &presetPills })
        addAndMakeVisible (c);
    listen.accent = true;
    drawPills.accent = true;

    division.setTooltip ("Length of one duck. In Sync mode it repeats on this grid.");
    trigger.setTooltip ("SYNC: follows REAPER's playback  |  MIDI: every note triggers it  |  AUDIO: the sidechain (channels 3/4) triggers it");
    band.setTooltip ("Only duck the lows, below the DUCK BELOW frequency");
    listen.setTooltip ("Hear only what is being ducked away");
    lengthMode.setTooltip ("MIDI and Audio modes: duck length follows the division (TEMPO) or a fixed time (MS)");
    threshold.slider.setTooltip ("How loud the sidechain must get to trigger a duck");
    presetPills.setTooltip ("Save or load a DuckDeck preset file");
    grid.onShapeChosen = [this] { envelope.drawMode = false; updateVisibility(); envelope.repaint(); };

    tooltipWindow = std::make_unique<TooltipWindow> (this, 600);

    // read the remembered size first: setResizeLimits() triggers resized(), which stores the size
    const int savedW = jlimit (760, 2400, proc.editorWidth), savedH = jlimit (450, 1500, proc.editorHeight);
    setResizable (true, true);
    setResizeLimits (760, 450, 2400, 1500);
    setSize (savedW, savedH);
    updateVisibility();
    startTimerHz (30);
}

DuckDeckEditor::~DuckDeckEditor()
{
    stopTimer();
    tooltipWindow.reset();
    setLookAndFeel (nullptr);
}

void DuckDeckEditor::updateVisibility()
{
    const auto mode = (TriggerMode) proc.getChoice (ParamIDs::trigger);
    const bool notSync = mode != TriggerMode::sync;
    lengthMode.setVisible (notSync);
    lengthMs.setVisible (notSync);
    lengthMs.setEnabled (proc.getChoice (ParamIDs::lengthMode) == 1);
    threshold.setVisible (mode == TriggerMode::audio);
    bandFreq.setEnabled (proc.getParam (ParamIDs::band) > 0.5f);
    const bool custom = DuckDeckProcessor::isCustom (proc.getChoice (ParamIDs::shape));
    drawPills.setVisible (custom);
    if (! custom && envelope.drawMode) envelope.drawMode = false;
}

void DuckDeckEditor::savePreset()
{
    chooser = std::make_unique<FileChooser> ("Save DuckDeck preset", File::getSpecialLocation (File::userDocumentsDirectory), "*.duckdeck");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                          [this] (const FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f == File()) return;
                              if (! f.hasFileExtension ("duckdeck")) f = f.withFileExtension ("duckdeck");
                              proc.savePresetFile (f);
                          });
}

void DuckDeckEditor::loadPreset()
{
    chooser = std::make_unique<FileChooser> ("Load DuckDeck preset", File::getSpecialLocation (File::userDocumentsDirectory), "*.duckdeck");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [this] (const FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f.existsAsFile() && proc.loadPresetFile (f))
                              {
                                  envelope.drawMode = false;
                                  updateVisibility();
                                  repaint();
                              }
                          });
}

void DuckDeckEditor::timerCallback()
{
    for (auto* pr : { &division, &feel, &trigger, &band, &listen, &lengthMode, &drawPills })
        pr->refresh();
    updateVisibility();

    // gain meter: falls instantly, recovers smoothly
    const float g = proc.minGainHold.exchange (1.0f);
    meterGain = jmin (g, meterGain + (1.0f - meterGain) * 0.25f);

    const int tc = proc.triggerCount.load();
    if (tc != lastTriggerCount) { lastTriggerCount = tc; ledFrames = 4; }
    else if (ledFrames > 0) --ledFrames;

    envelope.repaint();
    grid.repaint();
    repaint (meterArea.getUnion (depthArea));
    repaint (optionsArea);
}

void DuckDeckEditor::paint (Graphics& g)
{
    g.setGradientFill (ColourGradient (Pal::bgTop, 0, 0, Pal::bgBottom, 0, (float) getHeight(), false));
    g.fillAll();

    // header
    auto h = headerArea.toFloat().reduced (16 * sc, 0);
    const auto titleFont = uiFont (22.0f * sc, true);
    const float aw = GlyphArrangement::getStringWidth (titleFont, "Duck");
    g.setFont (titleFont);
    g.setColour (Pal::text);
    g.drawText ("Duck", h, Justification::centredLeft);
    g.setColour (Pal::blue);
    g.drawText ("Deck", h.withTrimmedLeft (aw), Justification::centredLeft);
    const float tx = aw + GlyphArrangement::getStringWidth (titleFont, "Deck") + 14 * sc;
    g.setColour (Pal::dim);
    g.setFont (uiFont (11.0f * sc, true));
    g.drawText ("SIDECHAIN DUCKING", h.withTrimmedLeft (tx), Justification::centredLeft);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawHorizontalLine (headerArea.getBottom(), 0.0f, (float) getWidth());

    // depth readout and gain meter
    {
        const int shape = proc.getChoice (ParamIDs::shape);
        float lo = 1.0f;
        for (int i = 0; i <= 64; ++i) lo = jmin (lo, proc.rawShapeValue (shape, (float) i / 64.0f));
        const float deepest = 1.0f - proc.getParam (ParamIDs::mix) * (1.0f - lo);
        auto d = depthArea.toFloat();
        g.setFont (uiFont (11.0f * sc, true));
        g.setColour (Pal::dim);
        g.drawText ("MAX DUCK", d, Justification::centredLeft);
        g.setColour (Pal::blue);
        g.drawText (fmtDb (deepest), d, Justification::centredRight);

        auto m = meterArea.toFloat();
        g.setColour (Pal::panel);
        g.fillRoundedRectangle (m, m.getHeight() * 0.5f);
        const float dbRed = jlimit (0.0f, 40.0f, -Decibels::gainToDecibels (meterGain, -100.0f));
        if (dbRed > 0.05f)
        {
            auto fillR = m.withWidth (m.getWidth() * dbRed / 40.0f);
            g.setColour (Pal::gold);
            g.fillRoundedRectangle (fillR, m.getHeight() * 0.5f);
        }
        g.setColour (Pal::panelEdge);
        g.drawRoundedRectangle (m.reduced (0.5f), m.getHeight() * 0.5f, 1.0f);
        g.setColour (Pal::dim.withAlpha (0.8f));
        g.setFont (uiFont (9.0f * sc, true));
        g.drawText ("DUCKING NOW " + (dbRed > 0.05f ? String (-dbRed, 1) + " dB" : String ("0 dB")),
                    m.translated (0, m.getHeight() + 2 * sc).withHeight (12 * sc), Justification::centredLeft);
    }

    // options row status text
    {
        const auto mode = (TriggerMode) proc.getChoice (ParamIDs::trigger);
        g.setFont (uiFont (11.0f * sc, true));
        g.setColour (Pal::dim);
        const auto divName = proc.apvts.getParameter (ParamIDs::division)->getCurrentValueAsText();
        const auto feelName = proc.getChoice (ParamIDs::feel) == 0 ? String() : " " + proc.apvts.getParameter (ParamIDs::feel)->getCurrentValueAsText().toLowerCase();
        if (mode == TriggerMode::sync)
            g.drawText ("SYNC: ducks on every " + divName + feelName + " while REAPER plays", optionsArea.toFloat(), Justification::centredLeft);
        else if (mode == TriggerMode::midi)
            g.drawText ("Every MIDI note triggers a duck", statusArea.toFloat(), Justification::centredRight);
        else
        {
            auto led = ledArea.toFloat();
            const bool lit = ledFrames > 0;
            g.setColour (lit ? Pal::gold : Pal::faint);
            g.fillEllipse (led);
            if (lit)
            {
                g.setColour (Pal::gold.withAlpha (0.3f));
                g.fillEllipse (led.expanded (3 * sc));
            }
        }
    }
}

void DuckDeckEditor::resized()
{
    proc.editorWidth = getWidth();
    proc.editorHeight = getHeight();
    sc = jmin (getWidth() / 980.0f, getHeight() / 580.0f);
    look.uiScale = sc;
    envelope.uiScale = sc; grid.uiScale = sc;
    for (auto* pr : { &division, &feel, &trigger, &band, &listen, &lengthMode, &drawPills, &presetPills }) pr->uiScale = sc;
    for (auto* hs : { &bandFreq, &lengthMs, &threshold }) hs->uiScale = sc;
    auto S = [this] (float v) { return roundToInt (v * sc); };

    auto r = getLocalBounds();
    headerArea = r.removeFromTop (S (46));
    presetPills.setBounds (headerArea.reduced (S (14), S (10)).removeFromRight (S (150)));

    auto body = r.reduced (S (14), S (12));

    // left column
    auto left = body.removeFromLeft (S (220));
    mix.setBounds (left.removeFromTop (S (200)));
    left.removeFromTop (S (6));
    depthArea = left.removeFromTop (S (18));
    left.removeFromTop (S (4));
    meterArea = left.removeFromTop (S (10));
    left.removeFromTop (S (34));
    band.setBounds (left.removeFromTop (S (26)).removeFromLeft (S (90)));
    left.removeFromTop (S (8));
    bandFreq.setBounds (left.removeFromTop (S (40)));
    left.removeFromTop (S (18));
    listen.setBounds (left.removeFromTop (S (26)).removeFromLeft (S (110)));

    body.removeFromLeft (S (18));

    // right side
    auto top = body.removeFromTop (S (30));
    division.setBounds (top.removeFromLeft (S (250)));
    top.removeFromLeft (S (10));
    feel.setBounds (top.removeFromLeft (S (240)));
    trigger.setBounds (top.removeFromRight (S (200)));

    body.removeFromTop (S (10));
    grid.setBounds (body.removeFromBottom (S (92)));
    body.removeFromBottom (S (10));
    optionsArea = body.removeFromBottom (S (40));
    {
        auto o = optionsArea;
        lengthMode.setBounds (o.removeFromLeft (S (120)).withSizeKeepingCentre (S (120), S (26)));
        o.removeFromLeft (S (14));
        lengthMs.setBounds (o.removeFromLeft (S (200)));
        o.removeFromLeft (S (24));
        statusArea = o;
        threshold.setBounds (o.removeFromLeft (S (200)));
        o.removeFromLeft (S (10));
        ledArea = o.removeFromLeft (S (10)).withSizeKeepingCentre (S (10), S (10)).translated (0, S (6));
    }
    body.removeFromBottom (S (10));
    envelope.setBounds (body);
    drawPills.setBounds (body.getRight() - S (14) - S (220), body.getY() + S (7), S (220), S (22));
}
