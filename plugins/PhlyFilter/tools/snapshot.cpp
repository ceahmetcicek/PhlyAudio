/*
    Gecici gelistirici araci: PhlyFilter editorunu ekrana acmadan PNG'ye cizer.
    Ekran goruntusu derlemesi icin kullanilir; kalici hedef degildir.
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
} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    const auto outDir = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                 : juce::File::getCurrentWorkingDirectory();
    outDir.createDirectory();

    PhlyFilterProcessor processor;
    processor.prepareToPlay (48000.0, 512);
    processor.getPresetManager().loadByName ("Low-pass 2 kHz");

    bool ok = true;

    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        ok &= saveSnapshot (*editor, outDir.getChildFile ("filter_ui.png"));
    }

    processor.releaseResources();
    return ok ? 0 : 1;
}
