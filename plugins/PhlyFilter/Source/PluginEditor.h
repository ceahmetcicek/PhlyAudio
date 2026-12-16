#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"

class PhlyFilterProcessor;

//==============================================================================
/**
    PhlyFilter'ın görsel arayüzü (v0.1).

    İskelet: phly::ui::PhlyEditorBase (ölçekleme, film greni, marka başlığı).
    İçerik:
      - İki marka knob'u: CUTOFF (log, 20 Hz ... 20 kHz) + RESONANCE (%0 ... %100)
      - Alt şeritte: LP / HP mod seçici (iki düğme, tek "choice" parametresi)
*/
class PhlyFilterEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyFilterEditor (PhlyFilterProcessor& processorToControl);
    ~PhlyFilterEditor() override;

private:
    //==========================================================================
    void paintContent (juce::Graphics& g) override; // referans ölçüde içerik
    void layoutContent() override;                  // referans ölçüde yerleşim

    /** Mod değerine göre LP/HP düğmelerini işaretler (0 = LP, 1 = HP).

        ParameterAttachment mesaj iş parçacığında çağırır; düğme görünümü her
        zaman parametreden türetilir (otomasyon/preset yüklemede de doğru). */
    void applyModeToButtons (float modeValue);

    PhlyFilterProcessor& processor;

    PhlyKnob cutoffSlider;
    PhlyKnob resonanceSlider;
    juce::TextButton lowPassButton;
    juce::TextButton highPassButton;

    juce::AudioProcessorValueTreeState::SliderAttachment cutoffAttachment;
    juce::AudioProcessorValueTreeState::SliderAttachment resonanceAttachment;

    // Mod bir "seçim" parametresi; hazır düğme bağlantısı olmadığı için
    // JUCE'nin genel ParameterAttachment'ı iki düğmeyi tek parametreye bağlar.
    juce::ParameterAttachment modeAttachment;

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyFilterEditor)
};
