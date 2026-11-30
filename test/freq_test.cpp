// Resposta de frequencia do processador completo (oversampling 2x incluso), sinal pequeno (-40 dBFS)
#include "PluginProcessor.h"
#include <cstdio>

static double gainAt (double fs, double f, bool big)
{
    VariMuAudioProcessor p;
    p.setPlayConfigDetails (1, 1, fs, 512);
    p.prepareToPlay (fs, 512);
    auto* b = p.apvts.getParameter ("big");
    b->setValueNotifyingHost (big ? 1.0f : 0.0f);
    const int B = 512;
    const double a = 0.01;
    const int settle = (int) (fs * std::max (2.0, 30.0 / f)), meas = (int) (fs * std::max (1.0, 20.0 / f));
    juce::AudioBuffer<float> buf (1, B);
    juce::MidiBuffer midi;
    double sxx = 0, si = 0, sq = 0;
    for (long n0 = 0; n0 < settle + meas; n0 += B)
    {
        for (int i = 0; i < B; ++i) buf.setSample (0, i, (float) (a * std::sin (2 * juce::MathConstants<double>::pi * f * (double) (n0 + i) / fs)));
        p.processBlock (buf, midi);
        for (int i = 0; i < B; ++i)
            if (n0 + i >= settle)
            {
                const double ph = 2 * juce::MathConstants<double>::pi * f * (double) (n0 + i) / fs;
                sxx += a * a * 0.5; si += buf.getSample (0, i) * a * std::sin (ph); sq += buf.getSample (0, i) * a * std::cos (ph);
            }
    }
    return 20 * std::log10 (std::sqrt (si * si + sq * sq) / sxx);
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        std::printf ("fs = %.0f Hz\n      Hz     normal    PREAMP\n", fs);
        for (double f : { 10.0, 20.0, 50.0, 100.0, 1000.0, 5000.0, 10000.0, 15000.0, 18000.0, 20000.0 })
            if (f < 0.47 * fs)
                std::printf ("%8.0f   %+7.3f   %+7.3f dB\n", f, gainAt (fs, f, false), gainAt (fs, f, true));
    }
}
