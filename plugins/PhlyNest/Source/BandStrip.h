#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "SpectrumAnalyzer.h"

class PhlyNestProcessor;

//==============================================================================
/**
    BandStrip — çok bantlı rack'in bant şeridi (v0.2; Multipass tarzı).

        | BAND 1        | BAND 2            | BAND 3              |
        | 20 Hz–200 Hz  | 200 Hz–2.0 kHz    | 2.0 kHz–20 kHz      |
        | GAIN · FILTER | No modules        | WIDTH               |
        | [S][M]        | [S][M]            | [S][M]              |
          50   100   200   500   1k   2k   5k   10k        (log eksen)

    - Yatay eksen logaritmik frekanstır (20 Hz – 20 kHz); her bant kendi
      frekans aralığı kadar yer kaplar.
    - Bant sınırları (crossover'lar) yatay sürüklenir: canlı ve tıksız
      (yapı değişikliği değildir). Shift = ince ayar.
    - Banda tıklamak onu seçer: editör alttaki zincirde seçili bandı gösterir.
    - S / M: bant solo / mute (canlı, tıksız); ×: bandı kaldırır.
    - Sürükle-bırak hedefi: bir kart ("move:<uid>") bir banda bırakılırsa o
      bandın sonuna taşınır; palet çipi ("new:<typeId>") o banda eklenir.
    - Arkada canlı spektrum (bkz. SpectrumAnalyzer), bant yazılarının
      altında: giriş soluk beyaz çizgi (v0.4), çıkış Ember dolgulu eğri
      (v0.5) — bant işlemenin (kazanç, mute, COMP...) etkisi doğrudan
      görülür.

    Tazeleme: bant listesi yapı sürümüyle değişir; editör `rebuild()`
    çağırır. Crossover sürükleme ve S/M kendi kendini yeniden çizer.
*/
class BandStrip final : public juce::Component,
                        public juce::DragAndDropTarget
{
public:
    explicit BandStrip (PhlyNestProcessor& processorToControl);
    ~BandStrip() override;

    /** Banda tıklandı: editör seçimi günceller. */
    std::function<void (int band)> onBandSelected;

    /** Bant listesi düzenlendi (× ile kaldırma): editör tazeler. */
    std::function<void()> onBandsEdited;

    /** Banda bırakma: (açıklama, bant) — işlemeyi editör yapar. */
    std::function<void (const juce::String& description, int band)> onItemDropped;

    /** Bant sayısı/sırası değişince: düğmeleri yeniden kurar. */
    void rebuild();

    /** Editör zamanlayıcısı: spektrumu tazeler (değiştiyse yeniden çizer). */
    void updateSpectrum (float elapsedSeconds);

    /** Frekans <-> x (logaritmik eksen, yerel koordinat). */
    float xForHz (float hz) const;
    float hzForX (float x) const;

    //==========================================================================
    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp   (const juce::MouseEvent&) override;

    bool isInterestedInDragSource (const SourceDetails& details) override;
    void itemDragEnter (const SourceDetails& details) override;
    void itemDragMove  (const SourceDetails& details) override;
    void itemDragExit  (const SourceDetails& details) override;
    void itemDropped   (const SourceDetails& details) override;

    static constexpr int axisHeight = 22; // alttaki frekans etiketleri şeridi

private:
    //==========================================================================
    struct BandControls
    {
        juce::TextButton solo { "S" };
        juce::TextButton mute { "M" };
        juce::TextButton remove;
    };

    juce::Rectangle<int> regionArea() const;
    juce::Rectangle<int> bandBounds (int band) const;
    int bandAtX (float x) const;
    int crossoverNearX (float x) const; // -1 = yok
    void syncButtonStates();
    void paintSpectrum (juce::Graphics& g, juce::Rectangle<int> area);
    void paintSpectrumLegend (juce::Graphics& g);

    PhlyNestProcessor& processor;
    juce::OwnedArray<BandControls> controls;
    phly::core::SpectrumAnalyzer inputAnalyzer;
    phly::core::SpectrumAnalyzer outputAnalyzer;

    int hoveredCrossover  = -1;
    int draggingCrossover = -1;
    float dragLastX = 0.0f;
    int dropTargetBand = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BandStrip)
};
