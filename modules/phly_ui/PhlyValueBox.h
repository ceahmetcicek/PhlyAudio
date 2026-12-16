#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
/**
    PhlyValueBox — sürüklenebilir değer kutusu (knob'un sığmadığı yerler için).

        [ 1.20 kHz ]   — 13.5 px kalın metin, marka düğme zemini

    - Sürükle (sağa/yukarı = artı): aralığın normalize ölçeğinde ilerler —
      log aralıklarda (frekans, Q) her bölge aynı hızda geçilir.
      Shift = ince (×0.1).
    - Fare tekerleği: küçük adım; çift tık: varsayılan değer.
    - Değer okuma/yazma ve jestler çağırana aittir (ör. PhlyParamAccess).
    - Etkin değil (`setActive (false)`): soluk çizilir, etkileşim yok.
*/
class PhlyValueBox final : public juce::Component,
                           public juce::SettableTooltipClient
{
public:
    PhlyValueBox();

    juce::NormalisableRange<float> range { 0.0f, 1.0f };
    float defaultValue = 0.0f;

    std::function<float()> getValue;
    std::function<void (float)> setValue;
    std::function<juce::String (float)> format;  // "1.20 kHz"
    std::function<void()> onGestureStart;
    std::function<void()> onGestureEnd;

    /** Varsayılandan farklıyken Ember çerçeve (ör. kazanç ≠ 0). */
    bool highlightWhenChanged = false;

    void setActive (bool shouldBeActive);

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit  (const juce::MouseEvent&) override;
    void mouseDown  (const juce::MouseEvent&) override;
    void mouseDrag  (const juce::MouseEvent&) override;
    void mouseUp    (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void applyProportion (double proportion);

    juce::Point<int> lastDragPosition;
    double dragProportion = 0.0;
    bool hovered = false;
    bool active = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyValueBox)
};
