#pragma once

#include <atomic>

#include <juce_audio_processors/juce_audio_processors.h>

#include "PhlyModule.h"

//==============================================================================
/**
    FX otomasyonu — DAW'un görebildiği 48 sabit parametre (6 yuva x 8 parametre).

    Neden sabit yuvalar: host parametre listesi proje açılışında sabitlenir;
    zincire modül eklemek parametre sayısını değiştiremez. Bu yüzden her yuva
    için 8 "boş" parametre ayrılır ve hedefleri zincir değiştikçe GÜNCELLENİR
    (kimlikler `fxSlot1Param1` ... `fxSlot6Param8` sabit kalır).

    İş parçacığı sözleşmesi:
      - `setTarget` / `setRealValue`: mesaj iş parçacığı (zincir kurma).
      - `getName` / `getText` / `getNumSteps`: host, herhangi bir iş parçacığı;
        hedef tanımı yalnızca atomik işaretçiyle okunur, ağaca dokunulmaz.
      - `getTargetUid` / `getTargetDescriptor`: ses iş parçacığı (güvenli).

    Değer aralığı her parametrede 0…1'dir (normalize). Gerçek modül değeri
    (ör. -6 dB) hedef tanımın `range` alanından türetilir.
*/
namespace phly::synth
{
//==============================================================================
class FxAutomationParameter final : public juce::AudioParameterFloat
{
public:
    static constexpr int numSlots  = 6;
    static constexpr int numParams = 8;
    static constexpr int numTotal  = numSlots * numParams;

    /** "fxSlot1Param1" — host otomasyon kimliği; yuva sırası değişse de sabit. */
    static juce::String parameterId (int slotIndex, int paramIndex);
    static juce::String parameterName (int slotIndex, int paramIndex);

    FxAutomationParameter (int slotIndex, int paramIndex);
    ~FxAutomationParameter() override = default;

    //--- Zincir hedefi (mesaj iş parçacığı) -----------------------------------
    void setTarget (int newUid, const phly::core::ParamDescriptor* newDescriptor) noexcept;
    void clearTarget() noexcept;

    /** Gerçek modül değerini (ör. -6 dB) host'a bildirir (mesaj iş parçacığı). */
    void setRealValue (float realValue);

    //--- Ses iş parçacığı sorguları -------------------------------------------
    int getSlotIndex() const noexcept { return slot; }
    int getParamIndex() const noexcept { return param; }

    int getTargetUid() const noexcept
    {
        return targetUid.load (std::memory_order_acquire);
    }

    const phly::core::ParamDescriptor* getTargetDescriptor() const noexcept
    {
        return targetDescriptor.load (std::memory_order_acquire);
    }

    //--- juce::AudioProcessorParameter ---------------------------------------
    juce::String getName (int maximumStringLength) const override;
    juce::String getLabel() const override;
    juce::String getText (float value, int maximumStringLength) const override;
    int getNumSteps() const override;

private:
    const int slot;
    const int param;

    std::atomic<int> targetUid { 0 };
    std::atomic<const phly::core::ParamDescriptor*> targetDescriptor { nullptr };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FxAutomationParameter)
};
} // namespace phly::synth
