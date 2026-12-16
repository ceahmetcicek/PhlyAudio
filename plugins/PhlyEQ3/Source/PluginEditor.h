#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"

class PhlyEQ3Processor;

//==============================================================================
/**
    PhlyEQ3'ün görsel arayüzü (v0.1).

    İskelet: phly::ui::PhlyEditorBase (ölçekleme, film greni, marka başlığı).
    İçerik — 3 x 2 ızgara (PhlyNest EQ3 kartıyla aynı düzen):

        [ LOW      ] [ MID      ] [ HIGH      ]   kazançlar (±12 dB)
        [ LOW FREQ ] [ MID FREQ ] [ HIGH FREQ ]   frekanslar

    Knob'lar modül tanımından beslenir (gösterim biçimleri phly_core'da).
*/
class PhlyEQ3Editor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyEQ3Editor (PhlyEQ3Processor& processorToControl);
    ~PhlyEQ3Editor() override;

private:
    //==========================================================================
    void paintContent (juce::Graphics& g) override; // referans ölçüde içerik
    void layoutContent() override;                  // referans ölçüde yerleşim

    static constexpr int numKnobs = 6;

    PhlyEQ3Processor& processor;

    std::array<PhlyKnob, numKnobs> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, numKnobs> attachments;

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyEQ3Editor)
};
