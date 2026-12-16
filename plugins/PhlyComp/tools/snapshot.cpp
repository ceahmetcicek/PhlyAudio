/*
    Geliştirici aracı (isteğe bağlı; varsayılan derlemede yer almaz):
    PhlyComp editörünü ekrana açmadan PNG'ye çizer (varsayılanlar + sıkıştırma
    altında GR göstergesi).

    Derleme:  cmake -B build -DPHLY_BUILD_SNAPSHOTS=ON
              cmake --build build --config Release --target PhlyCompSnapshot
    Kullanım: PhlyCompSnapshot.exe <cikti-klasoru>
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

    PhlyCompProcessor processor;
    processor.prepareToPlay (48000.0, 512);

    bool ok = true;

    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        ok &= saveSnapshot (*editor, outDir.getChildFile ("comp_varsayilan.png"));
    }

    // Fabrika preseti yükle (çubukta adı görünsün), sonra yüksek seviyeli
    // sinüsle sıkıştır.
    processor.getPresetManager().loadByName ("Gentle Bus Glue");
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    double phase = 0.0;

    for (int b = 0; b < 40; ++b)
    {
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto value = 0.9f * (float) std::sin (phase);
            phase += juce::MathConstants<double>::twoPi * 220.0 / 48000.0;
            buffer.setSample (0, i, value);
            buffer.setSample (1, i, value);
        }

        processor.processBlock (buffer, midi);
    }

    std::printf ("kazanc azaltimi: %.2f dB\n", processor.getGainReductionDb());

    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());

        // Gösterge editörün 30 Hz zamanlayıcısıyla beslenir: birkaç tik çalışsın.
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);

        ok &= saveSnapshot (*editor, outDir.getChildFile ("comp_sikistirma.png"));
    }

    processor.releaseResources();
    return ok ? 0 : 1;
}
