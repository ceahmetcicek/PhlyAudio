#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"

class PhlyConvolveProcessor;

//==============================================================================
/**
    PhlyConvolve'in görsel arayüzü (v0.1).

    3 x 2 ızgara (mix, pre-delay, low cut, high cut, width, output)
    + Standalone'da IR yükleme şeridi.

    Knob'lar parametre tanımından beslenir (tek doğruluk kaynağı: phly_core).
*/
class PhlyConvolveEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyConvolveEditor (PhlyConvolveProcessor& processorToControl);
    ~PhlyConvolveEditor() override;

private:
    void paintContent (juce::Graphics& g) override;
    void layoutContent() override;

    static constexpr int numKnobs = 6;

    PhlyConvolveProcessor& processor;

    std::array<PhlyKnob, numKnobs> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, numKnobs> attachments;
    juce::TextButton loadButton;
    juce::TextButton clearButton;
    juce::Label irLabel;
    std::unique_ptr<juce::FileChooser> fileChooser;

    void chooseIrFile();
    void updateIrLabel();

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyConvolveEditor)
};
