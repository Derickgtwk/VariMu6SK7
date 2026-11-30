#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <memory>
#include "VariMuCore.h"

class VariMuAudioProcessor : public juce::AudioProcessor
{
public:
    VariMuAudioProcessor();
    ~VariMuAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Vari-Mu 6SK7"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // reducao de ganho atual (dB, >= 0) - lida pelo VU na GUI
    std::atomic<float> grDb { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    varimu::VariMuCore core;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;

    std::atomic<float>* inputParam  = nullptr;
    std::atomic<float>* satParam    = nullptr;
    std::atomic<float>* thrParam    = nullptr;
    std::atomic<float>* bypassParam = nullptr;

    // BYPASS: sinal seco atrasado pela latencia do oversampling + crossfade
    juce::AudioBuffer<float> dryRing, dryBlock;
    int ringPos = 0, ringLen = 1, latency = 0;
    juce::SmoothedValue<float> bypassMix;
    std::atomic<float>* outputParam = nullptr;
    std::atomic<float>* bigParam    = nullptr;
    std::atomic<float>* bigSeParam  = nullptr;
    std::atomic<float>* hotParam    = nullptr;
    std::atomic<float>* balParam    = nullptr;
    std::atomic<float>* modeParam   = nullptr;
    std::atomic<float>* fastParam   = nullptr;
    int currentMode = -1;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inGain, outGain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VariMuAudioProcessor)
};
