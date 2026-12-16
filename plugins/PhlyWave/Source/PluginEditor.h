#pragma once

#include <memory>
#include <utility>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"
#include "SpectrumTap.h"

class PhlyWaveProcessor;

//==============================================================================
/**
    PhlyWave'in görsel arayüzü (v0.1).

    İskelet: phly::ui::PhlyEditorBase (ölçekleme, film greni, marka başlığı,
    preset çubuğu, fikir üreteci).

    Yerleşim (1180x720 referans):
      Üst sıra   : OSC 1 · OSC 2 · FILTER · LFO
      Alt sıra   : FILTER ENV · AMP ENV · VOICE · MIX / OUT
      Alt şerit  : canlı çıkış osiloskobu + 5 oktav ekran klavyesi

    Tüm knob'lar parametre tanımlarından beslenir (tek doğruluk kaynağı:
    `phly::core::WaveEngine::getParamType`).
*/
class PhlyWaveEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyWaveEditor (PhlyWaveProcessor& processorToControl);
    ~PhlyWaveEditor() override;

private:
    //==========================================================================
    /** Canlı çıkış osiloskobu: SpectrumTap'i 30 Hz'de boşaltır, dalga çizer. */
    class ScopeDisplay final : public juce::Component,
                               private juce::Timer
    {
    public:
        explicit ScopeDisplay (phly::core::SpectrumTap& tapToRead);

        void paint (juce::Graphics& g) override;

    private:
        void timerCallback() override;

        phly::core::SpectrumTap& tap;
        std::vector<float> scratch;
        std::vector<float> history;

        static constexpr int historySize = 4096;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScopeDisplay)
    };

    //==========================================================================
    void paintContent (juce::Graphics& g) override; // referans ölçüde içerik
    void layoutContent() override;                  // referans ölçüde yerleşim

    PhlyKnob* addKnob (const juce::String& paramId, juce::Rectangle<int> bounds);
    void addChoice (const juce::String& paramId, juce::Rectangle<int> bounds,
                    const juce::StringArray& choices);

    void paintPanel (juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& title) const;

    PhlyWaveProcessor& processor;

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    std::vector<std::unique_ptr<PhlyKnob>> knobs;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> knobAttachments;
    std::vector<std::unique_ptr<juce::ComboBox>> choiceBoxes;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> choiceAttachments;

    /** Knob altı etiketler (paintContent çizer). */
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> knobLabels;

    ScopeDisplay scope;
    juce::MidiKeyboardComponent keyboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyWaveEditor)
};
