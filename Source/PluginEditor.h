#pragma once
#include "PluginProcessor.h"

//==============================================================================
// Knob preto de baquelite sobre placa de latao com escala gravada (painel de broadcast dos anos 50)
// A placa le as propriedades do Slider: "plate" (rotulos separados por '|') e "name" (gravado embaixo).
class KnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    KnobLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider&) override;
};

//==============================================================================
// Medidor de reducao de ganho em janela iluminada (ambar), escala 20..0 dB, ponteiro repousa em 0 a direita.
// Balistica VU: 2a ordem, ~300 ms (99 %), ~1,5 % de overshoot
class VuMeter : public juce::Component, private juce::Timer
{
public:
    explicit VuMeter (std::atomic<float>& grSource);
    ~VuMeter() override { stopTimer(); }
    void paint (juce::Graphics&) override;
    void resized() override { face = {}; }

private:
    void timerCallback() override;
    void renderFace (float scale);

    std::atomic<float>& source;
    double pos = 0.0, vel = 0.0, lastDrawn = -1.0;
    juce::Image face;                    // moldura + mostrador + escala, cacheados (so o ponteiro e o vidro sao redesenhados)
    float faceScale = 0.0f;
};

//==============================================================================
// Knob de passos: SINGLE / DUAL / BA-5A / OFF.
// Os 3 primeiros passos escolhem o parametro "mode"; o ultimo (OFF) liga "bal" (sidechain cortado).
// Os parametros continuam os mesmos, entao sessoes antigas abrem na posicao certa.
class StepKnob : public juce::Component
{
public:
    StepKnob (juce::RangedAudioParameter& modeParam, juce::RangedAudioParameter& balParam);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static constexpr int kSteps = 4;

private:
    int position() const { return bal ? kSteps - 1 : juce::jlimit (0, 2, mode); }
    void setPosition (int p);
    float angleFor (int step) const;

    juce::ParameterAttachment modeAtt, balAtt;
    int mode = 1;
    bool bal = false;
    int dragStart = 0;
    float wheelAcc = 0.0f;
};

//==============================================================================
// Botao de painel: fita de rotulo + botao redondo com lampada.
// invert = true: a lampada acende com o parametro em 0 (POWER: aceso = efeito ligado, apagado = bypass).
class PanelButton : public juce::Component
{
public:
    PanelButton (juce::RangedAudioParameter& param, juce::String textOff, juce::String textOn, bool hasLamp,
                 juce::Colour lampColour = juce::Colour (0xffffc266), bool invert = false);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::ParameterAttachment attachment;
    juce::String offText, onText;
    bool lamp = false, on = false, inverted = false;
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
    StepKnob timeKnob;
    PanelButton powerButton;          // POWER: lampada acesa = processando; apagada = bypass (parametro "bypass")
    juce::Slider inSlider, thrSlider, outSlider, satSlider;
    std::unique_ptr<SliderAttachment> inAtt, thrAtt, outAtt, satAtt;
    juce::Image background;              // painel renderizado na resolucao fisica da tela
    float backgroundScale = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VariMuEditor)
};
