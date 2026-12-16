/*
    Gecici gelistirici araci: PhlyGain editorunu ekrana acmadan PNG'ye cizer.
    Ekran goruntusu derlemesi icin kullanilir; kalici hedef degildir.
*/

#include <cmath>
#include <cstdio>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"

namespace
{
bool saveSnapshot (juce::Component& editor, const juce::File& file)
{
    const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);

    file.deleteFile();
    juce::FileOutputStream stream (file);
    juce::PNGImageFormat png;

    const bool ok = stream.openedOk() && png.writeImageToStream (image, stream);
    std::printf ("%s %s (%dx%d)\n", ok ? "[OK  ]" : "[HATA]",
                 file.getFileName().toRawUTF8(), image.getWidth(), image.getHeight());
    return ok;
}
} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    const auto outDir = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                 : juce::File::getCurrentWorkingDirectory();
    outDir.createDirectory();

    PhlyGainProcessor processor;
    processor.prepareToPlay (48000.0, 512);
    processor.getPresetManager().loadByName ("Boost +3 dB");

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    double phase = 0.0;

    for (int b = 0; b < 8; ++b)
    {
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto value = 0.25f * (float) std::sin (phase);
            phase += juce::MathConstants<double>::twoPi * 220.0 / 48000.0;
            buffer.setSample (0, i, value);
            buffer.setSample (1, i, value);
        }

        processor.processBlock (buffer, midi);
    }

    bool ok = true;

    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        ok &= saveSnapshot (*editor, outDir.getChildFile ("gain_ui.png"));
    }

    processor.releaseResources();
    return ok ? 0 : 1;
}
