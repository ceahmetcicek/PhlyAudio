/*
    Geliştirici aracı (isteğe bağlı; varsayılan derlemede yer almaz):
    Marka fontunun (Manrope statik 400/700) JUCE içinde doğru yüklendiğini,
    iki ağırlığın gerçekten farklı çizildiğini ve önemli simgelerin
    (∞, Ø, Türkçe karakterler) çizilebildiğini PNG + piksel sayımı ile doğrular.

    Derleme:  cmake -B build -DPHLY_BUILD_FONTCHECK=ON
              cmake --build build --config Release --target PhlyFontCheck
*/

#include <juce_events/juce_events.h>
#include <juce_graphics/juce_graphics.h>

#include "PhlyTheme.h"

#include <cstdio>

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    std::printf("--- PhlyAudio font dogrulama ---\n");

    auto regular = phly::ui::brandTypeface (false);
    auto bold    = phly::ui::brandTypeface (true);

    if (regular == nullptr || bold == nullptr)
    {
        std::printf("HATA: typeface olusturulamadi!\n");
        return 1;
    }

    std::printf("Regular: %s\n", regular->getName().toRawUTF8());
    std::printf("Bold:    %s\n", bold->getName().toRawUTF8());
    std::printf("Ayni nesne mi (0 olmali): %d\n", (int) (regular == bold));
    std::printf("Degisken eksen sayisi (statikte 0 olmali): %d\n",
                (int) regular->getSupportedVariables().size());

    // --- Sayisal dogrulama: 400 ile 700 cizimi farkli mi? ----------------------
    {
        auto measureInk = [] (const juce::Font& f)
        {
            juce::Image tiny (juce::Image::RGB, 200, 140, true);

            {
                juce::Graphics tg (tiny);
                tg.fillAll (juce::Colours::black);
                tg.setColour (juce::Colours::white);
                tg.setFont (f);
                tg.drawText ("Ag", 0, 0, 200, 140, juce::Justification::centred);
            }

            int ink = 0;

            for (int py = 0; py < tiny.getHeight(); ++py)
                for (int px = 0; px < tiny.getWidth(); ++px)
                    if (tiny.getPixelAt (px, py).getBrightness() > 0.35f)
                        ++ink;

            return ink;
        };

        const auto inkRegular = measureInk (phly::ui::font (100.0f, false));
        const auto inkBold    = measureInk (phly::ui::font (100.0f, true));

        std::printf("advance normal: %.2f  kalin: %.2f\n",
                    juce::TextLayout::getStringWidth (phly::ui::font (100.0f, false), "Ag"),
                    juce::TextLayout::getStringWidth (phly::ui::font (100.0f, true), "Ag"));
        std::printf("ink normal=%d  kalin=%d  (kalin > normal olmali)\n", inkRegular, inkBold);
    }

    // --- Test gorseli ----------------------------------------------------------
    juce::Image img (juce::Image::RGB, 1000, 480, true);

    {
        juce::Graphics g (img);
        g.fillAll (juce::Colours::black);

        struct Row
        {
            juce::String text;
            float size;
            bool bold;
        };

        const auto oSlash   = juce::String::charToString (static_cast<juce::juce_wchar> (0x00D8));
        const auto infinity = juce::String::charToString (static_cast<juce::juce_wchar> (0x221E));

        // Turkce karakterler de uretim yolundaki gibi charToString ile kurulur.
        juce::String turkish;

        for (auto cp : { 0x015F, 0x011F, 0x0131, 0x0130, 0x015E, 0x011E,
                         0x00F6, 0x00E7, 0x00FC, 0x00D6, 0x00C7, 0x00DC })
            turkish += juce::String::charToString (static_cast<juce::juce_wchar> (cp));

        const Row rows[] =
        {
            { "PhlyAudio marka fontu: Manrope (statik 400/700)",          17.0f, false },
            { "PhlyGain   +0.00 dB   (normal 400)",                       30.0f, false },
            { "PhlyGain   +0.00 dB   (kalin 700)",                        30.0f, true  },
            { "-" + infinity + " dB      " + oSlash + "   (sembol testi)", 30.0f, true  },
            { "MUTE   INVERT   GAIN   (buton yazi tipi)",                 15.0f, true  },
            { "-100.0 dB   -6.50 dB   +24.00 dB   (olcum degerleri)",     13.0f, false },
            { turkish + "  (Turkce karakterler)",                         18.0f, false },
            { "P H L Y A U D I O   -   mix with confidence",              14.0f, false },
        };

        float y = 30.0f;

        for (const auto& r : rows)
        {
            g.setColour (juce::Colours::white);
            g.setFont (phly::ui::font (r.size, r.bold));
            g.drawText (r.text, juce::Rectangle<float> (30.0f, y, 940.0f, r.size * 1.6f),
                        juce::Justification::centredLeft);

            y += r.size * 1.8f + 14.0f;
        }
    }

    // --- PNG yaz ---------------------------------------------------------------
    const juce::File output ("C:/Users/PhreePhly/AppData/Local/Temp/opencode/fonts/fontcheck.png");
    output.deleteFile();

    juce::FileOutputStream os (output);

    if (! os.openedOk())
    {
        std::printf("HATA: PNG yazilamadi: %s\n", output.getFullPathName().toRawUTF8());
        return 1;
    }

    juce::PNGImageFormat png;
    const bool ok = png.writeImageToStream (img, os);

    std::printf("PNG: %s (%s)\n", output.getFullPathName().toRawUTF8(), ok ? "OK" : "BASARISIZ");

    return ok ? 0 : 1;
}
