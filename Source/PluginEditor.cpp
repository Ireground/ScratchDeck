#include "PluginEditor.h"

using namespace juce;

Font uiFont (float h, bool bold)
{
    auto o = FontOptions (h);
    return Font (bold ? o.withStyle ("Bold") : o);
}

// min/max of the record between two absolute positions (display only)
static void minMaxBetween (const ScratchDeckProcessor& p, double t0, double t1, float& lo, float& hi)
{
    const auto a = (int64_t) std::floor (t0);
    const auto b = jmax (a + 1, (int64_t) std::floor (t1));
    const int64_t step = jmax ((int64_t) 1, (b - a) / 24);
    lo = hi = p.sampleAt (a);
    for (int64_t k = a + step; k < b; k += step)
    {
        const float s = p.sampleAt (k);
        lo = jmin (lo, s); hi = jmax (hi, s);
    }
}

static String lengthText (double samples, double fs)
{
    const double ms = samples / fs * 1000.0;
    return ms >= 1000.0 ? String (ms / 1000.0, 2) + " s" : String (roundToInt (ms)) + " ms";
}

//==============================================================================
ProRLook::ProRLook()
{
    setColour (PopupMenu::backgroundColourId, Pal::panel);
    setColour (PopupMenu::textColourId, Pal::text);
    setColour (PopupMenu::highlightedBackgroundColourId, Pal::blue.withAlpha (0.35f));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (ComboBox::textColourId, Pal::text);
    setColour (ComboBox::backgroundColourId, Pal::panel);
    setColour (ComboBox::outlineColourId, Pal::panelEdge);
    setColour (ComboBox::arrowColourId, Pal::dim);
}

void ProRLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& s)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f * 0.74f;
    const auto c = b.getCentre();
    const float angle = start + pos * (end - start);

    g.setColour (Pal::faint);
    for (int i = 0; i < 11; ++i)
    {
        const float a = start + (float) i / 10.0f * (end - start);
        const auto p = c.getPointOnCircumference (r * 1.2f, a);
        g.fillEllipse (p.x - 1.2f * uiScale, p.y - 1.2f * uiScale, 2.4f * uiScale, 2.4f * uiScale);
    }

    {
        Path arc;
        arc.addCentredArc (c.x, c.y, r * 1.08f, r * 1.08f, 0.0f, start, angle, true);
        g.setColour (Pal::blue.withAlpha (s.isMouseOverOrDragging() ? 1.0f : 0.75f));
        g.strokePath (arc, PathStrokeType (2.0f * uiScale, PathStrokeType::curved, PathStrokeType::rounded));
    }

    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillEllipse (c.x - r, c.y - r + 2.0f * uiScale, r * 2, r * 2);
    g.setGradientFill (ColourGradient (Pal::knobTop, c.x, c.y - r, Pal::knobBottom, c.x, c.y + r, false));
    g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    g.setColour (Colours::white.withAlpha (0.12f));
    g.drawEllipse (c.x - r + 0.5f, c.y - r + 0.5f, r * 2 - 1, r * 2 - 1, 1.0f);

    const auto p1 = c.getPointOnCircumference (r * 0.3f, angle);
    const auto p2 = c.getPointOnCircumference (r * 0.95f, angle);
    g.setColour (Colours::white);
    g.drawLine ({ p1, p2 }, 2.4f * uiScale);
}

void ProRLook::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.isMouseOver (true) ? Colour (0xff1a2633) : Pal::panel);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (box.isMouseOver (true) ? Pal::blue.withAlpha (0.7f) : Pal::panelEdge);
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    Path arrow;
    const float ax = (float) w - 16.0f * uiScale, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4 * uiScale, ay - 2 * uiScale, ax + 4 * uiScale, ay - 2 * uiScale, ax, ay + 3 * uiScale);
    g.setColour (Pal::dim);
    g.fillPath (arrow);
}

