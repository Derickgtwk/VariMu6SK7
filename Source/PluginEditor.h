#pragma once
#include "PluginProcessor.h"

//==============================================================================
// Knob simples, estilo painel de broadcast
class KnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    KnobLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider&) override;
};

//==============================================================================
// VU de reducao de ganho (0-20 dB), balistica VU: 2a ordem, ~300 ms (99 %), ~1,5 % de overshoot
class VuMeter : public juce::Component, private juce::Timer
{
public:
    explicit VuMeter (std::atomic<float>& grSource);
    ~VuMeter() override { stopTimer(); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    std::atomic<float>& source;
    double pos = 0.0, vel = 0.0, lastDrawn = -1.0;
};

//==============================================================================
// Chave de 2 posicoes para o modo de constante de tempo
class ModeSwitch : public juce::Component
{
public:
    explicit ModeSwitch (juce::RangedAudioParameter& param);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::ParameterAttachment attachment;
    int index = 0;
};

//==============================================================================
// Botao liga/desliga de painel (com lampada opcional e texto diferente por estado)
class PanelButton : public juce::Component
{
public:
    PanelButton (juce::RangedAudioParameter& param, juce::String textOff, juce::String textOn, bool hasLamp,
                 juce::Colour lampColour = juce::Colour (0xffffc266));
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::ParameterAttachment attachment;
    juce::String offText, onText;
    bool lamp = false, on = false;
    juce::Colour lampOn;
};

//==============================================================================
class VariMuEditor : public juce::AudioProcessorEditor
{
public:
    explicit VariMuEditor (VariMuAudioProcessor&);
    ~VariMuEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    VariMuAudioProcessor& proc;
    KnobLookAndFeel lnf;
    VuMeter meter;
    ModeSwitch modeSwitch;
    PanelButton bigButton, bigModeButton, hotButton, balButton, thumpButton;
    juce::Slider inSlider, satSlider, outSlider;
    juce::Label inLabel, satLabel, outLabel;
    std::unique_ptr<SliderAttachment> inAtt, satAtt, outAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VariMuEditor)
};
