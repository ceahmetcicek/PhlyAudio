#pragma once

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"

class PhlyMeterProcessor;

//==============================================================================
/**
    PhlyMeter'in görsel arayüzü (v0.1).

    Özel ölçüm paneli:
      - Integrated / short-term / momentary LUFS çubukları
      - Örnek tepe (dBFS)
      - Korrelasyon (-1 .. +1)
      - Hedef (target) knob'u ve RESET düğmesi

    Değerler 20 Hz'de işlemciden kilitsiz okunur; çizim yalnızca önbelleği
    kullanır (ses iş parçacığıyla yarış yok).
*/
class PhlyMeterEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyMeterEditor (PhlyMeterProcessor& processorToControl);
    ~PhlyMeterEditor() override;

private:
    void paintContent (juce::Graphics& g) override;
    void layoutContent() override;
    void timerTick() override;

    PhlyMeterProcessor& processor;

    PhlyKnob targetKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> targetAttachment;
    juce::TextButton resetButton;

    // Son okunan değerler (timerTick günceller, paintContent çizer).
    float integratedLufs = -120.0f;
    float shortTermLufs  = -120.0f;
    float momentaryLufs  = -120.0f;
    float peakDb         = -120.0f;
    float correlation    = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyMeterEditor)
};
