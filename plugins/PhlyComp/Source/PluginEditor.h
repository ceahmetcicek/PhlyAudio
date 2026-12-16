#pragma once

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"
#include "PhlyReductionMeter.h"

class PhlyCompProcessor;

//==============================================================================
/**
    PhlyComp'un görsel arayüzü (v0.1).

    İskelet: phly::ui::PhlyEditorBase (ölçekleme, film greni, marka başlığı).
    İçerik — 3 x 2 ızgara:

        [ THRESHOLD ] [ RATIO  ] [ ATTACK         ]
        [ RELEASE   ] [ MAKEUP ] [ GAIN REDUCTION ]

    Knob'lar modül tanımından beslenir (gösterim biçimleri phly_core'da);
    GR göstergesi 30 Hz'de işlemciden okunur.
*/
class PhlyCompEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyCompEditor (PhlyCompProcessor& processorToControl);
    ~PhlyCompEditor() override;

private:
    //==========================================================================
    void paintContent (juce::Graphics& g) override; // referans ölçüde içerik
    void layoutContent() override;                  // referans ölçüde yerleşim
    void timerTick() override;                      // GR göstergesi

    static constexpr int numKnobs = 5;

    PhlyCompProcessor& processor;

    std::array<PhlyKnob, numKnobs> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, numKnobs> attachments;
    PhlyReductionMeter reductionMeter;

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyCompEditor)
};
