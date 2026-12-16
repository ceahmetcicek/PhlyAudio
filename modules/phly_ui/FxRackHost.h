#pragma once

#include <juce_core/juce_core.h>

#include "Modulation.h"

namespace phly::ui
{
//==============================================================================
/** Bir slotun zincir içindeki adresi (bant + konum). Kalıcı kimlik (uid)
    değildir: yapı değişince adres değişir, uid değişmez. */
struct FxSlotAddress
{
    int band = -1;
    int slot = -1;

    bool isValid() const noexcept { return band >= 0 && slot >= 0; }
};

//==============================================================================
/**
    FxRackHost — modül kartlarının konuştuğu soyut host (v0.3).

    `ModuleCard` ve özel kart gövdeleri (bkz. CustomCards.h) PhlyNest'e özel
    yazılmıştı. PhlySynth'in FX sekmesi aynı kartları kullanacağı için kart
    artık somut bir işlemci değil, BU arayüzü tanır:

      - PhlyNest  : çok bantlı rack  → band = 0..4
      - PhlySynth : seri FX zinciri  → band daima 0

    Sözleşme:
      - Durumun tek doğruluk kaynağı host'un durum ağacıdır; kart yalnızca
        görünüm + etkileşimdir.
      - Kart tüm yazımları KALICI KİMLİK üzerinden yapar: her yazımdan önce
        `findSlot (uid)` ile güncel adresi sorar. Slot silinmişse yazmaz.
      - Yapısal yazımlar (bypass, slot silme) host tarafında tıksız (crossfade)
        uygulanmalıdır.
      - Çağrılar MESAJ iş parçacığındandır.

    Modülasyon (PhlyMotion) yalnızca PhlyNest'te vardır; bu yüzden modülasyon
    üyeleri saf sanal DEĞİL, "modülasyon yok" varsayılanıyla gelir. Host
    desteklemiyorsa kart halka çizmez ve route kurmaya çalışmaz.
*/
class FxRackHost
{
public:
    virtual ~FxRackHost() = default;

    //--- Yapı sorguları -------------------------------------------------------
    virtual juce::String getSlotTypeId (int band, int slot) const = 0;
    virtual FxSlotAddress findSlot (int uid) const = 0;
    virtual bool isSlotBypassed (int band, int slot) const = 0;
    virtual float getSlotParamValue (int band, int slot, int paramIndex) const = 0;

    //--- Yazımlar -------------------------------------------------------------
    virtual void setSlotParamValue (int band, int slot, int paramIndex, float value) = 0;
    virtual void setSlotBypassed (int band, int slot, bool shouldBypass) = 0;
    virtual void removeSlot (int band, int slot) = 0;

    /** Bir sürükleme = bir geri alma adımı: jest başlangıcı / bitişi. */
    virtual void beginEditGesture() = 0;
    virtual void endEditGesture() = 0;

    /** DAW otomasyon jesti: knob sürüklemesi boyunca tek başlangıç/bitiş.
        Varsayılan: yok (host DAW otomasyonu yayınlamıyorsa etkisiz). */
    virtual void beginSlotParamGesture (int /*band*/, int /*slot*/, int /*paramIndex*/) {}
    virtual void endSlotParamGesture (int /*band*/, int /*slot*/, int /*paramIndex*/) {}

    //--- Ses tarafı bilgisi ---------------------------------------------------
    /** Hazırlanmış örnekleme hızı (panellerin tepki eğrisi için); 0 = hazır değil. */
    virtual double getPreparedSampleRate() const noexcept = 0;

    /** Slotun kazanç azaltımı (dB, negatif); göstergesi olmayan modülde 0. */
    virtual float getSlotGainReduction (int uid) const = 0;

    //--- Modülasyon (varsayılan: desteklenmiyor) ------------------------------
    /** Host modülasyon sunuyor mu? false ise kart halka/route menüsü göstermez. */
    virtual bool supportsModulation() const noexcept { return false; }

    virtual float getModulationSourceValue (int /*sourceId*/) const { return 0.0f; }

    virtual bool addModulationRoute (int /*sourceId*/, int /*slotUid*/,
                                     int /*paramIndex*/, float /*depth*/) { return false; }

    virtual bool removeModulationRoutes (int /*targetUid*/, int /*paramIndex*/,
                                         bool /*targetIsBandGain*/, int /*sourceId*/ = 0) { return false; }

    /** Route yoksa `sourceId == 0` dönen bir nesne verilmelidir (sentinel):
        `ModulationRoute` varsayılanı sourceId = 1'dir, boş nesne DÖNDÜRÜLEMEZ. */
    virtual phly::core::ModulationRoute findModulationRoute (int /*targetUid*/, int /*paramIndex*/,
                                                            bool /*targetIsBandGain*/) const
    {
        phly::core::ModulationRoute none;
        none.sourceId = 0;
        return none;
    }
};
} // namespace phly::ui
