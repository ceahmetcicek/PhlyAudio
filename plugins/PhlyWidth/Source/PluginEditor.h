#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"

class PhlyWidthProcessor;

//==============================================================================
/**
    PhlyWidth'in görsel arayüzü (v0.1).

    İskelet: phly::ui::PhlyEditorBase (ölçekleme, film greni, marka başlığı).
    İçerik:
      - Merkezde büyük PhlyKnob: width (%0...%200; %100 = değişmez)
      - Alt şeritte: mono + L/R swap düğmeleri
*/
class PhlyWidthEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyWidthEditor (PhlyWidthProcessor& processorToControl);
    ~PhlyWidthEditor() override;

private:
    //==========================================================================
    void paintContent (juce::Graphics& g) override; // referans ölçüde içerik
    void layoutContent() override;                  // referans ölçüde yerleşim

    PhlyWidthProcessor& processor;

    PhlyKnob widthSlider;
    juce::TextButton monoButton;
    juce::TextButton swapButton;
    juce::AudioProcessorValueTreeState::SliderAttachment widthAttachment;
    juce::AudioProcessorValueTreeState::ButtonAttachment monoAttachment;
    juce::AudioProcessorValueTreeState::ButtonAttachment swapAttachment;

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyWidthEditor)
};
