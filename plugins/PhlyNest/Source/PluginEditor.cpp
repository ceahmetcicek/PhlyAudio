#include "PluginEditor.h"

#include "PhlyTheme.h"
#include "PluginProcessor.h"

using namespace phly::ui;

//==============================================================================
namespace
{
    constexpr int editorWidth  = 1080; // rack: modül pencerelerinden büyük
    constexpr int editorHeight = 630 + MotionStrip::preferredHeight + 10; // + MOTION şeridi

    constexpr int marginX = 16;

    // Üst bölüm: bant şeridi.
    constexpr int bandsTitleY = 42;
    constexpr int stripY      = 66;
    constexpr int stripH      = 132 + BandStrip::axisHeight;

    // Alt bölüm: palet + seçili bandın zinciri.
    constexpr int paletteX       = marginX;
    constexpr int paletteW       = 124;
    constexpr int paletteChipH   = 54;
    constexpr int paletteChipGap = 8;

    constexpr int titleY   = stripY + stripH + 18;
    constexpr int contentY = titleY + 22;

    constexpr int chainX = paletteX + paletteW + 18; // 158

    constexpr int uiTimerHz = 30; // yapı yoklaması + kart göstergeleri + spektrum

    /** Harf aralıklı başlık: "BAND 2" -> "B A N D   2" (marka başlık dili). */
    juce::String letterSpaced (const juce::String& text)
    {
        juce::String result;

        for (int i = 0; i < text.length(); ++i)
        {
            if (i > 0)
                result << ' ';

            result << juce::String::charToString (text[i]);
        }

        return result;
    }
}

//==============================================================================
// ModulePaletteChip

//==============================================================================
// GainValueBox
//==============================================================================
GainValueBox::GainValueBox()
{
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
}

void GainValueBox::apply (float db)
{
    if (setValue)
        setValue (juce::jlimit (minDb, maxDb, db));

    repaint();
}

void GainValueBox::paint (juce::Graphics& g)
{
    const auto value = getValue ? getValue() : 0.0f;
    const bool active = std::abs (value) >= 0.05f;
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

    g.setColour (colControlFill);
    g.fillRoundedRectangle (bounds, 6.0f);

    g.setColour (active ? colAccent.withAlpha (hovered ? 1.0f : 0.8f)
                        : juce::Colours::white.withAlpha (hovered ? 0.22f : 0.10f));
    g.drawRoundedRectangle (bounds, 6.0f, 1.2f);

    // "+0.0 dB" / "−3.5 dB" (yuvarla, −0'ı +0 yap).
    const auto rounded = std::round (value * 10.0f) / 10.0f + 0.0f;
    const auto text = (rounded < 0.0f ? juce::String::charToString (static_cast<juce::juce_wchar> (0x2212))
                                      : juce::String ("+"))
                      + juce::String (std::abs (rounded), 1) + " dB";

    g.setColour (active ? colText : colTextMuted);
    g.setFont (font (13.5f, true));
    g.drawText (text, getLocalBounds(), juce::Justification::centred);
}

void GainValueBox::mouseEnter (const juce::MouseEvent&) { hovered = true;  repaint(); }
void GainValueBox::mouseExit  (const juce::MouseEvent&) { hovered = false; repaint(); }

void GainValueBox::mouseDown (const juce::MouseEvent& e)
{
    lastDragPosition = e.getPosition();
}

void GainValueBox::mouseDrag (const juce::MouseEvent& e)
{
    // Olay bazlı birikim (PhlyKnob gibi): Shift anında devreye girer/çıkar.
    const auto delta = (e.x - lastDragPosition.x) + (lastDragPosition.y - e.y);
    lastDragPosition = e.getPosition();

    if (delta != 0 && getValue)
        apply (getValue() + (float) delta * (e.mods.isShiftDown() ? 0.01f : 0.1f));
}

void GainValueBox::mouseDoubleClick (const juce::MouseEvent&)
{
    apply (0.0f);
}

void GainValueBox::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (getValue && ! juce::approximatelyEqual (wheel.deltaY, 0.0f))
        apply (getValue() + (wheel.deltaY > 0.0f ? 0.5f : -0.5f));
}

