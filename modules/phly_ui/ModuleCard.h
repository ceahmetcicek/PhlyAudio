#pragma once

#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyKnob.h"
#include "PhlyReductionMeter.h"

#include "FxRackHost.h"

//==============================================================================
/**
    ModuleCard — zincirdeki tek bir modülün kartı (Aşama 7c).

    Kart yalnızca görünüm + etkileşim sağlar; durumun tek doğruluk kaynağı
    işlemcinin ağacıdır. Bu yüzden tüm yazımlar KALICI KİMLİK (uid) üzerinden
    yapılır: kart ömrü boyunca zincir yapısı değişse bile yanlış slota
    yazılmaz (uid -> güncel bant + konum her seferinde işlemciden sorulur).

    Düzen üç katman:
      - Üst şerit : sürükleme tutamacı + modül adı + kaldırma (×) düğmesi.
      - Orta      : ParamDescriptor listesinden üretilen kontroller
                    (knob'lar adlarıyla ızgaraya dizilir — tek sütunlu
                    kartta dikey yığın; toggle/seçiciler altında tam
                    genişlikte alt alta). Modül tanımı `cardColumns` ile
                    kartı genişletebilir (COMP: 3 sütun); GR göstergesi
                    olan modüllerde gösterge ızgaranın son hücresidir.
                    Özel paneli olan modüllerde (EQ8) orta bölge o paneldir
                    (bkz. CustomCards).
      - Alt       : BYPASS düğmesi (yapısal düzenleme — motor 20 ms çapraz
                    geçişle uygular). Bypass'ta kontroller soluklaşır.

    Kart hiçbir zaman kendi olay işleyicisi içinde silinmez: yapı
    değişikliklerini doğrudan işlemciye yazar, editör kısa süre sonra
    kartları yeniden kurar (bkz. PhlyNestEditor::requestImmediateRebuild).
*/
class ModuleCard final : public juce::Component,
                         public juce::DragAndDropTarget
{
public:
    //==========================================================================
    static constexpr int cardWidth       = 108; // bir sütunun (yuvanın) genişliği
    static constexpr int cardHeight      = 340;
    static constexpr int cardGap         = 6;   // sütunlar / kartlar arası
    static constexpr int nameStripHeight = 30;  // üst şerit: sürükleme alanı

    /** n sütunlu kartın genişliği (sütunlar + aralarındaki boşluklar). */
    static constexpr int widthForColumns (int columns) noexcept
    {
        return columns * cardWidth + (columns - 1) * cardGap;
    }

    ModuleCard (phly::ui::FxRackHost& processorToControl, int bandIndex, int slotIndex, int slotUid);
    ~ModuleCard() override;

    /** Kalıcı slot kimliği (kartın zincirdeki adresi değil, kimliği). */
    int getSlotUid() const noexcept { return uid; }

    /** Kartın genişliği (modül tanımının sütun sayısına göre). */
    int getCardWidth() const noexcept { return widthForColumns (columns); }

    /** Göstergeyi tazeler (editör zamanlayıcısı çağırır; yoksa etkisiz). */
    void updateMeter (float elapsedSeconds);

    /** Modülasyon halkalarını tazeler (route'lu knob'larda canlı hareket). */
    void updateModulationRings();

    /** Parametre değerlerini ağaçtan okur: DAW otomasyonu kartlara yansır. */
    void refreshParameterValues();

    /** Seçili (armed) kaynak: knob tıklaması route kurar. Editör verir. */
    std::function<int()> getArmedModulationSource;
    std::function<void()> onModulationChanged;

    //==========================================================================
    bool isInterestedInDragSource (const SourceDetails& details) override;
    void itemDragEnter (const SourceDetails& details) override;
    void itemDragMove  (const SourceDetails& details) override;
    void itemDragExit  (const SourceDetails& details) override;
    void itemDropped   (const SourceDetails& details) override;

    //==========================================================================
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override; // modülasyon halkaları
    void resized() override;

    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    //==========================================================================
    /** Parametre tanımlarından kontrolleri üretir (tek doğruluk kaynağı). */
    void buildControls();

    /** Parametreyi uid üzerinden işlemciye yazar (yapı değişmez). */
    void applyParamValue (int paramIndex, float value);

    /** Düğme metinlerini ve işaretlerini parametre değerleriyle eşitler. */
    void syncToggleVisuals();

    /** Bypass durumuna göre kontrolleri soluklaştırır. */
    void applyBypassVisuals();

    /** uid -> güncel bant + slot konumu; slot artık yoksa false. */
    bool currentAddress (int& band, int& slot) const;

    /** Noktadaki knob'un parametre indeksi (yoksa -1). */
    int knobParamAt (juce::Point<int> position) const;

    /** Knob'un modülasyon halkası: route varsa çizilir. */
    void paintModulationRings (juce::Graphics& g);

    /** Route menüsü (sağ tık / tıklama sonrası): derinlik, ters, sil. */
    void showRouteMenu (int paramIndex);

    //==========================================================================
    struct KnobEntry
    {
        PhlyKnob* knob = nullptr;
        int paramIndex = 0;
        juce::String label; // knob altındaki parametre adı ("CUTOFF")
    };

    struct ToggleEntry
    {
        juce::TextButton* button = nullptr;
        int paramIndex = 0;
        bool isSelector = false;
    };

    phly::ui::FxRackHost& processor;
    const int uid;
    int bandIndex; // kurulum anındaki bant  (yalnızca kurulum okumaları için)
    int columns = 1;
    int slotIndex; // kurulum anındaki konum (yalnızca kurulum okumaları için)

    juce::OwnedArray<PhlyKnob> knobs;
    juce::OwnedArray<juce::TextButton> toggleButtons;
    std::vector<KnobEntry> knobEntries;
    std::vector<ToggleEntry> toggleEntries;

    std::unique_ptr<PhlyReductionMeter> reductionMeter; // yalnızca GR'li modüllerde
    std::unique_ptr<juce::Component> customBody;        // özel panel (ör. EQ8)

    juce::TextButton bypassButton { "BYPASS" };
    juce::TextButton closeButton  { juce::String::charToString ((juce::juce_wchar) 0x00d7) }; // ×

    bool draggingFromStrip = false;
    int modulationDropTarget = -1; // sürükleme sırasında vurgulanan knob

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModuleCard)
};
