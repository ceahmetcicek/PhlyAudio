#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"
#include "PhlyReductionMeter.h"

class PhlyLimitProcessor;

//==============================================================================
/**
    PhlyLimit'in görsel arayüzü (v0.1).

    İskelet: phly::ui::PhlyEditorBase (ölçekleme, film greni, marka başlığı,
    preset çubuğu). İçerik — 3 x 2 ızgara:

        [ INPUT ] [ CEILING ] [ RELEASE        ]
        [ CLEAN | WARM      ] [ GAIN REDUCTION ]

    Karakter tek bir "choice" parametresidir; iki radyo düğmesi (seçili olan
    yanar). GR göstergesi 30 Hz tazelenir.
*/
class PhlyLimitEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyLimitEditor (PhlyLimitProcessor& processorToControl);
    ~PhlyLimitEditor() override;

private:
    void paintContent (juce::Graphics& g) override;
    void layoutContent() override;
    void timerTick() override;

    /** Karakter değerinden düğme işaretleri (otomasyon/preset yüklemede de doğru). */
    void applyCharacterToButtons (float value);

    static constexpr int numKnobs = 3; // input, ceiling, release

    PhlyLimitProcessor& processor;

    std::array<PhlyKnob, numKnobs> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, numKnobs> attachments;

    std::array<juce::TextButton, 2> characterButtons;
    juce::ParameterAttachment characterAttachment;

    PhlyReductionMeter reductionMeter;

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyLimitEditor)
};
