#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

namespace Pal
{
    const juce::Colour bgTop { 0xff22303f }, bgBottom { 0xff111a23 }, panel { 0xff0e161f }, panelEdge { 0xff2a3a4b },
        text { 0xffe9eef3 }, dim { 0xff8394a6 }, faint { 0xff3b4d60 }, blue { 0xff5ab4e8 }, gold { 0xfff2c14e },
        knobTop { 0xff3c4c5e }, knobBottom { 0xff17212b }, badge { 0xff0d151d }, red { 0xffe8615a };
}

juce::Font uiFont (float h, bool bold = false);

//==============================================================================
class ProRLook : public juce::LookAndFeel_V4
{
public:
    ProRLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    float uiScale = 1.0f;
};

//==============================================================================
class Knob : public juce::Component, private juce::Slider::Listener
{
public:
    Knob (ScratchDeckProcessor&, const juce::String& paramId, const juce::String& title);
    ~Knob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent&) override { repaint(); }

    juce::Slider slider;
private:
    void sliderValueChanged (juce::Slider*) override { repaint(); }
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::String title;
};

//==============================================================================
// A button that is "on" only while you hold it down (writes automation too)
class HoldButton : public juce::Component
{
public:
    HoldButton (ScratchDeckProcessor&, const juce::String& paramId, const juce::String& label, juce::Colour accent);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    float uiScale = 1.0f;
    bool lit = false;
    int waveIcon = -1;   // >= 0: draw this auto-scratch shape instead of plain text
private:
    ScratchDeckProcessor& proc;
    juce::String id, label;
    juce::Colour accent;
    bool held = false;
};

//==============================================================================
// Small label above a combo box
class Caption : public juce::Component
{
public:
    explicit Caption (juce::String t) : text (std::move (t)) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override;
    float uiScale = 1.0f;
private:
    juce::String text;
};

//==============================================================================
// The whole-buffer overview: live is at the right edge, the gold line is where the record is playing
class Overview : public juce::Component
{
public:
    explicit Overview (ScratchDeckProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
    float uiScale = 1.0f;
private:
    ScratchDeckProcessor& proc;
};

//==============================================================================
// The scratch strip: the audio around the play head drawn as the record surface under your hand
class ScratchStrip : public juce::Component
{
public:
    explicit ScratchStrip (ScratchDeckProcessor& p);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { handle (e, false); }
    void mouseDrag (const juce::MouseEvent& e) override { handle (e, false); }
    void mouseUp (const juce::MouseEvent& e) override   { handle (e, true); }
    void mouseMove (const juce::MouseEvent&) override   { repaint(); }
    void mouseExit (const juce::MouseEvent&) override   { repaint(); }
    void checkButtons();   // safety net, called from the editor timer
    float uiScale = 1.0f;

private:
    void handle (const juce::MouseEvent&, bool isUp);
    void setLeft (bool down, float x);
    void setRight (bool down);
    float xToPos (float x) const;
    juce::Rectangle<float> surface() const;

    ScratchDeckProcessor& proc;
    bool leftHeld = false, rightHeld = false;
};

//==============================================================================
class ScratchDeckEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ScratchDeckEditor (ScratchDeckProcessor&);
    ~ScratchDeckEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    ScratchDeckProcessor& proc;
    ProRLook look;

    Overview overview;
    ScratchStrip strip;
    Knob freeLen, smooth, brakeTime, spinTime, motor, autoDepth, output;
    juce::ComboBox sweepBox, releaseBox, cutModeBox, autoRateBox, autoShapeBox, autoCutBox;
    Caption sweepCap { "SWEEP LENGTH" }, releaseCap { "WHEN YOU LET GO" }, cutCap { "RIGHT BUTTON" },
            autoRateCap { "RATE" }, autoShapeCap { "SHAPE" }, autoCutCap { "AUTO-CUT" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> sweepAtt, releaseAtt, cutModeAtt,
        autoRateAtt, autoShapeAtt, autoCutAtt;
    HoldButton brakeBtn, spinBtn, resyncBtn, autoBtn;

    juce::Rectangle<int> headerArea, controlsArea, autoArea;
    float sc = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScratchDeckEditor)
};
