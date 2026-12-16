/*
    Geliştirici aracı (isteğe bağlı; varsayılan derlemede yer almaz):
    PhlyFlanger editörünü ekrana açmadan PNG'ye çizer (varsayılan + preset).

    Derleme:  cmake -B build -DPHLY_BUILD_SNAPSHOTS=ON
              cmake --build build --config Release --target PhlyFlangerSnapshot
    Kullanım: PhlyFlangerSnapshot.exe <cikti-klasoru>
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

    PhlyFlangerProcessor processor;
    bool ok = true;

    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        ok &= saveSnapshot (*editor, outDir.getChildFile ("flanger_varsayilan.png"));
    }

    processor.getPresetManager().loadByName ("Jet Sweep");

    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        ok &= saveSnapshot (*editor, outDir.getChildFile ("flanger_jet.png"));
    }

    return ok ? 0 : 1;
}
