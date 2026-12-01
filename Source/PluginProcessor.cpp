#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout VariMuAudioProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    p.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "input", 1 }, "Input",
        NormalisableRange<float> (-12.0f, 24.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));

    // GRID DRIVE: 0 % = excursao de grid original; 100 % = +18 dB de excursao nas 6SK7 (ganho de sinal pequeno inalterado)
    p.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "saturation", 1 }, "Grid Drive",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("%")));

    // THRESHOLD: nivel de pico (dBFS) onde a limitacao comeca. Padrao 0 dBFS. Sessoes da v1.0 (sem este
    // parametro) abrem em -12 dBFS, o verge fixo daquela versao (ver setStateInformation).
    p.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "threshold", 2 }, "Threshold",
        NormalisableRange<float> (-36.0f, 0.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dBFS")));

    // ganho de saida (depois do detector)
    p.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "output", 1 }, "Output",
        NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));

    // 0 = RCA BA-6A single (0,6 ms / 0,33 s), 1 = RCA BA-6A dual (+ 0,9 s / 2 s), 2 = GE BA-5A release automatico
    p.push_back (std::make_unique<AudioParameterChoice> (
        ParameterID { "mode", 1 }, "Time Constant",
        StringArray { "RCA BA-6A single", "RCA BA-6A dual", "GE BA-5A auto" }, 1));

    // BAL-LIM: ligado (BAL) corta o sidechain; as 6SK7 seguem no caminho do sinal sem compressao
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "bal", 1 }, "Bal-Lim", false));

    // BYPASS: tambem exposto ao host como parametro de bypass (getBypassParameter). Sinal seco com a mesma
    // latencia do processado e crossfade de 10 ms, sem estalo ao ligar/desligar.
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 2 }, "Bypass", false));

    return { p.begin(), p.end() };
}

VariMuAudioProcessor::VariMuAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    inputParam  = apvts.getRawParameterValue ("input");
    satParam    = apvts.getRawParameterValue ("saturation");
    thrParam    = apvts.getRawParameterValue ("threshold");
    bypassParam = apvts.getRawParameterValue ("bypass");
    outputParam = apvts.getRawParameterValue ("output");
    balParam    = apvts.getRawParameterValue ("bal");
    modeParam   = apvts.getRawParameterValue ("mode");
}

bool VariMuAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in  = l.getMainInputChannelSet();
    const auto out = l.getMainOutputChannelSet();
    if (in != out) return false;
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void VariMuAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // 2x (fator 1) com FIR equiripple de fase linear; latencia informada ao host
    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
        2, 1, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, false);
    oversampler->initProcessing ((size_t) samplesPerBlock);
    oversampler->reset();
    latency = juce::roundToInt (oversampler->getLatencyInSamples());
    setLatencySamples (latency);
    ringLen = latency + 1;
    dryRing.setSize (2, ringLen);
    dryRing.clear();
    ringPos = 0;
    dryBlock.setSize (2, juce::jmax (samplesPerBlock, 1));
    bypassMix.reset (sampleRate, 0.01);
    bypassMix.setCurrentAndTargetValue (bypassParam->load() > 0.5f ? 1.0f : 0.0f);

    core.setSaturation ((double) satParam->load() * 0.01);
    core.setThreshold ((double) thrParam->load());
    core.setBalance (balParam->load() > 0.5f);
    core.prepare (sampleRate * 2.0);
    currentMode = juce::jlimit (0, 2, juce::roundToInt (modeParam->load()));
    core.setMode (currentMode);

    inGain.reset  (sampleRate, 0.02);
    inGain.setCurrentAndTargetValue  (juce::Decibels::decibelsToGain (inputParam->load()));
    outGain.reset (sampleRate, 0.02);
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outputParam->load()));
    grDb.store (0.0f);
}

void VariMuAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int ns     = buffer.getNumSamples();
    for (int c = numIn; c < numOut; ++c) buffer.clear (c, 0, ns);

    const int nch = juce::jmin (2, numIn, buffer.getNumChannels());
    if (nch < 1 || ns < 1) return;

    const int mode = juce::jlimit (0, 2, juce::roundToInt (modeParam->load()));
    if (mode != currentMode) { currentMode = mode; core.setMode (mode); }
    core.setSaturation ((double) satParam->load() * 0.01);
    core.setThreshold ((double) thrParam->load());
    core.setBalance (balParam->load() > 0.5f);

    // ---- BYPASS: guarda o sinal seco atrasado pela latencia ------------------
    if (dryBlock.getNumSamples() < ns) dryBlock.setSize (2, ns, false, false, true);
    for (int c = 0; c < nch; ++c)
    {
        const float* in = buffer.getReadPointer (c);
        float* ring = dryRing.getWritePointer (c);
        float* dry  = dryBlock.getWritePointer (c);
        int pos = ringPos;
        for (int i = 0; i < ns; ++i)
        {
            ring[pos] = in[i];
            pos = (pos + 1) % ringLen;
            dry[i] = ring[pos];                                 // amostra de 'latency' amostras atras
        }
    }
    ringPos = (ringPos + ns) % ringLen;
    bypassMix.setTargetValue (bypassParam->load() > 0.5f ? 1.0f : 0.0f);

    // ---- INPUT (ganho antes do estagio) -------------------------------------
    inGain.setTargetValue (juce::Decibels::decibelsToGain (inputParam->load()));
    for (int i = 0; i < ns; ++i)
    {
        const float g = inGain.getNextValue();
        for (int c = 0; c < nch; ++c) buffer.getWritePointer (c)[i] *= g;
    }

    // ---- celula vari-mu a 2x -------------------------------------------------
    juce::dsp::AudioBlock<float> block (buffer);
    auto sub = block.getSubsetChannelBlock (0, (size_t) nch);

    auto up = oversampler->processSamplesUp (sub);
    const size_t n = up.getNumSamples();
    float* l = up.getChannelPointer (0);
    float* r = nch > 1 ? up.getChannelPointer (1) : nullptr;

    for (size_t i = 0; i < n; ++i)
    {
        double s[2] = { (double) l[i], r != nullptr ? (double) r[i] : 0.0 };
        core.processSample (s, nch);
        l[i] = (float) s[0];
        if (r != nullptr) r[i] = (float) s[1];
    }
    oversampler->processSamplesDown (sub);

    // ---- OUTPUT (ganho depois do detector) ---------------------------
    outGain.setTargetValue (juce::Decibels::decibelsToGain (outputParam->load()));
    for (int i = 0; i < ns; ++i)
    {
        const float g = outGain.getNextValue();
        const float m = bypassMix.getNextValue();
        for (int c = 0; c < nch; ++c)
        {
            float* o = buffer.getWritePointer (c);
            o[i] = o[i] * g * (1.0f - m) + dryBlock.getReadPointer (c)[i] * m;
        }
    }

    // POWER apagada (bypass): o medidor volta ao repouso, como um aparelho desligado
    grDb.store (bypassParam->load() > 0.5f ? 0.0f : (float) core.gainReductionDb());
}

juce::AudioProcessorEditor* VariMuAudioProcessor::createEditor()
{
    return new VariMuEditor (*this);
}

void VariMuAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void VariMuAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);

            // Sessoes da v1.0 nao tem "threshold": o limiar era fixo em -12 dBFS. Mantem o som delas.
            if (! state.getChildWithProperty ("id", "threshold").isValid())
            {
                juce::ValueTree thr ("PARAM");
                thr.setProperty ("id", "threshold", nullptr);
                thr.setProperty ("value", (float) varimu::cfg::kVergeDbFS, nullptr);
                state.appendChild (thr, nullptr);
            }
            apvts.replaceState (state);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VariMuAudioProcessor();
}
