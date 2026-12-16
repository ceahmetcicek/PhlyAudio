#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"
#include "PhlyReductionMeter.h"

class PhlyDeEsserProcessor;

//==============================================================================
/**
    PhlyDeEsser'in görsel arayüzü (v0.1).

    4 x 2 ızgara (altı knob + Listen düğmesi + kazanç azaltımı göstergesi).

    Knob'lar parametre tanımından beslenir (tek doğruluk kaynağı: phly_core).
*/
class PhlyDeEsserEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyDeEsserEditor (PhlyDeEsserProcessor& processorToControl);
    ~PhlyDeEsserEditor() override;

private:
    void paintContent (juce::Graphics& g) override;
    void layoutContent() override;
    void timerTick() override;


    static constexpr int numKnobs = 6;

    PhlyDeEsserProcessor& processor;

    std::array<PhlyKnob, numKnobs> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, numKnobs> attachments;
    juce::TextButton listenButton { "LISTEN" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> listenAttachment;
    PhlyReductionMeter reductionMeter;

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyDeEsserEditor)
};