Font ProRLook::getComboBoxFont (ComboBox&) { return uiFont (13.0f * uiScale, true); }
Font ProRLook::getPopupMenuFont() { return uiFont (14.0f * uiScale); }
void ProRLook::positionComboBoxText (ComboBox& box, Label& l)
{
    l.setBounds ((int) (12 * uiScale), 0, box.getWidth() - (int) (30 * uiScale), box.getHeight());
    l.setFont (getComboBoxFont (box));
}

//==============================================================================
Knob::Knob (ScratchDeckProcessor& p, const String& paramId, const String& t) : title (t)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
    slider.setMouseDragSensitivity (200);
    addAndMakeVisible (slider);
    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, paramId, slider);
    if (auto* param = p.apvts.getParameter (paramId))
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    slider.addListener (this);
    slider.addMouseListener (this, false);
}

Knob::~Knob() { slider.removeListener (this); }

void Knob::resized()
{
    auto b = getLocalBounds();
    b.removeFromBottom (jmax (14, getHeight() / 5));
    slider.setBounds (b);
}

void Knob::paint (Graphics& g)
{
    const int labelH = jmax (14, getHeight() / 5);
    auto lab = getLocalBounds().removeFromBottom (labelH).toFloat();
    const float fh = jmin (labelH * 0.62f, getWidth() / 9.0f);
    const bool active = slider.isMouseOverOrDragging() && isEnabled();
    g.setColour (active ? Pal::blue : (isEnabled() ? Pal::text : Pal::faint));
    g.setFont (uiFont (fh, true));
    g.drawText (active ? slider.getTextFromValue (slider.getValue()) : title, lab, Justification::centred);
}

//==============================================================================
HoldButton::HoldButton (ScratchDeckProcessor& p, const String& paramId, const String& l, Colour a)
    : proc (p), id (paramId), label (l), accent (a)
{
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void HoldButton::mouseDown (const MouseEvent& e)
{
    if (! e.mods.isLeftButtonDown() || held) return;
    held = true;
    proc.beginGesture (id);
    proc.setParam (id, 1.0f);
    repaint();
}

void HoldButton::mouseUp (const MouseEvent&)
{
    if (! held) return;
    held = false;
    proc.setParam (id, 0.0f);
    proc.endGesture (id);
    repaint();
}

void HoldButton::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = lit || held;
    const bool over = isMouseOver();
    g.setColour (on ? accent.withAlpha (0.85f) : (over ? Colour (0xff1a2633) : Pal::panel));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (on ? accent : (over ? accent.withAlpha (0.7f) : Pal::panelEdge));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.2f);
    g.setColour (on ? Pal::badge : Pal::text);
    g.setFont (uiFont (13.0f * uiScale, true));
    if (waveIcon < 0)
    {
        g.drawText (label, r, Justification::centred);
        return;
    }
    // wave icon on the left, label on the right
    auto icon = r.reduced (r.getHeight() * 0.5f, r.getHeight() * 0.22f).removeFromLeft (r.getHeight() * 1.6f);
    Path wave;
    const int steps = 64;
    for (int i = 0; i <= steps; ++i)
    {
        const double ph = std::fmod ((double) i / steps * 2.0, 1.0);   // two cycles
        double v;
        switch (waveIcon)
        {
            case 1:  v = 1.0 - std::abs (1.0 - 2.0 * ph); break;
            case 2:  v = ph < 0.85 ? ph / 0.85 : (1.0 - ph) / 0.15; break;
            default: v = 0.5 - 0.5 * std::cos (MathConstants<double>::twoPi * ph);
        }
        const float x = icon.getX() + icon.getWidth() * (float) i / steps;
        const float y = icon.getBottom() - icon.getHeight() * (float) v;
        i == 0 ? wave.startNewSubPath (x, y) : wave.lineTo (x, y);
    }
    g.strokePath (wave, PathStrokeType (2.0f * uiScale, PathStrokeType::curved, PathStrokeType::rounded));
    g.drawText (label, r.withTrimmedLeft (icon.getRight() - r.getX()).withTrimmedRight (r.getHeight() * 0.3f), Justification::centred);
}

//==============================================================================
void Caption::paint (Graphics& g)
{
    g.setColour (Pal::dim);
    g.setFont (uiFont (10.5f * uiScale, true));
    g.drawText (text, getLocalBounds().withTrimmedLeft ((int) (10 * uiScale)), Justification::centredLeft);
}

