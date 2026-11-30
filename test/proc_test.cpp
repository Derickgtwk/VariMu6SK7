// Teste offline do processador completo (oversampling 2x, ganhos, mono/estereo)
#include "PluginProcessor.h"
#include <cstdio>
#include <vector>

static void setParam (VariMuAudioProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

static double run (int channels, double fs, float inDb, float satPct, float sigDb, double seconds, double& grOut, int& latency, int mode = 1, float outDb = 0.0f, int bal = 0)
{
    VariMuAudioProcessor p;
    p.setPlayConfigDetails (channels, channels, fs, 512);
    p.prepareToPlay (fs, 512);
    latency = p.getLatencySamples();
    setParam (p, "input", inDb);
    setParam (p, "saturation", satPct);
    setParam (p, "mode", (float) mode);
    setParam (p, "output", outDb);
    setParam (p, "threshold", -12.0f);          // as expectativas abaixo sao do verge classico (-12 dBFS)
    setParam (p, "bal", (float) bal);

    const int B = 512;
    const int nBlocks = (int) (seconds * fs / B);
    juce::AudioBuffer<float> buf (channels, B);
    juce::MidiBuffer midi;
    const double a = std::pow (10.0, sigDb / 20.0);
    long n = 0;
    double pk = 0.0;
    for (int b = 0; b < nBlocks; ++b)
    {
        for (int i = 0; i < B; ++i, ++n)
        {
            const float s = (float) (a * std::sin (2.0 * 3.14159265358979 * 1000.0 * (double) n / fs));
            for (int c = 0; c < channels; ++c) buf.setSample (c, i, s);
        }
        p.processBlock (buf, midi);
        if (b >= nBlocks - 40)
            for (int i = 0; i < B; ++i) pk = std::max (pk, (double) std::abs (buf.getSample (0, i)));
    }
    grOut = p.grDb.load();
    return 20.0 * std::log10 (pk);
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    double gr; int lat;
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        double o = run (2, fs, 15.0f, 0.0f, -12.0f, 12.0, gr, lat);
        std::printf ("fs=%6.0f  stereo  in+15 sig-12 (=+15 acima do verge): out %.2f dBFS (esperado ~ -10.3), GR %.2f dB (esp. ~13.5), latencia %d amostras\n", fs, o, gr, lat);
    }
    { double o = run (1, 48000.0, 15.0f, 0.0f, -12.0f, 12.0, gr, lat); std::printf ("mono    in+15 sat 0: out %.2f dBFS (esperado ~ -10.3), GR %.2f\n", o, gr); }
    { double o = run (2, 48000.0, 0.0f, 0.0f, -30.0f, 3.0, gr, lat);  std::printf ("abaixo do verge (-30 dBFS): out %.2f dBFS (esperado ~ -30.0), GR %.2f\n", o, gr); }
    { double o = run (2, 48000.0, 15.0f, 0.0f, -12.0f, 12.0, gr, lat, 2); std::printf ("modo BA-5A: out %.2f dBFS, GR %.2f dB\n", o, gr); }
    { double o = run (2, 48000.0, 0.0f, 100.0f, -12.0f, 6.0, gr, lat, 1); std::printf ("sat 100 %% no verge (in 0, sig -12): out %.2f dBFS, GR %.2f dB\n", o, gr); }
    { double o = run (2, 48000.0, 15.0f, 0.0f, -12.0f, 12.0, gr, lat, 1, 6.0f); std::printf ("output +6 dB: out %.2f dBFS (esperado ~ -4.3)\n", o); }
    { double o = run (2, 48000.0, 15.0f, 0.0f, -12.0f, 12.0, gr, lat, 0); std::printf ("modo BA-6A single: out %.2f dBFS, GR %.2f dB\n", o, gr); }
    { double o = run (2, 48000.0, 15.0f, 0.0f, -12.0f, 12.0, gr, lat, 1, 0.0f, 1); std::printf ("BAL-LIM em BAL (in +15, sig -12): out %.2f dBFS (esperado ~ +3), GR %.2f dB (esperado 0)\n", o, gr); }

    // BYPASS: saida = entrada atrasada pela latencia informada (mesmo com input +15 e compressao)
    {
        VariMuAudioProcessor p;
        p.setPlayConfigDetails (2, 2, 48000.0, 512);
        p.prepareToPlay (48000.0, 512);
        setParam (p, "input", 15.0f);
        setParam (p, "bypass", 1.0f);
        const int L = p.getLatencySamples();
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        std::vector<float> x, y;
        for (int b = 0; b < 40; ++b)
        {
            for (int i = 0; i < 512; ++i)
            {
                const float s = 0.25f * (float) std::sin (0.07 * (double) (b * 512 + i)) * (float) std::sin (0.0013 * (double) (b * 512 + i));
                x.push_back (s);
                buf.setSample (0, i, s); buf.setSample (1, i, s);
            }
            p.processBlock (buf, midi);
            for (int i = 0; i < 512; ++i) y.push_back (buf.getSample (0, i));
        }
        double err = 0;
        for (size_t n = (size_t) L + 1000; n < y.size(); ++n) err = std::max (err, (double) std::abs (y[n] - x[n - (size_t) L]));
        std::printf ("BYPASS: erro max vs entrada atrasada %d amostras = %.2e (esperado 0)\n", L, err);
    }

    // THRESHOLD: padrao 0 dBFS; sessao antiga (sem o parametro) abre em -12 dBFS; sessao nova mantem o valor salvo
    {
        VariMuAudioProcessor p;
        std::printf ("threshold padrao: %.1f dBFS (esperado 0)\n", p.apvts.getRawParameterValue ("threshold")->load());

        juce::ValueTree old (p.apvts.state.getType());
        juce::ValueTree in ("PARAM");
        in.setProperty ("id", "input", nullptr);
        in.setProperty ("value", 6.0f, nullptr);
        old.appendChild (in, nullptr);
        juce::MemoryBlock mb;
        p.copyXmlToBinary (*old.createXml(), mb);
        VariMuAudioProcessor q;
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        std::printf ("sessao v1.0 (sem threshold): %.1f dBFS (esperado -12), input %.1f (esperado 6)\n",
                     q.apvts.getRawParameterValue ("threshold")->load(), q.apvts.getRawParameterValue ("input")->load());

        setParam (q, "threshold", -20.0f);
        juce::MemoryBlock mb2;
        q.getStateInformation (mb2);
        VariMuAudioProcessor r;
        r.setStateInformation (mb2.getData(), (int) mb2.getSize());
        std::printf ("sessao nova (threshold -20): %.1f dBFS (esperado -20)\n", r.apvts.getRawParameterValue ("threshold")->load());
    }
    return 0;
}
