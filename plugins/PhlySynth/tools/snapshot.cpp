/*
    Geliştirici aracı (isteğe bağlı; varsayılan derlemede yer almaz):
    PhlySynth editörünü ekrana açmadan PNG'ye çizer (varsayılan + preset).

    Derleme:  cmake -B build -DPHLY_BUILD_SNAPSHOTS=ON
              cmake --build build --config Release --target PhlySynthSnapshot
    Kullanım: PhlySynthSnapshot.exe <cikti-klasoru>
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

juce::TextButton* findTextButton (juce::Component& parent, const juce::String& text)
{
    for (auto* child : parent.getChildren())
    {
        if (auto* button = dynamic_cast<juce::TextButton*> (child))
            if (button->getButtonText() == text)
                return button;

        if (auto* found = findTextButton (*child, text))
            return found;
    }

    return nullptr;
}
} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    const auto outDir = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                 : juce::File::getCurrentWorkingDirectory();
    outDir.createDirectory();

    PhlySynthProcessor processor;
    bool ok = true;

    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        ok &= saveSnapshot (*editor, outDir.getChildFile ("synth_varsayilan.png"));

        if (auto* modTab = findTextButton (*editor, "MOD"))
        {
            if (modTab->onClick)
                modTab->onClick();

            ok &= saveSnapshot (*editor, outDir.getChildFile ("synth_mod.png"));
        }
        else
        {
            std::printf ("[HATA] MOD sekmesi bulunamadi\n");
            ok = false;
        }

    }

    // FX sekmesi (v0.3): palet + zincir. Uc modul eklenip YENI bir editor
    // acilir; kartlar editor kurulurken zincirden uretilir (zamanlayiciyi
    // beklemeye gerek kalmaz).
    processor.addFxModule ("drive");
    processor.addFxModule ("delay");
    processor.addFxModule ("reverb");

    // ARP piano roll: akoru tutup motoru birkac saniye calistir; gosterge
    // son 64 adimi gecmisten okur (snapshot bos "Hold a chord" yerine gercek
    // deseni gosterir).
    {
        auto setChoice = [&processor] (const char* id, int index)
        {
            if (auto* p = processor.getParameters().getParameter (id))
                p->setValueNotifyingHost (p->convertTo0to1 ((float) index));
        };

        setChoice ("arpOn", 1);
        setChoice ("arpMode", 0);      // Up
        setChoice ("arpRate", 6);      // 1/16
        setChoice ("arpOctaves", 2);   // 3 oktav

        processor.prepareToPlay (48000.0, 512);

        auto& keys = processor.getKeyboardState();
        keys.noteOn (1, 48, 0.8f);
        keys.noteOn (1, 52, 0.8f);
        keys.noteOn (1, 55, 0.8f);

        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;

        for (int block = 0; block < 900; ++block)
        {
            buffer.clear();
            midi.clear();
            processor.processBlock (buffer, midi);
        }

        keys.allNotesOff (1);
    }

    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());

        if (auto* arpTab = findTextButton (*editor, "ARP"))
        {
            if (arpTab->onClick)
                arpTab->onClick();

            ok &= saveSnapshot (*editor, outDir.getChildFile ("synth_arp.png"));
        }
        else
        {
            std::printf ("[HATA] ARP sekmesi bulunamadi\n");
            ok = false;
        }

        if (auto* fxTab = findTextButton (*editor, "FX"))
        {
            if (fxTab->onClick)
                fxTab->onClick();

            ok &= saveSnapshot (*editor, outDir.getChildFile ("synth_fx.png"));
        }
        else
        {
            std::printf ("[HATA] FX sekmesi bulunamadi\n");
            ok = false;
        }
    }

    processor.getPresetManager().loadByName ("Warm Saw");

    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
        ok &= saveSnapshot (*editor, outDir.getChildFile ("synth_warm_saw.png"));
    }

    return ok ? 0 : 1;
}
