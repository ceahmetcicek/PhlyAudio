#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"

class PhlyTransientProcessor;

//==============================================================================
/**
    PhlyTransient'in görsel arayüzü (v0.1).

    4 x 1 ızgara (attack, sustain, sensitivity, output).

    Knob'lar parametre tanımından beslenir (tek doğruluk kaynağı: phly_core).
*/
class PhlyTransientEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyTransientEditor (PhlyTransientProcessor& processorToControl);
    ~PhlyTransientEditor() override;

private:
    void paintContent (juce::Graphics& g) override;
    void layoutContent() override;

    static constexpr int numKnobs = 4;

    PhlyTransientProcessor& processor;

    std::array<PhlyKnob, numKnobs> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, numKnobs> attachments;

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyTransientEditor)
};
