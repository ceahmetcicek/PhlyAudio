#pragma once

#include <array>
#include <functional>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyParamAccess.h"
#include "PhlyValueBox.h"
#include "SpectrumAnalyzer.h"

namespace phly::ui
{
//==============================================================================
/**
    Eq8Display — PhlyEQ8'in tepki eğrisi + sürüklenebilir bant noktaları.

    - Yatay: 20 Hz – 20 kHz (log); dikey: ±18 dB (0 dB ortada).
    - Eğri: açık bantların dijital tepkilerinin çarpımı + çıkış kazancı
      (phly::eq_dsp::magnitudeAt — sesle aynı katsayılar, yaklaşık değil).
      Seçili bandın kendi katkısı soluk dolguyla ayrıca gösterilir.
    - Noktalar: açık bant dolu Ember, kapalı bant boş halka; seçili beyaz
      halkalı. Kazançlı tiplerde y = kazanç; cut/notch'ta 0 dB çizgisinde.

    Etkileşim (Pro-Q / EQ Eight tarzı):
      - Noktayı sürükle: frekans (+ kazanç); kapalı bant sürüklenince açılır.
        Shift = ince.
      - Çift tık nokta: aç/kapa; boş alana çift tık: ilk kapalı bandı oraya
        çan olarak ekle.
      - Tekerlek (nokta üstünde ya da seçili bant): Q.
      - Sağ tık nokta: tip menüsü + aç/kapa.

    Spektrum (v0.2, isteğe bağlı): panel kaynak verirse eğrinin arkasında
    giriş (soluk beyaz çizgi) ve çıkış (Ember dolgu) spektrumu çizilir.
*/
class Eq8Display final : public juce::Component
{
public:
    explicit Eq8Display (PhlyParamAccess& access);

    std::function<double()> getSampleRate;        // eğri hesabı (0 -> 48 kHz)
    std::function<int()> getSelectedBand;
    std::function<void (int)> onBandSelected;

    void paint (juce::Graphics&) override;

    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp   (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    /** Koordinat dönüşümleri (yerel; çizim alanı kenar payları dahil). */
    float xForHz (float hz) const;
    float hzForX (float x) const;
    float yForDb (float db) const;
    float dbForY (float y) const;

    /** Bandın nokta konumu (yerel). */
    juce::Point<float> nodePosition (int band) const;

    static constexpr float displayRangeDb = 18.0f;

    /** Spektrum (panel sağlar; nullptr = çizilmez). */
    const phly::core::SpectrumAnalyzer* inputSpectrum = nullptr;
    const phly::core::SpectrumAnalyzer* outputSpectrum = nullptr;

private:
    void paintSpectrum (juce::Graphics& g, juce::Rectangle<float> area);
    juce::Rectangle<float> plotArea() const;
    int bandAt (juce::Point<float> position) const; // -1 = yok
    double sampleRate() const;
    void showBandMenu (int band);

    PhlyParamAccess& params;

    int hoveredBand = -1;
    int draggingBand = -1;
    bool dragMoved = false;
    juce::Point<float> dragNode;      // sürüklenen noktanın sanal konumu (Shift ince ayar için)
    juce::Point<float> lastMouse;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Eq8Display)
};

//==============================================================================
/**
    Eq8Panel — EQ8'in tüm arayüzü: eğri ekranı + seçili bant satırı.

        [               tepki eğrisi + noktalar                 ]
        [1][2][3][4][5][6][7][8]   [ Bell ] [12 dB] [Stereo] [ ON ]
          FREQ         GAIN          Q            OUTPUT
        [ 1.20 kHz ] [ +3.5 dB ] [ 0.71 ]       [ +0.0 dB ]

    Tek başına PhlyEQ8 editörü (büyük) ve PhlyNest EQ8 kartı (küçük) aynı
    paneli kullanır; yerleşim verilen alana göre ölçeklenir. Parametreler
    dışarıdan da değişebilir (otomasyon, geri alma): 30 Hz yoklanır,
    değiştiyse panel tazelenir.
*/
class Eq8Panel final : public juce::Component,
                       private juce::Timer
{
public:
    explicit Eq8Panel (std::unique_ptr<PhlyParamAccess> access);
    ~Eq8Panel() override;

    std::function<double()> getSampleRate; // eğri hesabı için (verilmezse 48 kHz)

    int getSelectedBand() const noexcept { return selectedBand; }
    void setSelectedBand (int band);

    /** Seçili bant değişince (ör. PhlyNest kart yeniden kurulumunda korumak için). */
    std::function<void (int)> onSelectionChanged;

    Eq8Display& getDisplay() noexcept { return display; }

    /** Spektrum kaynakları (tek başına PhlyEQ8: EQ girişi/çıkışı). Verilmezse
        ekran spektrumsuz çalışır (ör. PhlyNest kartı). Kaynaklar panelden
        uzun yaşamalı (işlemci üyeleri). */
    void setSpectrumSources (phly::core::SpectrumTap* input, phly::core::SpectrumTap* output);

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    void syncControls();
    void showTypeMenu();

    std::unique_ptr<PhlyParamAccess> access;
    Eq8Display display;

    juce::OwnedArray<juce::TextButton> bandButtons;
    juce::TextButton typeButton;
    juce::TextButton slopeButton;
    juce::TextButton stereoButton;
    juce::TextButton onButton { "ON" };

    PhlyValueBox freqBox, gainBox, qBox, outputBox;

    int selectedBand = 2; // ilk çan
    std::vector<float> lastValues;

    phly::core::SpectrumTap* inputTap = nullptr;
    phly::core::SpectrumTap* outputTap = nullptr;
    phly::core::SpectrumAnalyzer inputAnalyzer, outputAnalyzer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Eq8Panel)
};
} // namespace phly::ui