//==============================================================================
void Overview::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (Pal::panel);
    g.fillRoundedRectangle (b, 8.0f * uiScale);
    g.setColour (Pal::panelEdge);
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f * uiScale, 1.0f);

    auto area = b.reduced (10.0f * uiScale, 6.0f * uiScale);
    auto top = area.removeFromTop (14.0f * uiScale);

    const double fs = proc.currentRate.load();
    const int64_t now = proc.writeCount.load();
    const double range = proc.rangeSamples.load();
    const double win = jlimit (fs * 1.0, (double) jmax ((int64_t) 1000, proc.bufferLength() - 16), range * 8.0);
    const double rp = proc.readPos.load();
    const bool live = proc.isLive.load();

    const float cy = area.getCentreY(), hh = area.getHeight() * 0.5f;
    const double spx = win / area.getWidth();
    const auto xOf = [&] (double t) { return area.getRight() - (float) ((double) now - t) / (float) spx; };

    // shade the part you are behind the track
    const float headX = jlimit (area.getX(), area.getRight(), xOf (rp));
    if (! live)
    {
        g.setColour (Pal::gold.withAlpha (0.08f));
        g.fillRect (Rectangle<float> (headX, area.getY(), area.getRight() - headX, area.getHeight()));
    }

    g.setColour (Pal::blue.withAlpha (0.55f));
    for (float x = area.getX(); x < area.getRight(); x += 1.0f)
    {
        const double t0 = (double) now - (area.getRight() - x) * spx;
        float lo, hi;
        minMaxBetween (proc, t0, t0 + spx, lo, hi);
        g.drawVerticalLine ((int) x, cy - jmin (1.0f, hi) * hh, cy - jmax (-1.0f, lo) * hh + 1.0f);
    }

    g.setColour (Pal::gold);
    g.drawLine (headX, area.getY(), headX, area.getBottom(), 2.0f * uiScale);

    g.setFont (uiFont (10.5f * uiScale, true));
    g.setColour (Pal::dim);
    g.drawText ("RECORD  -  LAST " + lengthText (win, fs).toUpperCase(), top, Justification::centredLeft);
    if (live)
    {
        g.setColour (Pal::blue);
        g.drawText ("LIVE", top, Justification::centredRight);
    }
    else
    {
        g.setColour (Pal::gold);
        g.drawText (lengthText ((double) now - 3.0 - rp, fs).toUpperCase() + " BEHIND THE TRACK", top, Justification::centredRight);
    }
}

//==============================================================================
ScratchStrip::ScratchStrip (ScratchDeckProcessor& p) : proc (p)
{
    setMouseCursor (MouseCursor::DraggingHandCursor);
}

Rectangle<float> ScratchStrip::surface() const
{
    return getLocalBounds().toFloat().reduced (14.0f * uiScale, 30.0f * uiScale);
}

float ScratchStrip::xToPos (float x) const
{
    auto s = surface();
    return jlimit (0.0f, 1.0f, (x - s.getX()) / s.getWidth());
}

void ScratchStrip::setLeft (bool down, float x)
{
    if (down == leftHeld) return;
    leftHeld = down;
    if (down)
    {
        proc.beginGesture (ParamIDs::platter);
        proc.setParam (ParamIDs::platter, xToPos (x));   // position first, so the hand lands where you clicked
        proc.beginGesture (ParamIDs::touch);
        proc.setParam (ParamIDs::touch, 1.0f);
        proc.endGesture (ParamIDs::touch);
    }
    else
    {
        proc.beginGesture (ParamIDs::touch);
        proc.setParam (ParamIDs::touch, 0.0f);
        proc.endGesture (ParamIDs::touch);
        proc.endGesture (ParamIDs::platter);
    }
    repaint();
}

void ScratchStrip::setRight (bool down)
{
    if (down == rightHeld) return;
    rightHeld = down;
    proc.beginGesture (ParamIDs::cut);
    proc.setParam (ParamIDs::cut, down ? 1.0f : 0.0f);
    proc.endGesture (ParamIDs::cut);
    repaint();
}

