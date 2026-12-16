#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

#include "PhlyLookAndFeel.h"
#include "PresetManager.h"

namespace phly::ui
{
//==============================================================================
/**
    PhlyEditorBase — PhlyAudio plugin pencerelerinin ortak iskeleti.

    Tüm marka plugin'lerinin paylaştığı davranış:
      - Sabit bir "referans tasarım" ölçüsü (ör. 440x360) içerikte yaşar;
        pencere büyüyüp küçülünce yalnızca ölçek dönüşümü güncellenir.
        En-boy oranı kilitlidir (0.8x–2.0x aralığında).
      - Carbon gradyan zemin + film greni + ince çerçeve.
      - Üst satır: marka yazısı (sol) + preset çubuğu (orta, isteğe bağlı)
        + sürüm (sağ).
      - Markalı LookAndFeel tüm ağaca uygulanır (tooltip balonu dahil).

    Alt sınıf yalnızca İÇERİĞİ yazar:
      - paintContent(): referans ölçü uzayında çizim
      - layoutContent(): referans ölçü uzayında yerleşim
      - timerTick(): isteğe bağlı periyodik güncelleme (startUiTimer ile)
*/
class PhlyEditorBase : public juce::AudioProcessorEditor,
                       private juce::Timer
{
public:
    PhlyEditorBase (juce::AudioProcessor& processor,
                    int referenceWidth, int referenceHeight,
                    juce::String versionText);
    ~PhlyEditorBase() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Ölçek sınırları (referans ölçüye oranla). */
    static constexpr float minUiScale = 0.8f;
    static constexpr float maxUiScale = 2.0f;

    /** Pencereyi verilen orana ayarlar ve oranı KALICI olarak kaydeder
        (tüm PhlyAudio plugin'leri aynı ayarı paylaşır). */
    void setUiScale (float scale);

    /** Pencerenin şu anki oranı (referans ölçüye göre). */
    float getUiScale() const noexcept;

    /** Kaydedilmiş arayüz ölçeği; hiç ayarlanmamışsa 1.0. */
    float loadStoredUiScale() const;

    /** Ölçek menüsünü açar (%80…%200). Alt sınıf kendi ayar düğmesinden de
        çağırabilir; taban sınıf zemine sağ tıkta zaten açar. */
    void showUiScaleMenu (juce::Component* target = nullptr);

    //==========================================================================
    /** Boş zemine sağ tık: arayüz ölçeği menüsü. */
    void mouseDown (const juce::MouseEvent& e) override;

protected:
    /** Ölçeğin kaydedileceği anahtar. Varsayılan TÜM ürünlerde ortaktır;
        bir plugin kendi ölçeğini ayrı tutmak isterse bunu ezer
        (ör. PhlySynth: "uiScale.PhlySynth"). */
    virtual juce::String uiScaleKeyName() const { return "uiScale"; }

    // --- Alt sınıfın dolduracağı kancalar ------------------------------------
    virtual void paintContent (juce::Graphics& g) = 0;  // referans ölçü uzayında
    virtual void layoutContent() = 0;                   // referans ölçü uzayında
    virtual void timerTick() {}                         // isteğe bağlı

    /** İçerik katmanı (referans ölçüde): bileşenler bunun içine eklenir. */
    juce::Component& contentLayer() noexcept { return content; }

    /** Periyodik güncellemeyi başlatır (ör. seviye göstergesi: 30 Hz). */
    void startUiTimer (int hz) { startTimerHz (hz); }

    /** Marka satırına preset çubuğunu yerleştirir (marka yazısı ile sürüm
        arasında). Yönetici işlemcide yaşar ve editörden uzun yaşar. */
    void setPresetManager (phly::core::PresetManager& manager);

    /** Marka satırının sağına fikir üreteci çubuğunu koyar; preset çubuğu
        buna göre daralır. İki çubuk da aynı satırda yaşadığı için
        yerleşimleri tek yerden hesaplanır. */
    void setRandomBar (std::unique_ptr<juce::Component> bar, int barWidth);

    int referenceWidth() const noexcept  { return refW; }
    int referenceHeight() const noexcept { return refH; }

private:
    //==========================================================================
    /** Zamanlayıcı: alt sınıfın timerTick() kancasına bağlanır. */
    void timerCallback() override final { timerTick(); }

    /** Zemin + gren + alt sınıf içeriği + çerçeve + marka satırı. */
    void paintFullContent (juce::Graphics& g);

    /** Tüm görsel içeriği barındıran, ölçeklenen katman. */
    class Content final : public juce::Component
    {
    public:
        explicit Content (PhlyEditorBase& ownerToPaint) : owner (ownerToPaint) {}

        void paint (juce::Graphics& g) override { owner.paintFullContent (g); }

    private:
        PhlyEditorBase& owner;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Content)
    };

    const int refW, refH;
    const juce::String version;



    PhlyLookAndFeel lookAndFeel;
    Content content { *this };
    /** Preset + fikir üreteci çubuklarını birlikte yerleştirir. */
    void layoutBrandRow();

    std::unique_ptr<juce::Component> presetBar;
    std::unique_ptr<juce::Component> randomBar;
    int randomBarWidth = 0;
    juce::TooltipWindow tooltipWindow { this, 600 };
    juce::Image grainTexture; // hafif film greni dokusu (tek sefer üretilir)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyEditorBase)
};
} // namespace phly::ui
