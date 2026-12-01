// Renderiza o editor para PNG (offscreen) para conferir o visual: ./snapshot saida.png [input_dB] [threshold_dBFS] [bypass 0/1]
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    VariMuAudioProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);

    auto setParam = [&] (const char* id, float v) { auto* prm = p.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
    setParam ("input", argc > 2 ? (float) std::atof (argv[2]) : 12.0f);
    setParam ("threshold", argc > 3 ? (float) std::atof (argv[3]) : -12.0f);
    if (argc > 4) setParam ("bypass", (float) std::atof (argv[4]));

    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    long n = 0;
    for (int b = 0; b < 300; ++b)
    {
        for (int i = 0; i < 512; ++i, ++n)
            for (int c = 0; c < 2; ++c) buf.setSample (c, i, 0.25f * (float) std::sin (2.0 * 3.14159265 * 1000.0 * n / 48000.0));
        p.processBlock (buf, midi);
    }
    std::printf ("GR atual: %.2f dB\n", p.grDb.load());

    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    juce::File out (argc > 1 ? argv[1] : "snap.png");
    out.deleteFile();
    juce::FileOutputStream fos (out);
    juce::PNGImageFormat png;
    png.writeImageToStream (img, fos);
    std::printf ("escrito %s (%dx%d)\n", out.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
    ed.reset();
    return 0;
}
