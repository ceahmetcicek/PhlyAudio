#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"

class PhlyTapeProcessor;

//==============================================================================
/**
    PhlyTape'in görsel arayüzü (v0.1).

    3 x 2 ızgara (drive, tone, wow, flutter, mix, output).

    Knob'lar parametre tanımından beslenir (tek doğruluk kaynağı: phly_core).
*/
class PhlyTapeEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyTapeEditor (PhlyTapeProcessor& processorToControl);
    ~PhlyTapeEditor() override;

private:
    void paintContent (juce::Graphics& g) override;
    void layoutContent() override;

    static constexpr int numKnobs = 6;

    PhlyTapeProcessor& processor;

    std::array<PhlyKnob, numKnobs> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, numKnobs> attachments;

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyTapeEditor)
};
