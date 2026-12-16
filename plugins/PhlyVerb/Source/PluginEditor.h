#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"

class PhlyVerbProcessor;

//==============================================================================
/**
    PhlyVerb'in görsel arayüzü (v0.1).

    İskelet: phly::ui::PhlyEditorBase (ölçekleme, film greni, marka başlığı,
    preset çubuğu). İçerik — 4 x 2 ızgara (modül tanımındaki sırayla):

        [ SIZE    ] [ DECAY ] [ PRE-DELAY ] [ DAMPING ]
        [ LOW CUT ] [ WIDTH ] [ MIX       ]
*/
class PhlyVerbEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyVerbEditor (PhlyVerbProcessor& processorToControl);
    ~PhlyVerbEditor() override;

private:
    void paintContent (juce::Graphics& g) override;
    void layoutContent() override;

    static constexpr int numKnobs = 7;

    PhlyVerbProcessor& processor;

    std::array<PhlyKnob, numKnobs> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, numKnobs> attachments;

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyVerbEditor)
};
