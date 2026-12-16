#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "BandStrip.h"
#include "FxChainWidgets.h"
#include "MotionStrip.h"
#include "PhlyEditorBase.h"
#include "PhlyModule.h"

class PhlyNestProcessor;


//==============================================================================
/**
    GainValueBox — sürüklenebilir dB değer kutusu (seçili bandın çıkışı).

    - Sürükle (sağa/yukarı = artı): 0.1 dB / px; Shift = ince (0.01 dB/px)
    - Fare tekerleği: ±0.5 dB; çift tık: 0 dB
    Değer okuma/yazma çağırana aittir (işlemci; geri alma ve kayıt orada).
*/
class GainValueBox final : public juce::Component,
                           public juce::SettableTooltipClient
{
public:
    GainValueBox();

    std::function<float()> getValue;
    std::function<void (float)> setValue;

    float minDb = -24.0f;
    float maxDb = 12.0f;

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit  (const juce::MouseEvent&) override;
    void mouseDown  (const juce::MouseEvent&) override;
    void mouseDrag  (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void apply (float db);

    juce::Point<int> lastDragPosition;
    bool hovered = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GainValueBox)
};


//==============================================================================
/**
    PhlyNest arayüzü (Aşama 7c; çok bantlı: v0.2) — rack düzeni:

        [ BANDS                                    3 / 5  [+ ADD BAND] ]
        [ BAND 1      | BAND 2 (seçili)    | BAND 3                    ]
        [ 50  100  200  500  1k  2k  5k  10k            (log eksen)    ]

        [ MODULES ]            [ SIGNAL CHAIN · BAND 2         3 / 8 ]
        [ GAIN    ]            [ kart ][ kart ][ + ][ + ] ...
        [ WIDTH   ]            (seçili bandın zinciri; soldan sağa)
        [ FILTER  ]
        tıkla = sona ekle

    - Bant şeridi: banda tıkla = seç; crossover'ları sürükle; S/M/× ile
      solo/mute/kaldır; kartı ya da palet çipini bir banda bırakmak onu o
      bandın sonuna taşır/ekler.
    - MOTION şeridi (altta): LFO/ENV çiplerini bir knob'a sürükle (ya da
      çipe sonra knob'a tıkla) = modülasyon route'u; makro knob'ları DAW
      otomasyonuna açıktır. Route'lu knob'larda Ember halka döner.
    - Palet çipleri tıkla/sürükle ile modül ekler; kartlar üst şeritten
      tutulup yeniden sıralanır, × ile kaldırılır, BYPASS ile devre dışı
      bırakılır (hepsi yapısal düzenleme: motor 20 ms çapraz geçişle uygular).
    - Editör aynı zamanda sürükle-bırak KAPSAYICISIdır: JUCE kapsayıcıyı
      kaynağın ataları arasında arar; çipler ve kartlar bu ağacın içindedir.

    Tazeleme modeli: işlemcinin yapı sürümü 20 Hz'de yoklanır; değiştiyse
    kartlar yeniden kurulur. Bırakma/silme gibi sürükleme bağlamındaki
    işlemler bir sonraki olay turuna ertelenir (kaynak kart, sürükleme
    makinesi işini bitirmeden silinmemeli).
*/
class PhlyNestEditor final : public phly::ui::PhlyEditorBase,
                             public juce::DragAndDropContainer
{
public:
    explicit PhlyNestEditor (PhlyNestProcessor& processorToControl);
    ~PhlyNestEditor() override = default;

private:
    //==========================================================================
    void paintContent (juce::Graphics& g) override;
    void layoutContent() override;
    void timerTick() override;

    /** Seçili bandın kartlarını yeniden kurar. */
    void rebuildCards();

    /** Yapı değiştiğinde: kartlar + bant şeridi + başlıklar. */
    void refreshAll();

    void selectBand (int band);

    /** Sürükleme/tıklama sonrası anında tazeleme (sonraki olay turuna erteler). */
    void requestImmediateRebuild();

    int currentChipHeight() const; // palet çip yüksekliği (çip sayısına göre)
    void addModuleFromChip (const ModulePaletteChip& chip);
    void moveCardTo (int uid, int insertIndex);

    /** Ctrl+Z = geri al; Ctrl+Y / Ctrl+Shift+Z = yinele (editör odaktayken). */
    bool keyPressed (const juce::KeyPress& key) override;
    void performUndo (bool redo);
    void updateHistoryButtons();

    //==========================================================================
    PhlyNestProcessor& processor;

    BandStrip bandStrip;
    MotionStrip motionStrip; // PhlyMotion: kaynak çipleri + makrolar (A4)
    juce::TextButton addBandButton { "+ ADD BAND" };
    GainValueBox bandGainBox; // seçili bandın çıkış kazancı
    juce::TextButton undoButton { "UNDO" };
    juce::TextButton redoButton { "REDO" };

    juce::OwnedArray<ModulePaletteChip> paletteChips;
    RackChainArea chainArea;
    juce::Viewport chainViewport; // zincir alanını yatay kaydırır
    bool scrollToEndPending = false; // sona eklenen kart görünür olsun
    juce::OwnedArray<ModuleCard> cards; // zincir kartları (yapı değişince yeniden kurulur)

    int lastStructureVersion = -1;
    int lastMotionVersion = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyNestEditor)
};