//==============================================================================
// RackChainArea
//==============================================================================
// PhlyNestEditor
//==============================================================================
PhlyNestEditor::PhlyNestEditor (PhlyNestProcessor& processorToControl)
    : PhlyEditorBase (processorToControl, editorWidth, editorHeight, JucePlugin_VersionString),
      processor (processorToControl),
      bandStrip (processorToControl),
      motionStrip (processorToControl)
{
    setPresetManager (processorToControl.getPresetManager()); // marka satırında preset çubuğu

    contentLayer().addAndMakeVisible (motionStrip);

    // Bant şeridi: seçim, kaldırma ve bantlara bırakma.
    contentLayer().addAndMakeVisible (bandStrip);

    bandStrip.onBandSelected = [this] (int band) { selectBand (band); };
    bandStrip.onBandsEdited  = [this] { refreshAll(); };
    bandStrip.onItemDropped  = [this] (const juce::String& description, int band)
    {
        if (description.startsWith ("new:"))
            processor.addModule (band, description.fromFirstOccurrenceOf ("new:", false, false));
        else if (description.startsWith ("move:"))
            processor.moveSlotToBand (description.fromFirstOccurrenceOf ("move:", false, false).getIntValue(),
                                      band);

        requestImmediateRebuild();
    };

    addBandButton.setTooltip ("Split the selected band in two (up to 5 bands)");
    addBandButton.onClick = [this]
    {
        processor.addBand();
        requestImmediateRebuild();
    };
    contentLayer().addAndMakeVisible (addBandButton);

    // Geri al / yinele: düğmeler her zaman çalışır; klavye kısayolları
    // editör odaktayken (DAW bazı tuşları kendisi tutabilir).
    undoButton.setTooltip ("Undo the last rack edit (Ctrl+Z)");
    undoButton.onClick = [this] { performUndo (false); };
    contentLayer().addAndMakeVisible (undoButton);

    redoButton.setTooltip ("Redo (Ctrl+Y or Ctrl+Shift+Z)");
    redoButton.onClick = [this] { performUndo (true); };
    contentLayer().addAndMakeVisible (redoButton);

    setWantsKeyboardFocus (true);

    // Seçili bandın çıkış kazancı (zincir başlığında).
    bandGainBox.minDb = PhlyNestProcessor::minBandGainDb;
    bandGainBox.maxDb = PhlyNestProcessor::maxBandGainDb;
    bandGainBox.getValue = [this] { return processor.getBandGainDb (processor.getSelectedBand()); };
    bandGainBox.setValue = [this] (float db)
    {
        processor.setBandGainDb (processor.getSelectedBand(), db);
        bandStrip.repaint();
    };
    bandGainBox.setTooltip ("Band output level - drag (Shift = fine), wheel = 0.5 dB, double-click = 0 dB");
    contentLayer().addAndMakeVisible (bandGainBox);

    // Palet: kayıtlı modül türlerinden üretilir (tek doğruluk kaynağı: phly_core).
    for (const auto& type : phly::core::allModuleTypes())
    {
        auto* chip = paletteChips.add (new ModulePaletteChip (type));
        chip->onClick = [this, chip] { addModuleFromChip (*chip); };
        contentLayer().addAndMakeVisible (chip);
    }

    // Zincir alanı yatay kaydırma alanında: modül sayısı sınırsız.
    chainViewport.setViewedComponent (&chainArea, false);
    chainViewport.setScrollBarsShown (false, true);
    chainViewport.setScrollBarThickness (8);
    chainViewport.getHorizontalScrollBar().setColour (juce::ScrollBar::thumbColourId,
                                                      colAccent.withAlpha (0.55f));
    contentLayer().addAndMakeVisible (chainViewport);

    chainArea.onItemDropped = [this] (const juce::String& description, int insertIndex)
    {
        if (description.startsWith ("new:"))
            processor.insertModule (processor.getSelectedBand(),
                                    description.fromFirstOccurrenceOf ("new:", false, false),
                                    insertIndex);
        else if (description.startsWith ("move:"))
            moveCardTo (description.fromFirstOccurrenceOf ("move:", false, false).getIntValue(),
                        insertIndex);

        requestImmediateRebuild();
    };

    layoutContent();
    refreshAll();
    startUiTimer (uiTimerHz);
}