void ScratchStrip::handle (const MouseEvent& e, bool isUp)
{
    // JUCE turns a second button press into an up + down pair. On an "up" we ask which buttons are
    // really still held, so the left-hand scratch keeps going while you tap the right button.
    const auto m = isUp ? ModifierKeys::getCurrentModifiersRealtime() : e.mods;
    setLeft (m.isLeftButtonDown(), e.position.x);
    setRight (m.isRightButtonDown());
    if (leftHeld)
        proc.setParam (ParamIDs::platter, xToPos (e.position.x));
}

void ScratchStrip::checkButtons()
{
    const auto m = ModifierKeys::getCurrentModifiersRealtime();
    if (leftHeld && ! m.isLeftButtonDown()) setLeft (false, 0.0f);
    if (rightHeld && ! m.isRightButtonDown()) setRight (false);
}

void ScratchStrip::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (Pal::panel);
    g.fillRoundedRectangle (b, 10.0f * uiScale);
    g.setColour (leftHeld ? Pal::gold.withAlpha (0.6f) : Pal::panelEdge);
    g.drawRoundedRectangle (b.reduced (0.5f), 10.0f * uiScale, leftHeld ? 1.6f : 1.0f);

    const auto s = surface();
    const double fs = proc.currentRate.load();
    const int64_t now = proc.writeCount.load();
    const double range = jmax (16.0, proc.rangeSamples.load());
    const double rp = proc.readPos.load();
    const float p = proc.getParam (ParamIDs::platter);
    const bool autoOn = proc.autoActive.load() && ! leftHeld;
    const float xp = jlimit (s.getX(), s.getRight(), s.getX() + (p + (autoOn ? proc.autoFrac.load() : 0.0f)) * s.getWidth());
    const double pps = s.getWidth() / range;   // pixels per sample
    const float cy = s.getCentreY(), hh = s.getHeight() * 0.5f;
    const auto tOf = [&] (float x) { return rp + (double) (x - xp) / pps; };
    const auto xOf = [&] (double t) { return xp + (float) ((t - rp) * pps); };

    // record surface
    g.setGradientFill (ColourGradient (Colour (0xff0a1118), 0, s.getY(), Colour (0xff121c27), 0, cy, true));
    g.fillRoundedRectangle (s, 6.0f * uiScale);

    // grooves: fixed to the audio, so they move with the record
    const double groove = range / 16.0;
    g.setColour (Colours::white.withAlpha (0.045f));
    for (double k = std::floor (tOf (s.getX()) / groove); ; k += 1.0)
    {
        const float gx = xOf (k * groove);
        if (gx > s.getRight()) break;
        if (gx >= s.getX()) g.drawVerticalLine ((int) gx, s.getY(), s.getBottom());
    }

    // audio waveform under your hand
    const float futureX = jlimit (s.getX(), s.getRight(), xOf ((double) now));
    for (float x = s.getX(); x < futureX; x += 1.0f)
    {
        const double t0 = tOf (x);
        float lo, hi;
        minMaxBetween (proc, t0, t0 + 1.0 / pps, lo, hi);
        g.setColour (x < xp ? Pal::blue.withAlpha (0.8f) : Pal::blue.withAlpha (0.4f));
        g.drawVerticalLine ((int) x, cy - jmin (1.0f, hi) * hh * 0.92f, cy - jmax (-1.0f, lo) * hh * 0.92f + 1.0f);
    }
    if (futureX < s.getRight() - 1.0f)
    {
        g.setColour (Colours::black.withAlpha (0.25f));
        g.fillRect (Rectangle<float> (futureX, s.getY(), s.getRight() - futureX, s.getHeight()));
        g.setColour (Pal::faint);
        g.setFont (uiFont (10.0f * uiScale, true));
        if (s.getRight() - futureX > 90 * uiScale)
            g.drawText ("NOT PLAYED YET", Rectangle<float> (futureX, cy - 8 * uiScale, s.getRight() - futureX, 16 * uiScale), Justification::centred);
    }
    g.setColour (Colours::white.withAlpha (0.08f));
    g.drawHorizontalLine ((int) cy, s.getX(), s.getRight());

    // play head (your hand)
    const bool held = leftHeld || proc.getParam (ParamIDs::touch) > 0.5f || autoOn;
    if (held)
    {
        g.setColour (Pal::gold.withAlpha (0.12f));
        g.fillRect (Rectangle<float> (xp - 14 * uiScale, s.getY(), 28 * uiScale, s.getHeight()));
    }
    g.setColour (Pal::gold);
    g.drawLine (xp, s.getY() - 6 * uiScale, xp, s.getBottom() + 6 * uiScale, (held ? 3.0f : 2.0f) * uiScale);
    const float hr = (held ? 8.0f : 6.0f) * uiScale;
    g.fillEllipse (xp - hr, s.getY() - 6 * uiScale - hr, hr * 2, hr * 2);
    g.fillEllipse (xp - hr, s.getBottom() + 6 * uiScale - hr, hr * 2, hr * 2);

    // cut indicator
    const bool handsOn = held || proc.getParam (ParamIDs::brake) > 0.5f || proc.getParam (ParamIDs::spin) > 0.5f;
    const bool cutOn = proc.getParam (ParamIDs::cut) > 0.5f;
    const bool muted = (proc.getParam (ParamIDs::cutMode) > 0.5f ? (handsOn && ! cutOn) : cutOn) || (autoOn && proc.autoMuted.load());
    if (muted)
    {
        g.setColour (Pal::red.withAlpha (0.13f));
        g.fillRoundedRectangle (s, 6.0f * uiScale);
    }

    // top line: speed and cut state
    auto top = Rectangle<float> (s.getX(), b.getY() + 6 * uiScale, s.getWidth(), 18 * uiScale);
    g.setFont (uiFont (12.0f * uiScale, true));
    const float spd = proc.speed.load();
    if (proc.isLive.load())
    {
        g.setColour (Pal::dim);
        g.drawText ("PLAYING  1.0x", top, Justification::centredRight);
    }
    else
    {
        g.setColour (spd < -0.02f ? Pal::red : Pal::gold);
        const String dir = spd < -0.02f ? "BACKWARDS  " : (std::abs (spd) <= 0.02f ? "STOPPED  " : "FORWARDS  ");
        g.drawText (dir + String (std::abs (spd), 1) + "x", top, Justification::centredRight);
    }
    g.setColour (muted ? Pal::red : Pal::faint);
    g.drawText (muted ? "CUT" : (autoOn ? "AUTO SCRATCH" : "SCRATCH STRIP"), top, Justification::centredLeft);

    // bottom line: help
    auto bottom = Rectangle<float> (s.getX(), s.getBottom() + 8 * uiScale, s.getWidth(), b.getBottom() - s.getBottom() - 10 * uiScale);
    g.setFont (uiFont (10.5f * uiScale, true));
    g.setColour (Pal::dim);
    g.drawText ("LEFT-DRAG = SCRATCH      HOLD RIGHT BUTTON = CUT", bottom, Justification::centredLeft);
    g.drawText ("FULL WIDTH = " + lengthText (range, fs).toUpperCase(), bottom, Justification::centredRight);
}

