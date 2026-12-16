#pragma once

#include <juce_graphics/juce_graphics.h>

// Marka fontu ikili veri olarak gomulu gelir (bkz. CMake: PhlyUiAssets).
#include <PhlyUiAssets.h>

//==============================================================================
/**
    PhlyAudio tasarım dili v0.1 — "Phly Carbon" paleti.

    Fikir:
      - Koyu, sıcak-gri "kömür" zemin  -> sakin, premium, gözü yormayan alan
      - Sıcak amber vurgu ("Phly Ember") -> analog lamba/tüp parıltısı çağrışımı
      - Net geometri, sade tipografi     -> modern hassasiyet

    Not (Aşama 5a, 19 Ekim): Bu dosya artık ortak `modules/phly_ui`
    kütüphanesinde yaşıyor; tüm PhlyAudio plugin'leri tek kaynaktan beslenir.
*/
namespace phly::ui
{
    // --- Renkler --------------------------------------------------------------
    inline const juce::Colour colBackgroundTop    { 0xff1b1d22 };  // Carbon (üst)
    inline const juce::Colour colBackgroundBottom { 0xff101115 };  // Carbon (alt)
    inline const juce::Colour colAccent           { 0xffff8a3c };  // Ember
    inline const juce::Colour colAccentBright     { 0xffffb066 };  // Ember (aktif)
    inline const juce::Colour colTrack            { 0xff2b2e35 };  // yay izi
    inline const juce::Colour colKnobTop          { 0xff2d3037 };  // knob gövdesi (üst)
    inline const juce::Colour colKnobBottom       { 0xff1c1e23 };  // knob gövdesi (alt)
    inline const juce::Colour colText             { 0xffe9eaee };  // ana metin
    inline const juce::Colour colTextMuted        { 0x80e9eaee };  // ikincil metin (yarı saydam)
    inline const juce::Colour colControlFill      { 0xff23262c };  // düğme zemini
    inline const juce::Colour colControlBorder    { 0x1ae9eaee };  // düğme çerçevesi (%10 beyaz)

    // --- Tipografi ------------------------------------------------------------
    /** Marka fontu: Manrope (OFL lisansıyla paketli).
        Ağırlıklar, resmî değişken fonttan fontTools ile üretilmiş statik
        dosyalardır: normal = 400 (ManropeRegular.ttf), kalın = 700
        (ManropeBold.ttf). Lisans: modules/phly_ui/fonts/Manrope-OFL.txt
        BinaryData sayesinde arayüz her makinede birebir aynı görünür;
        sistem fontuna bağımlılık yoktur. */
    inline juce::Typeface::Ptr brandTypeface (bool bold = false)
    {
        static const auto regular =
            juce::Typeface::createSystemTypefaceFor (PhlyUiAssets::ManropeRegular_ttf,
                                                     PhlyUiAssets::ManropeRegular_ttfSize);

        static const auto boldFace =
            juce::Typeface::createSystemTypefaceFor (PhlyUiAssets::ManropeBold_ttf,
                                                     PhlyUiAssets::ManropeBold_ttfSize);

        return bold ? boldFace : regular;
    }

    /** Okunabilirlik tabanı: marka arayüzlerinde hiçbir yazı bunun altına
        inmez. Mikro etiketler (8.5-9.5 pt) %100 ölçekte zar zor okunuyordu;
        taban tek yerden yükseltilir ki tüm plugin'ler birlikte düzelsin. */
    inline constexpr float minFontHeight = 10.5f;

    /** Marka yazı tipi ayarları (FontOptions) — AttributedString gibi doğrudan
        FontOptions isteyen yerlerde kullanılır. */
    inline juce::FontOptions fontOptions (float height, bool bold = false)
    {
        return juce::FontOptions (brandTypeface (bold)).withHeight (juce::jmax (minFontHeight, height));
    }

    /** PhlyAudio arayüzlerinin ortak yazı tipi üreticisi. */
    inline juce::Font font (float height, bool bold = false)
    {
        return juce::Font (fontOptions (height, bold));
    }
}