//==============================================================================
void PhlyNestEditor::paintContent (juce::Graphics& g)
{
    const int selected = processor.getSelectedBand();

    // Bölüm başlıkları (harf aralıklı, marka tipografisi).
    g.setColour (colTextMuted);
    g.setFont (font (13.0f, true));
    g.drawText ("B A N D S", marginX, bandsTitleY, 200, 16, juce::Justification::centredLeft);
    g.drawText (juce::String (processor.getNumBands()) + " / "
                    + juce::String (PhlyNestProcessor::maxBands),
                addBandButton.getX() - 12 - 80, bandsTitleY, 80, 16, juce::Justification::centredRight);

    g.drawText ("M O D U L E S", paletteX, titleY, paletteW, 16, juce::Justification::centredLeft);

    const auto chainTitle = juce::String ("S I G N A L   C H A I N");
    g.drawText (chainTitle, chainX, titleY, 320, 16, juce::Justification::centredLeft);

    // Hangi bandın zinciri gösteriliyor: Ember vurguyla.
    const auto chainTitleWidth = juce::GlyphArrangement::getStringWidthInt (font (13.0f, true), chainTitle);
    g.setColour (colAccent);
    g.drawText (letterSpaced ("BAND " + juce::String (selected + 1)),
                chainX + chainTitleWidth + 18, titleY, 200, 16, juce::Justification::centredLeft);

    const int numModules = processor.getNumSlots (selected);

    g.setColour (colTextMuted);
    g.drawText ("B A N D   O U T", bandGainBox.getX() - 12 - 140, titleY, 140, 16,
                juce::Justification::centredRight);
    g.drawText (juce::String (numModules) + (numModules == 1 ? " MODULE" : " MODULES"),
                editorWidth - marginX - 160, titleY, 160, 16, juce::Justification::centredRight);

    // Palet ipucu: iki satır (çiplerin hemen altında; çip sayısı modül
    // kayıt defterinden gelir).
    const int hintY = contentY + paletteChips.size() * (currentChipHeight() + paletteChipGap) + 6;
    g.setColour (colTextMuted.withAlpha (0.8f));
    g.setFont (font (12.5f));
    g.drawText ("Drag onto the chain,", paletteX, hintY, paletteW, 16, juce::Justification::centredLeft);
    g.drawText ("or click to append.", paletteX, hintY + 16, paletteW, 16, juce::Justification::centredLeft);
}

int PhlyNestEditor::currentChipHeight() const
{
    // Modül sayısı arttıkça çipler kısalır: palet + ipucu pencereye sığar.
    constexpr int hintHeight = 38;
    const int available = editorHeight - MotionStrip::preferredHeight - 24 - hintHeight - contentY;
    const int count = juce::jmax (1, paletteChips.size());

    return juce::jlimit (26, paletteChipH, available / count - paletteChipGap);
}

void PhlyNestEditor::layoutContent()
{
    addBandButton.setBounds (editorWidth - marginX - 124, bandsTitleY - 6, 124, 28);

    bandGainBox.setBounds (editorWidth - marginX - 160 - 16 - 96, titleY - 5, 96, 26);

    // Geçmiş düğmeleri: bant sayacının ("3 / 5") solunda, aynı satırda.
    redoButton.setBounds (addBandButton.getX() - 12 - 80 - 12 - 70, bandsTitleY - 6, 70, 28);
    undoButton.setBounds (redoButton.getX() - 6 - 70, bandsTitleY - 6, 70, 28);
    bandStrip.setBounds (marginX, stripY, editorWidth - 2 * marginX, stripH);

    int chipY = contentY;
    const int chipHeight = currentChipHeight();

    for (auto* chip : paletteChips)
    {
        chip->setBounds (paletteX, chipY, paletteW, chipHeight);
        chipY += chipHeight + paletteChipGap;
    }

    chainViewport.setBounds (chainX, contentY,
                             RackChainArea::widthForSlots (RackChainArea::visibleSlots),
                             ModuleCard::cardHeight + chainViewport.getScrollBarThickness() + 4);

    motionStrip.setBounds (marginX, editorHeight - MotionStrip::preferredHeight - 8,
                           editorWidth - 2 * marginX, MotionStrip::preferredHeight);
}

void PhlyNestEditor::timerTick()
{
    if (processor.getStructureVersion() != lastStructureVersion)
        refreshAll();

    // Geçmiş düğmeleri: parametre düzenlemeleri yapı sayılmaz, bu yüzden
    // her tikte yoklanır (ucuz).
    updateHistoryButtons();

    // Bant şeridinin arkasındaki giriş spektrumu.
    bandStrip.updateSpectrum (1.0f / (float) uiTimerHz);

    // Kart göstergeleri (COMP: kazanç azaltımı) + modülasyon halkaları.
    for (auto* card : cards)
    {
        card->updateMeter (1.0f / (float) uiTimerHz);
        card->updateModulationRings();
    }

    // MOTION şeridi: kaynakların canlı değeri + route sayacı.
    motionStrip.updateLiveValues();

    if (processor.getMotionVersion() != lastMotionVersion)
    {
        lastMotionVersion = processor.getMotionVersion();
        motionStrip.refresh();
        chainArea.repaint();
    }
}