//==============================================================================
ScratchDeckEditor::ScratchDeckEditor (ScratchDeckProcessor& p)
    : AudioProcessorEditor (p), proc (p), overview (p), strip (p),
      freeLen (p, ParamIDs::freeMs, "FREE LENGTH"), smooth (p, ParamIDs::smooth, "SMOOTHING"),
      brakeTime (p, ParamIDs::brakeTime, "BRAKE TIME"), spinTime (p, ParamIDs::spinTime, "SPIN TIME"),
      motor (p, ParamIDs::startTime, "MOTOR START"), autoDepth (p, ParamIDs::autoDepth, "AUTO DEPTH"),
      output (p, ParamIDs::output, "OUTPUT"),
      brakeBtn (p, ParamIDs::brake, "BRAKE", Pal::gold),
      spinBtn (p, ParamIDs::spin, "SPIN BACK", Pal::gold),
      resyncBtn (p, ParamIDs::resync, "RESYNC", Pal::blue),
      autoBtn (p, ParamIDs::autoScratch, "HOLD TO SCRATCH", Pal::gold)
{
    setLookAndFeel (&look);
    addAndMakeVisible (overview);
    addAndMakeVisible (strip);
    for (auto* k : { &freeLen, &smooth, &brakeTime, &spinTime, &motor, &autoDepth, &output })
        addAndMakeVisible (*k);

    sweepBox.addItemList (sweepNames, 1);
    releaseBox.addItemList ({ "Snap back to live", "Keep playing (vinyl)" }, 1);
    cutModeBox.addItemList ({ "Right-click mutes", "Right-click opens" }, 1);
    autoRateBox.addItemList (autoRateNames, 1);
    autoShapeBox.addItemList (autoShapeNames, 1);
    autoCutBox.addItemList (autoCutNames, 1);
    for (auto* c : { &sweepBox, &releaseBox, &cutModeBox, &autoRateBox, &autoShapeBox, &autoCutBox }) addAndMakeVisible (*c);
    for (auto* c : { &sweepCap, &releaseCap, &cutCap, &autoRateCap, &autoShapeCap, &autoCutCap }) addAndMakeVisible (*c);
    autoRateAtt  = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, ParamIDs::autoRate, autoRateBox);
    autoShapeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, ParamIDs::autoShape, autoShapeBox);
    autoCutAtt   = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, ParamIDs::autoCut, autoCutBox);
    sweepAtt   = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, ParamIDs::sweep, sweepBox);
    releaseAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, ParamIDs::release, releaseBox);
    cutModeAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, ParamIDs::cutMode, cutModeBox);

    for (auto* b : { &brakeBtn, &spinBtn, &resyncBtn, &autoBtn }) addAndMakeVisible (*b);
    autoBtn.waveIcon = (int) p.getParam (ParamIDs::autoShape);

    // read the remembered size first: setResizeLimits() triggers resized(), which stores the size
    const int savedW = jlimit (760, 2400, proc.editorWidth), savedH = jlimit (440, 1350, proc.editorHeight);
    setResizable (true, true);
    setResizeLimits (760, 440, 2400, 1350);
    setSize (savedW, savedH);
    startTimerHz (60);
}

