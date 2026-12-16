#pragma once

#include <map>
#include <set>

#include <juce_core/juce_core.h>

#include "PhlyModule.h"

namespace phly::core
{
//==============================================================================
/**
    ModuleRandomizer — her PhlyAudio modülü için fikir üreteci (v1.0).

    PhlySynth'in `SynthRandomizer`'ı synth'e özeldir (osilatör/filtre/zarf
    bilgisi gömülüdür). Efekt modülleri ise tek doğruluk kaynağından —
    `ModuleType` — tanımlı olduğu için GENEL bir üreteç yeter: her
    parametrenin aralığı, eğrisi (skew) ve türü zaten tanımda yazılı.

    Kurallar:
      - **Çıkış kazancına (`output`) asla dokunulmaz.** Fikir üretmek
        kulak patlatmamalı; seviye kullanıcınındır.
      - Sürekli parametreler, aralığın KENDİ EĞRİSİ üzerinden seçilir
        (`NormalisableRange::convertFrom0to1`): frekans gibi logaritmik
        aralıklarda alt bölge de adil pay alır, düz rastgele hep tiz
        değerler üretirdi.
      - Uçlardan kaçınılır (aralığın %8–%92'si): tam kapalı ya da tam açık
        bir değer çoğu zaman kullanılamaz bir sonuç verir.
      - `mix` içeren parametreler %15–%85 bandında kalır: tam kuru "efekt
        çalışmıyor", tam ıslak çoğu efektte kullanılamaz demektir.
      - Seçiciler eşit olasılıkla, anahtarlar %50.
      - `vary` kipinde sürekli değerler aralığın %18 × miktar kadarında
        sapar; ayrık değerler yalnızca küçük bir olasılıkla değişir —
        yoksa her "vary" patch'in karakterini baştan yazardı.

    Dışlanan parametreler (kullanıcının sağ tıkla sabitlediği) bu sınıfta
    DEĞİL, yazma yolunda süzülür (bkz. phly_ui/RandomBar.h): üretecin
    dengesi bozulmasın.
*/
class ModuleRandomizer
{
public:
    enum class Mode { randomize, vary };

    /** Yeni değerler (id -> değer); dokunulmayanlar sonuçta yer almaz.

        @param type    modül tanımı (parametrelerin tek doğruluk kaynağı)
        @param current `vary` kipinde taban alınacak güncel değerler
        @param amount  0.05 … 1.0 (yalnızca `vary`)
        @param random  tohumlanabilir üreteç (test tekrarlanabilirliği) */
    static std::map<juce::String, float> generate (const ModuleType& type,
                                                   const std::map<juce::String, float>& current,
                                                   Mode mode, float amount,
                                                   juce::Random& random);

    /** Dışlanan kimlikleri sonuçtan çıkarır (RANDOM ve VARY aynı listeyi
        kullanır). */
    static void removeExcluded (std::map<juce::String, float>& values,
                                const std::set<juce::String>& excluded);
};
} // namespace phly::core
