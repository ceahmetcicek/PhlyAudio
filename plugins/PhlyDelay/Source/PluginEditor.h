#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"

class PhlyDelayProcessor;

//==============================================================================
/**
    PhlyDelay'in görsel arayüzü (v0.1).

    İskelet: phly::ui::PhlyEditorBase (ölçekleme, film greni, marka başlığı,
    preset çubuğu). İçerik — 3 x 2 ızgara:

        [ TIME    ] [ FEEDBACK ] [ MIX ]
        [ LOW CUT ] [ HIGH CUT ] [ PING PONG ]

    Knob'lar modül tanımından beslenir; PING PONG bir aç/kapa düğmesidir
    (seçili olduğunda yanar — gerçekten iki durumlu bir anahtar).
*/
class PhlyDelayEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyDelayEditor (PhlyDelayProcessor& processorToControl);
    ~PhlyDelayEditor() override;

private:
    void paintContent (juce::Graphics& g) override;
    void layoutContent() override;

    static constexpr int numKnobs = 5; // time, feedback, mix, lowcut, highcut

    PhlyDelayProcessor& processor;

    std::array<PhlyKnob, numKnobs> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, numKnobs> attachments;

    juce::TextButton pingPongButton { "PING PONG" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> pingPongAttachment;

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyDelayEditor)
};
