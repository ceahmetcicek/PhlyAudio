#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"

class PhlyFlangerProcessor;

//==============================================================================
/**
    PhlyFlanger'ın görsel arayüzü (v0.1).

    4 x 2 ızgara (yedi knob + kademe seçicisi):

        [ RATE   ] [ DEPTH ] [ DELAY  ] [ FEEDBACK ]
        [ SPREAD ] [ MIX   ] [ OUTPUT ]

    Üst sıra tarağın kendisini (hız, derinlik, gecikme, rezonans), alt sıra
    stereo'yu ve harmanı toplar.
*/
class PhlyFlangerEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyFlangerEditor (PhlyFlangerProcessor& processorToControl);
    ~PhlyFlangerEditor() override;

private:
    void paintContent (juce::Graphics& g) override;
    void layoutContent() override;

    static constexpr int numKnobs = 7; // rate, depth, delay, feedback, spread, mix, output

    PhlyFlangerProcessor& processor;

    std::array<PhlyKnob, numKnobs> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, numKnobs> attachments;

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyFlangerEditor)
};