//==============================================================================
void PhlyNestEditor::rebuildCards()
{
    cards.clear(); // eski kartlar: dtor'ları açık değer balonlarını da kapatır

    const int band = processor.getSelectedBand();
    const int count = processor.getNumSlots (band);

    for (int i = 0; i < count; ++i)
    {
        auto* card = cards.add (new ModuleCard (processor, band, i, processor.getSlotUid (band, i)));

        // PhlyMotion: "önce çipi seç, sonra knob'a tıkla" akışı + tazeleme.
        card->getArmedModulationSource = [this] { return motionStrip.getArmedSource(); };
        card->onModulationChanged = [this]
        {
            motionStrip.clearArmedSource();
            motionStrip.refresh();
        };

        chainArea.addAndMakeVisible (card);
    }

    chainArea.layoutCards();
    chainArea.repaint();

    if (scrollToEndPending)
    {
        scrollToEndPending = false;
        chainViewport.setViewPosition (chainArea.getWidth(), 0); // sona kırpılır
    }
}

void PhlyNestEditor::refreshAll()
{
    lastStructureVersion = processor.getStructureVersion();

    rebuildCards();
    bandStrip.rebuild();
    addBandButton.setEnabled (processor.canAddBand());
    repaint(); // sayaçlar + başlıklar
}

void PhlyNestEditor::performUndo (bool redo)
{
    const bool changed = redo ? processor.redo() : processor.undo();

    if (changed)
        refreshAll(); // yapı sürümü değişti: kartlar + şerit baştan

    updateHistoryButtons();
}

void PhlyNestEditor::updateHistoryButtons()
{
    // Marka düğme çizimi devre dışı durumu ayırmaz: yapılacak adım yoksa
    // düğme soluk okunur.
    for (auto [button, available] : { std::pair<juce::TextButton*, bool> { &undoButton, processor.canUndo() },
                                      std::pair<juce::TextButton*, bool> { &redoButton, processor.canRedo() } })
    {
        button->setEnabled (available);
        button->setAlpha (available ? 1.0f : 0.35f);
    }
}

bool PhlyNestEditor::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();

    if (! mods.isCommandDown())
        return false; // diğer tuşlar DAW'a geçsin (ör. boşluk = çal/durdur)

    if (key.getKeyCode() == 'Z' || key.getKeyCode() == 'z')
    {
        performUndo (mods.isShiftDown());
        return true;
    }

    if (key.getKeyCode() == 'Y' || key.getKeyCode() == 'y')
    {
        performUndo (true);
        return true;
    }

    return false;
}

void PhlyNestEditor::selectBand (int band)
{
    if (band == processor.getSelectedBand())
        return;

    // Seçim görünüm durumudur (yapı değil): yalnızca kartlar ve vurgular tazelenir.
    processor.setSelectedBand (band);
    chainViewport.setViewPosition (0, 0);
    rebuildCards();
    bandGainBox.repaint();
    bandStrip.repaint();
    repaint();
}

void PhlyNestEditor::requestImmediateRebuild()
{
    // Kaynak kart, JUCE sürükleme makinesi işini bitirmeden silinmemeli:
    // tazelemeyi bir sonraki olay turuna ertele (tıklamalarda da anında hissedilir).
    juce::Component::SafePointer<PhlyNestEditor> safe (this);

    juce::MessageManager::callAsync ([safe]
    {
        if (safe != nullptr)
            safe->refreshAll();
    });
}

void PhlyNestEditor::addModuleFromChip (const ModulePaletteChip& chip)
{
    processor.addModule (processor.getSelectedBand(), chip.getTypeId());
    scrollToEndPending = true;
    requestImmediateRebuild();
}

void PhlyNestEditor::moveCardTo (int uid, int insertIndex)
{
    const auto address = processor.findSlot (uid);

    if (! address.isValid())
        return;

    const int from = address.slot;

    // Kart çıkarıldığında sonraki indeksler bir sola kayar; hedef konum
    // "çıkarma sonrası" listeye çevrilir (moveChild nihai indeks ister).
    const int finalIndex = insertIndex > from ? insertIndex - 1 : insertIndex;
    processor.moveSlot (address.band, from, finalIndex);
}