ScratchDeckEditor::~ScratchDeckEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ScratchDeckEditor::timerCallback()
{
    strip.checkButtons();
    strip.repaint();
    overview.repaint();

    const bool free = (int) proc.getParam (ParamIDs::sweep) == sweepFreeIndex;
    if (freeLen.isEnabled() != free) freeLen.setEnabled (free);

    const int shape = (int) proc.getParam (ParamIDs::autoShape);
    if (autoBtn.waveIcon != shape) { autoBtn.waveIcon = shape; autoBtn.repaint(); }

    const bool lit[] = { proc.getParam (ParamIDs::brake) > 0.5f, proc.getParam (ParamIDs::spin) > 0.5f,
                         ! proc.isLive.load() && proc.getParam (ParamIDs::release) > 0.5f,
                         proc.getParam (ParamIDs::autoScratch) > 0.5f };
    HoldButton* btns[] = { &brakeBtn, &spinBtn, &resyncBtn, &autoBtn };
    for (int i = 0; i < 4; ++i)
        if (btns[i]->lit != lit[i]) { btns[i]->lit = lit[i]; btns[i]->repaint(); }

    repaint (headerArea);
}

void ScratchDeckEditor::paint (Graphics& g)
{
    g.setGradientFill (ColourGradient (Pal::bgTop, 0, 0, Pal::bgBottom, 0, (float) getHeight(), false));
    g.fillAll();

    auto h = headerArea.toFloat().reduced (16 * sc, 0);
    const auto titleFont = uiFont (22.0f * sc, true);
    const String a = "Scratch", b = "Deck";
    const float aw = GlyphArrangement::getStringWidth (titleFont, a);
    g.setFont (titleFont);
    g.setColour (Pal::text);
    g.drawText (a, h, Justification::centredLeft);
    g.setColour (Pal::blue);
    g.drawText (b, h.withTrimmedLeft (aw), Justification::centredLeft);
    const float tx = aw + GlyphArrangement::getStringWidth (titleFont, b) + 14 * sc;
    g.setColour (Pal::dim);
    g.setFont (uiFont (11.0f * sc, true));
    g.drawText ("VINYL SCRATCH", h.withTrimmedLeft (tx), Justification::centredLeft);
    g.drawText (String (proc.bpm.load(), 1) + " BPM", h, Justification::centredRight);

    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawHorizontalLine (headerArea.getBottom(), 0.0f, (float) getWidth());
}

