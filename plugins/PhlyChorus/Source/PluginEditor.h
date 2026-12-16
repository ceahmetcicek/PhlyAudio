#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"

class PhlyChorusProcessor;

//==============================================================================
/**
    PhlyChorus'un görsel arayüzü (v0.1).

    3 x 2 ızgara:

        [ RATE ] [ DEPTH  ] [ SPREAD        ]
        [ MIX  ] [ OUTPUT ] [ 2 | 3 | 4     ]

    Ses sayısı tek bir "choice" parametresidir; üç radyo düğmesi (PhlyDrive'ın
    karakter düğmeleri gibi: seçili olan yanar).
*/
class PhlyChorusEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyChorusEditor (PhlyChorusProcessor& processorToControl);
    ~PhlyChorusEditor() override;

private:
    void paintContent (juce::Graphics& g) override;
    void layoutContent() override;

    /** Ses sayısı değerinden düğme işaretleri (otomasyon/preset yüklemede de doğru). */
    void applyVoicesToButtons (float value);

    static constexpr int numKnobs = 5; // rate, depth, spread, mix, output

    PhlyChorusProcessor& processor;

    std::array<PhlyKnob, numKnobs> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, numKnobs> attachments;

    std::array<juce::TextButton, 3> voiceButtons;
    juce::ParameterAttachment voicesAttachment;

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyChorusEditor)
};
