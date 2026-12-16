#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
/**
    PhlyAudio'nun ilk LookAndFeel'i.

    Tek odak noktalı "knob" tasarımı çizer:
      - Dışta değer yayı (Phly Ember) + hafif parıltı katmanları
      - Ortada gradyanlı gövde
      - İbre + yay ucunda nokta
      - Değer, gövdenin İÇİNDE gösterilir

    Not: Ortak "phly_ui" modülüne taşınacak aday bileşenlerden biri.
*/
class PhlyLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    PhlyLookAndFeel();

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider& slider) override;

    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override;

    void drawButtonText (juce::Graphics& g, juce::TextButton& button,
                         bool shouldDrawButtonAsHighlighted,
                         bool shouldDrawButtonAsDown) override;

    // Değer girişi balonu (sağ tık) ve pencere köşe tutamacı: marka görünümü.
    void drawCallOutBoxBackground (juce::CallOutBox& box, juce::Graphics& g,
                                   const juce::Path& path, juce::Image& cachedImage) override;

    void drawCornerResizer (juce::Graphics& g, int w, int h,
                            bool isMouseOver, bool isMouseDragging) override;

    // Tooltip (ipucu balonu): marka fontu ve ölçüleriyle çizilir.
    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText,
                                           juce::Point<int> screenPos,
                                           juce::Rectangle<int> parentArea) override;

    void drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height) override;
};