void ScratchDeckEditor::resized()
{
    proc.editorWidth = getWidth();
    proc.editorHeight = getHeight();
    sc = jmin (getWidth() / 1000.0f, getHeight() / 560.0f);
    look.uiScale = sc;
    strip.uiScale = sc;
    overview.uiScale = sc;
    for (auto* c : { &sweepCap, &releaseCap, &cutCap, &autoRateCap, &autoShapeCap, &autoCutCap }) c->uiScale = sc;
    for (auto* b : { &brakeBtn, &spinBtn, &resyncBtn, &autoBtn }) b->uiScale = sc;

    auto r = getLocalBounds();
    headerArea = r.removeFromTop ((int) (46 * sc));
    r.reduce ((int) (14 * sc), (int) (10 * sc));
    controlsArea = r.removeFromBottom ((int) (140 * sc));
    r.removeFromBottom ((int) (6 * sc));
    autoArea = r.removeFromBottom ((int) (40 * sc));
    overview.setBounds (r.removeFromTop ((int) (82 * sc)));
    r.removeFromTop ((int) (10 * sc));
    r.removeFromBottom ((int) (10 * sc));
    strip.setBounds (r);

    // auto-scratch row: wave button, then rate / shape / auto-cut menus with their captions on the left
    {
        auto a = autoArea;
        autoBtn.setBounds (a.removeFromLeft ((int) (220 * sc)).reduced (0, (int) (4 * sc)));
        a.removeFromLeft ((int) (16 * sc));
        std::tuple<Caption*, ComboBox*, int> items[] = { { &autoRateCap, &autoRateBox, 70 }, { &autoShapeCap, &autoShapeBox, 110 },
                                                         { &autoCutCap, &autoCutBox, 170 } };
        for (auto [cap, box, w] : items)
        {
            cap->setBounds (a.removeFromLeft ((int) ((w == 170 ? 80 : 58) * sc)));
            box->setBounds (a.removeFromLeft ((int) (w * sc)).reduced (0, (int) (7 * sc)));
            a.removeFromLeft ((int) (14 * sc));
        }
    }

    auto c = controlsArea;
    // left: three menus
    auto left = c.removeFromLeft ((int) (220 * sc));
    const int rowH = left.getHeight() / 3;
    std::pair<Caption*, ComboBox*> rows[] = { { &sweepCap, &sweepBox }, { &releaseCap, &releaseBox }, { &cutCap, &cutModeBox } };
    for (auto [cap, box] : rows)
    {
        auto row = left.removeFromTop (rowH);
        cap->setBounds (row.removeFromTop ((int) (15 * sc)));
        box->setBounds (row.removeFromTop ((int) (26 * sc)));
    }

    // right: hold buttons
    auto right = c.removeFromRight ((int) (170 * sc));
    const int bh = (int) (32 * sc), gap = (right.getHeight() - bh * 3) / 4;
    right.removeFromTop (gap);
    for (auto* b : { &brakeBtn, &spinBtn, &resyncBtn })
    {
        b->setBounds (right.removeFromTop (bh).reduced ((int) (6 * sc), 0));
        right.removeFromTop (gap);
    }

    // middle: knobs
    c.reduce ((int) (10 * sc), (int) (8 * sc));
    const int kw = c.getWidth() / 7;
    for (auto* k : { &freeLen, &smooth, &brakeTime, &spinTime, &motor, &autoDepth, &output })
        k->setBounds (c.removeFromLeft (kw));
}
