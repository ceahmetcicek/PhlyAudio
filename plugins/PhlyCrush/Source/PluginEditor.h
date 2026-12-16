#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"

class PhlyCrushProcessor;

//==============================================================================
/**
    PhlyCrush'ın görsel arayüzü (v0.1).

    İskelet: phly::ui::PhlyEditorBase (ölçekleme, film greni, marka başlığı,
    preset çubuğu). İçerik — 3 x 2 ızgara, sinyal akışı sırasıyla:

        [ DRIVE ] [ BITS ] [ RATE   ]
        [ TONE  ] [ MIX  ] [ OUTPUT ]

    Üst sıra "bozma", alt sıra "toparlama": soldan sağa okununca zincirin
    kendisi. Seçici yok; altı knob yeter.
*/
class PhlyCrushEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyCrushEditor (PhlyCrushProcessor& processorToControl);
    ~PhlyCrushEditor() override;

private:
    void paintContent (juce::Graphics& g) override;
    void layoutContent() override;

    static constexpr int numKnobs = 6; // drive, bits, rate, tone, mix, output

    PhlyCrushProcessor& processor;

    std::array<PhlyKnob, numKnobs> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, numKnobs> attachments;

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyCrushEditor)
};
