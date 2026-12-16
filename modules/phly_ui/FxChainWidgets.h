#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ModuleCard.h"
#include "PhlyModule.h"

// ==============================================================================
// FxChainWidgets — modül zinciri arayüzünün ortak parçaları (v0.3).
//
// Palet çipi ve zincir şeridi PhlyNest'te yazılmıştı; PhlySynth'in FX sekmesi
// aynı zinciri (tek bant, seri pedalboard) gösterdiği için ikisi de burada.
// İkisi de host'tan BAĞIMSIZDIR: bırakma olayını `onItemDropped` ile çağırana
// bildirir, yapı yazımını host yapar (bkz. phly_ui/FxRackHost.h).
// ==============================================================================

//==============================================================================
/**
    ModulePaletteChip — palet çipi: bir modül türünü temsil eder.

    - Tıkla  : modülü zincirin sonuna ekler.
    - Sürükle: zincirde istenen konuma bırakılır ("new:<typeId>" açıklaması).

    Zincir doluysa çip devre dışı kalır (editör yönetir).
*/
class ModulePaletteChip final : public juce::Component,
                                public juce::SettableTooltipClient
{
public:
    explicit ModulePaletteChip (const phly::core::ModuleType& moduleType);

    juce::String getTypeId() const { return typeId; }

    /** Sürükleme olmadan bırakılan tıklamada tetiklenir. */
    std::function<void()> onClick;

    //==========================================================================
    void paint (juce::Graphics&) override;

    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit  (const juce::MouseEvent&) override;
    void mouseDown  (const juce::MouseEvent&) override;
    void mouseDrag  (const juce::MouseEvent&) override;
    void mouseUp    (const juce::MouseEvent&) override;

private:
    const juce::String typeId;
    const juce::String displayName;

    bool hovered = false;
    bool dragStarted = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModulePaletteChip)
};

//==============================================================================
/**
    RackChainArea — zincir şeridi: kartları barındırır + sürükle-bırak hedefi.

    Sinyal soldan sağa akar; kartlar yatay dizilir. Modül sayısı sınırsızdır:
    alan, kartlar + en az bir boş yuva kadar genişler ve editördeki yatay
    kaydırma alanında (Viewport) durur. Boş yuvalar kesikli çerçeve + "+"
    ile görünür bırakma hedefleridir. Sürükleme sırasında hedef konum ince
    bir Ember çizgisiyle işaretlenir; kenara yaklaşınca alan kendiliğinden
    kayar.

    Bırakma açıklamaları:
      - "new:<typeId>"  : yeni modül
      - "move:<uid>"    : mevcut kartın yeniden sıralanması

    Konum, kart merkezlerine göre hesaplanır: imleç kaç kartın merkezini
    geçtiyse ekleme indeksi odur. "move" için kartın kendi iki yanı
    "değişiklik yok" aralığıdır ve imleç gizlenir.
*/
class RackChainArea final : public juce::Component,
                            public juce::DragAndDropTarget
{
public:
    RackChainArea();

    static constexpr int visibleSlots = 8; // kaydırmadan görünen yuva sayısı
    static constexpr int gap = ModuleCard::cardGap;

    static constexpr int widthForSlots (int numSlots) noexcept
    {
        return numSlots * ModuleCard::cardWidth + (numSlots - 1) * gap;
    }

    /** Kart listesi değişince editör çağırır: yatay yerleşimi ve alanın
        genişliğini (kartlar + en az bir boş yuva) tazeler. */
    void layoutCards();

    /** Bırakma: (açıklama, ekleme indeksi) — işlemeyi editör yapar. */
    std::function<void (const juce::String& description, int insertIndex)> onItemDropped;

    //==========================================================================
    void paint (juce::Graphics&) override;

    bool isInterestedInDragSource (const SourceDetails& details) override;
    void itemDragEnter (const SourceDetails& details) override;
    void itemDragMove  (const SourceDetails& details) override;
    void itemDragExit  (const SourceDetails& details) override;
    void itemDropped   (const SourceDetails& details) override;

private:
    int insertionIndexForX (int x) const;
    int indexOfCardUid (int uid) const;
    juce::Array<ModuleCard*> getCards() const;
    int cardsEnd() const;              // son kartın ardındaki ilk yuvanın x'i
    int caretXForIndex (int index) const;
    void updateCaretFor (const SourceDetails& details);

    int caretIndex = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RackChainArea)
};
