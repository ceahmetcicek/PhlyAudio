#pragma once

#include <juce_core/juce_core.h>

namespace phly::ui
{
//==============================================================================
/**
    PhlyParamAccess — özel modül panellerinin (ör. EQ8) parametre köprüsü.

    Aynı panel iki yerde çalışır:
      - tek başına plugin: APVTS parametreleri (DAW otomasyonu, jestler),
      - PhlyNest kartı: rack slotu (işlemcinin ağacı, geri alma).
    Panel yalnızca bu arayüzü bilir; değerler GERÇEK birimlerdedir (Hz, dB,
    Q, seçenek indeksi) ve indeksler modül tanımındaki (ModuleType.params)
    sıradır.

    Jestler: sürükleme başında `beginGesture`, sonunda `endGesture`. Tek
    başına plugin'de DAW otomasyon jesti; PhlyNest'te tek bir geri alma
    adımı (birden çok parametre birlikte değişse bile).
*/
class PhlyParamAccess
{
public:
    virtual ~PhlyParamAccess() = default;

    virtual float get (int index) const = 0;
    virtual void set (int index, float value) = 0;

    virtual void beginGesture() {}
    virtual void endGesture() {}
};
} // namespace phly::ui
