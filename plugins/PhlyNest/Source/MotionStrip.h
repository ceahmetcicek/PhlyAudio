#pragma once

#include <array>
#include <functional>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "Modulation.h"
#include "PhlyKnob.h"

class PhlyNestProcessor;

//==============================================================================
/**
    ModSourceChip — modülasyon kaynağı çipi (LFO 1-4, ENV).

        [ ~ LFO 1 ·········•··· ]

    - Sürükle: bir knob'un üzerine bırakınca route kurulur
      ("mod:<sourceId>" açıklaması; hedefi ModuleCard çözer).
    - Tıkla: kaynağı "seçili" yapar (sonraki knob tıklaması route kurar;
      sürükleyemeyen kullanıcı için ikinci yol). Seçili çipe ikinci tık
      kaynak ayarlarını (inspector) açar.
    - Canlı değer: çipin altında ince bir gösterge (LFO −1..1, ENV 0..1).
*/
class ModSourceChip final : public juce::Component,
                            public juce::SettableTooltipClient
{
public:
    ModSourceChip (int sourceIdToUse, juce::String labelToUse);

    int getSourceId() const noexcept { return sourceId; }

    void setArmed (bool shouldBeArmed);
    void setLiveValue (float value); // LFO −1..1, ENV 0..1

    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit  (const juce::MouseEvent&) override;
    void mouseDown  (const juce::MouseEvent&) override;
    void mouseDrag  (const juce::MouseEvent&) override;
    void mouseUp    (const juce::MouseEvent&) override;

private:
    const int sourceId;
    const juce::String label;

    float liveValue = 0.0f;
    bool armed = false;
    bool hovered = false;
    bool dragStarted = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModSourceChip)
};

//==============================================================================
/**
    MotionStrip — PhlyNest'in modülasyon şeridi (PhlyMotion A4).

        M O T I O N     [~ LFO 1][~ LFO 2][~ LFO 3][~ LFO 4][ENV]
                        MACRO 1  MACRO 2  MACRO 3  MACRO 4      3 ROUTES [CLEAR]

    - Kaynak çipleri: bir knob'a sürükle (ya da çipe sonra knob'a tıkla) →
      route. Çiplerin canlı değeri 30 Hz tazelenir.
    - Makro knob'ları doğrudan APVTS parametreleridir (DAW otomasyonu).
    - CLEAR: tüm route'ları siler (tek geri alma adımı).

    Hedef tarafı ModuleCard'dadır: knob'lar bırakma hedefi olur ve route'lu
    knob'ların çevresinde Ember halka çizilir.
*/
class MotionStrip final : public juce::Component
{
public:
    explicit MotionStrip (PhlyNestProcessor& processorToControl);
    ~MotionStrip() override;

    static constexpr int preferredHeight = 118;

    /** Seçili (armed) kaynak; yoksa 0. Knob tıklamasıyla route kurmak için. */
    int getArmedSource() const noexcept { return armedSource; }
    void clearArmedSource();

    /** Route sayısı / kaynak değerleri değişti: editör zamanlayıcısı çağırır. */
    void updateLiveValues();

    /** Route listesi değişti (sayaç + CLEAR durumu). */
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void setArmedSource (int sourceId);
    void openInspector (int sourceId);

    PhlyNestProcessor& processor;

    juce::OwnedArray<ModSourceChip> chips;
    std::array<PhlyKnob, phly::core::numMacros> macroKnobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, phly::core::numMacros> macroAttachments;

    juce::TextButton clearButton { "CLEAR" };
    juce::Component::SafePointer<juce::CallOutBox> inspectorBox;
    int armedSource = 0;
    int shownRouteCount = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MotionStrip)
};
