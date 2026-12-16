/*
    Geliştirici aracı (isteğe bağlı; varsayılan derlemede yer almaz):
    PhlyEQ8 editörünü ekrana açmadan PNG'ye çizer (varsayılan + örnek ayar).

    Derleme:  cmake -B build -DPHLY_BUILD_SNAPSHOTS=ON
              cmake --build build --config Release --target PhlyEQ8Snapshot
    Kullanım: PhlyEQ8Snapshot.exe <cikti-klasoru>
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

void setParam (PhlyEQ8Processor& processor, const juce::String& id, float value)
{
    if (auto* parameter = processor.getParameters().getParameter (id))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}
} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    const auto outDir = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                 : juce::File::getCurrentWorkingDirectory();
    outDir.createDirectory();

    PhlyEQ8Processor processor;
    processor.prepareToPlay (48000.0, 512);
    bool ok = true;

    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        ok &= saveSnapshot (*editor, outDir.getChildFile ("eq8_varsayilan.png"));
    }

    // Örnek miks: low cut 40 Hz (48 dB/oct), bas rafı +3, 300 Hz çamur -4.5
    // (Q 1.4), 3 kHz varlık +2.5, tiz rafı +2 @ 10 kHz, high cut 16 kHz (24 dB).
    setParam (processor, "b1on", 1.0f);   setParam (processor, "b1freq", 40.0f);
    setParam (processor, "b1slope", 2.0f); // 48 dB/oct
    setParam (processor, "b8on", 1.0f);   setParam (processor, "b8freq", 16000.0f);
    setParam (processor, "b8slope", 1.0f); // 24 dB/oct
    setParam (processor, "b2on", 1.0f);   setParam (processor, "b2gain", 3.0f);
    setParam (processor, "b3on", 1.0f);   setParam (processor, "b3freq", 300.0f);
    setParam (processor, "b3gain", -4.5f); setParam (processor, "b3q", 1.4f);
    setParam (processor, "b6on", 1.0f);   setParam (processor, "b6gain", 2.5f);
    setParam (processor, "b7on", 1.0f);   setParam (processor, "b7freq", 10000.0f);
    setParam (processor, "b7gain", 2.0f);
    setParam (processor, "b7stereo", 2.0f); // tiz rafı yalnızca Side (açıklık)
    setParam (processor, "b2stereo", 1.0f); // bas rafı yalnızca Mid

    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        ok &= saveSnapshot (*editor, outDir.getChildFile ("eq8_ayarli.png"));

        // Spektrum: müzik benzeri sinyal (tonlar + gürültü) EQ'dan geçer;
        // panelin 30 Hz zamanlayıcısı birkaç tik çalışır.
        juce::AudioBuffer<float> audio (2, 512);
        juce::MidiBuffer midi;
        juce::Random random (11);
        double phase[5] {};
        const double freqs[5] { 45.0, 120.0, 650.0, 2800.0, 11000.0 };
        const float amps[5]   { 0.25f, 0.20f, 0.10f, 0.05f, 0.02f };

        for (int b = 0; b < 30; ++b)
        {
            for (int i = 0; i < audio.getNumSamples(); ++i)
            {
                float value = (random.nextFloat() - 0.5f) * 0.02f;

                for (int k = 0; k < 5; ++k)
                {
                    value += amps[k] * (float) std::sin (phase[k]);
                    phase[k] += juce::MathConstants<double>::twoPi * freqs[k] / 48000.0;
                }

                audio.setSample (0, i, value);
                audio.setSample (1, i, value);
            }

            processor.processBlock (audio, midi);
        }

        juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
        ok &= saveSnapshot (*editor, outDir.getChildFile ("eq8_spektrum.png"));
    }

    processor.releaseResources();
    return ok ? 0 : 1;
}
