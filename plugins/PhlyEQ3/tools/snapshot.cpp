/*
    Geliştirici aracı (isteğe bağlı; varsayılan derlemede yer almaz):
    PhlyEQ3 editörünü ekrana açmadan PNG'ye çizer (varsayılanlar + örnek ayar).

    Derleme:  cmake -B build -DPHLY_BUILD_SNAPSHOTS=ON
              cmake --build build --config Release --target PhlyEQ3Snapshot
    Kullanım: PhlyEQ3Snapshot.exe <cikti-klasoru>
*/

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

void setParam (PhlyEQ3Processor& processor, const juce::String& id, float value)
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

    PhlyEQ3Processor processor;
    bool ok = true;

    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        ok &= saveSnapshot (*editor, outDir.getChildFile ("eq3_varsayilan.png"));
    }

    // Örnek ayar: bas +4.5 dB @ 80 Hz, orta -3 dB @ 2.5 kHz, tiz +2 dB @ 12 kHz.
    setParam (processor, "low", 4.5f);
    setParam (processor, "lowfreq", 80.0f);
    setParam (processor, "mid", -3.0f);
    setParam (processor, "midfreq", 2500.0f);
    setParam (processor, "high", 2.0f);
    setParam (processor, "highfreq", 12000.0f);

    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        ok &= saveSnapshot (*editor, outDir.getChildFile ("eq3_ayarli.png"));
    }

    return ok ? 0 : 1;
}
