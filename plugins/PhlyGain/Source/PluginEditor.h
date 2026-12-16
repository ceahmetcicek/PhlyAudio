#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"

class PhlyGainProcessor;

//==============================================================================
/**
    PhlyGain'in görsel arayüzü.

    İskelet: phly::ui::PhlyEditorBase (ölçekleme, film greni, marka başlığı).
    İçerik:
      - Merkezde büyük PhlyKnob (sürükle; Shift = ince ayar; sağ tık = değer gir)
      - Alt şeritte: polarity invert (Ø) + mute + çıkış seviye göstergesi
*/
class PhlyGainEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyGainEditor (PhlyGainProcessor& processorToControl);
    ~PhlyGainEditor() override;

private:
    //==========================================================================
    void paintContent (juce::Graphics& g) override; // referans ölçüde içerik
    void layoutContent() override;                  // referans ölçüde yerleşim
    void timerTick() override;                      // seviye göstergesi güncellemesi
    void drawMeter (juce::Graphics& g);

    PhlyGainProcessor& processor;

    PhlyKnob gainSlider;
    juce::TextButton invertButton;
    juce::TextButton muteButton;
    juce::AudioProcessorValueTreeState::SliderAttachment gainAttachment;
    juce::AudioProcessorValueTreeState::ButtonAttachment invertAttachment;
    juce::AudioProcessorValueTreeState::ButtonAttachment muteAttachment;

    // Seviye göstergesi durumu (sadece mesaj thread'inde dokunulur).
    juce::Rectangle<int> meterBounds;
    float displayDb         = -60.0f;
    float holdDb            = -60.0f;
    float lastPaintedDb     = -61.0f;
    float lastPaintedHoldDb = -61.0f;

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyGainEditor)
};
