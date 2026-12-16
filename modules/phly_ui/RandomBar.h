#pragma once

#include <set>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "ModuleRandomizer.h"

namespace phly::ui
{
//==============================================================================
/**
    RandomBar — marka satırındaki fikir üreteci çubuğu (v1.0).

        [ RND ] [ VARY ] [ 50 % ]

    - **RND**  : parametreleri sıfırdan rastgeler (çıkışa dokunmaz).
    - **VARY** : mevcut ayarın etrafında sapar; sapma genişliği yandaki
                 kutudan ayarlanır (sürükle; çift tık %50).
    - Knob'a **sağ tık** → "Exclude from Random/Vary": işaretlenen
                 parametreyi üreteç bir daha yazmaz.

    PhlySynth'teki akışın efekt modüllerine taşınmış hâli; tek fark
    üretecin genel olması (`phly::core::ModuleRandomizer`).

    **Kalıcılık:** dışlama listesi ve miktar, ürün adıyla anahtarlanmış
    ortak ayar dosyasında (`%APPDATA%\\PhlyAudio\\random.settings`) yaşar.
    Neden projede değil: bunlar bir ÇALIŞMA TERCİHİDİR — "bu knob'a
    dokunma" dediğinizde bunun bir sonraki projede de geçerli olmasını
    beklersiniz; ayrıca preset "değişti" karşılaştırmasını kirletmez.
*/
class RandomBar final : public juce::Component
{
public:
    /** Çubuğun tercih edilen ölçüsü (marka satırına sığacak şekilde). */
    static constexpr int preferredWidth = 150;
    static constexpr int preferredHeight = 24;

    RandomBar (juce::AudioProcessorValueTreeState& state,
               const phly::core::ModuleType& type,
               juce::String pluginName);

    ~RandomBar() override;

    //==========================================================================
    /** Parametre üreteçten çıkarıldı mı? */
    bool isExcluded (const juce::String& paramId) const;

    /** Parametreyi üreteçten çıkarır / geri alır (kalıcı). */
    void setExcluded (const juce::String& paramId, bool excluded);

    /** Knob'ın sağ tık menüsü: değer girişi + dışlama. Menü gösterildiyse
        true döner (çağıran kendi değer girişini açmamalı).

        `showValueEntry` çağrısı knob'un kendi balonunu açar; buraya
        verilmesinin sebebi RandomBar'ın knob tipini bilmek zorunda
        kalmamasıdır. */
    bool showKnobMenu (const juce::String& paramId,
                       juce::Component* target,
                       std::function<void()> showValueEntry);

    //==========================================================================
    void resized() override;

private:
    void randomise (bool vary);
    void load();
    void save() const;

    juce::AudioProcessorValueTreeState& state;
    const phly::core::ModuleType& type;
    const juce::String pluginName;

    std::set<juce::String> excluded;
    float amount = 0.5f;

    juce::TextButton randomButton { "RND" }, varyButton { "VARY" };

    /** Sürüklenebilir miktar kutusu (ses parametresi değil: APVTS'e
        konsaydı DAW otomasyon listesini kirletirdi). */
    class AmountBox final : public juce::Component,
                            public juce::SettableTooltipClient
    {
    public:
        explicit AmountBox (RandomBar& ownerToEdit);

        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseDoubleClick (const juce::MouseEvent& e) override;

    private:
        RandomBar& owner;
        float dragStart = 0.5f;
    };

    AmountBox amountBox { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RandomBar)
};
} // namespace phly::ui
