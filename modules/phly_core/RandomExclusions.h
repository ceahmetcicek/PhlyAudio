#pragma once

#include <map>
#include <set>

#include <juce_core/juce_core.h>

namespace phly::core
{
//==============================================================================
/**
    Random/Vary üretecinden çıkarılan parametreler (v0.7.1).

    Kullanıcı bir knob'a sağ tıklayıp "Exclude from Random/Vary" derse, o
    parametre bir daha üreteç tarafından yazılmaz. Liste kimlik (id)
    düzeyindedir: hem RANDOM hem VARY aynı listeyi kullanır.

    Neden kimlik, neden değer değil? Üreteç zaten id -> değer haritası
    döndürür; dışlama tek yerde, yazma yolunda süzülür. Böylece üretecin
    olasılık/dengesi (en az bir osilatör duyulur, çıkış kazancı sabit ...)
    bozulmadan kalır; sadece kullanıcının sabitlediği parametre atlanır.

    Kalıcılık: liste APVTS ağacının DIŞINDA, plugin durum XML'inde
    ("RANDOM" düğümü) tutulur. Böylece preset seçimi "değişti" göstergesini
    etkilemez; proje kaydıyla birlikte taşınır.
*/
namespace RandomExclusions
{
    /** "cutoffA, wave1" -> {"cutoffA", "wave1"}; boş parçalar atılır. */
    std::set<juce::String> parse (const juce::String& text);

    /** Kimlik kümesi -> "cutoffA,wave1" (sıralı; boşsa boş metin). */
    juce::String encode (const std::set<juce::String>& ids);

    /** Üreteç çıktısından çıkarılmış kimlikleri siler. */
    void removeExcluded (std::map<juce::String, float>& patch,
                         const std::set<juce::String>& excluded);
}
} // namespace phly::core
