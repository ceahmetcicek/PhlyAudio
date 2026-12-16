/*
    Geliştirici aracı (isteğe bağlı; varsayılan derlemede yer almaz):
    PhlyTransient editörünü ekrana açmadan PNG'ye çizer (varsayılan + preset).

    Derleme:  cmake -B build -DPHLY_BUILD_SNAPSHOTS=ON
              cmake --build build --config Release --target PhlyTransientSnapshot
    Kullanım: PhlyTransientSnapshot.exe <cikti-klasoru>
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

    PhlyTransientProcessor processor;
    bool ok = true;

    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        ok &= saveSnapshot (*editor, outDir.getChildFile ("transient_varsayilan.png"));
    }

    processor.getPresetManager().loadByName ("Drum Punch");

    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        ok &= saveSnapshot (*editor, outDir.getChildFile ("transient_davul.png"));
    }

    return ok ? 0 : 1;
}
