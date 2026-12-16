#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"

class PhlyPhaserProcessor;

//==============================================================================
/**
    PhlyPhaser'ın görsel arayüzü (v0.1).

    4 x 2 ızgara (yedi knob + kademe seçicisi):

        [ RATE ] [ DEPTH  ] [ CENTRE ] [ FEEDBACK  ]
        [ MIX  ] [ OUTPUT ] [ SPREAD ] [ 4 | 8 | 12 ]

    Üst sıra hareketi ve rezonansı, alt sıra harmanı ve stereo'yu toplar.
*/
class PhlyPhaserEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyPhaserEditor (PhlyPhaserProcessor& processorToControl);
    ~PhlyPhaserEditor() override;

private:
    void paintContent (juce::Graphics& g) override;
    void layoutContent() override;

    /** Kademe değerinden düğme işaretleri (otomasyon/preset yüklemede de doğru). */
    void applyStagesToButtons (float value);

    static constexpr int numKnobs = 7; // rate, depth, centre, feedback, mix, output, spread

    PhlyPhaserProcessor& processor;

    std::array<PhlyKnob, numKnobs> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, numKnobs> attachments;

    std::array<juce::TextButton, 3> stageButtons;
    juce::ParameterAttachment stagesAttachment;

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyPhaserEditor)
};
