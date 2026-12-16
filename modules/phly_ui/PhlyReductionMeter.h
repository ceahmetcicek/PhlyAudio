#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
/**
    PhlyReductionMeter — kazanç azaltımı (GR) göstergesi.

        −4.2 dB                 (büyük değer + küçük birim)
        [■■■■■■□□□□□□□□□□□□]   (0 … 24 dB, soldan dolar; Ember)
        0     6    12      24
        GAIN REDUCTION          (etiket)

    Değer, modülün yayınladığı azaltımdan (dB, pozitif) beslenir; arayüz
    zamanlayıcısı `update()` çağırır. Görünen değer yükselişte anında,
    düşüşte sabit hızla (dB/s) iner — okunaklı, titremeyen bir çubuk.

    Tek başına PhlyComp editörü ve PhlyNest COMP kartı aynı bileşeni kullanır.
*/
class PhlyReductionMeter final : public juce::Component
{
public:
    PhlyReductionMeter();

    /** Gösterge ölçeğinin üst sınırı (dB). */
    static constexpr float maxReductionDb = 24.0f;

    /** Yeni ölçüm (dB, pozitif) + son çağrıdan bu yana geçen süre (s). */
    void update (float reductionDb, float elapsedSeconds);

    /** Soluk görünüm (ör. bypass'lı kart). */
    void setDimmed (bool shouldBeDimmed);

    void paint (juce::Graphics&) override;

private:
    float displayDb = 0.0f;
    bool dimmed = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyReductionMeter)
};
