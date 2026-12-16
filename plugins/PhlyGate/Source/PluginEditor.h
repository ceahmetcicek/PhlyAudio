#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"
#include "PhlyReductionMeter.h"

class PhlyGateProcessor;

//==============================================================================
/**
    PhlyGate'in görsel arayüzü (v0.1).

    4 x 2 ızgara (yedi knob + kazanç azaltımı göstergesi):

        [ THRESHOLD ] [ RANGE  ] [ ATTACK ] [ HOLD   ]
        [ RELEASE   ] [ SC HP  ] [ OUTPUT ] [ GATE   ]

    Üst sıra kapının eşiğini ve zamanlamasını, alt sıra kapanma/yeniden
    açılma davranışını toplar. Gösterge 30 Hz'de işlemciden okunur.
*/
class PhlyGateEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyGateEditor (PhlyGateProcessor& processorToControl);
    ~PhlyGateEditor() override;

private:
    void paintContent (juce::Graphics& g) override;
    void layoutContent() override;
    void timerTick() override;

    static constexpr int numKnobs = 7; // threshold, range, attack, hold, release, sidechain, output

    PhlyGateProcessor& processor;

    std::array<PhlyKnob, numKnobs> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, numKnobs> attachments;
    PhlyReductionMeter reductionMeter;

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyGateEditor)
};
