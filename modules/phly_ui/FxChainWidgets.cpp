#include "FxChainWidgets.h"

#include "PhlyTheme.h"

using namespace phly::ui;

//==============================================================================
ModulePaletteChip::ModulePaletteChip (const phly::core::ModuleType& moduleType)
    : typeId (moduleType.typeId), displayName (moduleType.displayName)
{
    setTooltip (displayName + " - drag onto the chain, or click to append");
}

void ModulePaletteChip::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    const bool active = isEnabled();

    g.setColour (colControlFill.withAlpha (active ? 1.0f : 0.4f));
    g.fillRoundedRectangle (bounds, 8.0f);

    g.setColour (hovered && active ? colAccent.withAlpha (0.75f)
                                   : juce::Colours::white.withAlpha (0.10f));
    g.drawRoundedRectangle (bounds, 8.0f, 1.2f);

    if (hovered && active)
    {
        g.setColour (colAccent.withAlpha (0.08f));
        g.drawRoundedRectangle (bounds.expanded (1.5f), 9.5f, 2.5f);
    }

    // Tutamaç noktaları: "tut ve zincire sürükle" işareti (sol kenar).
    g.setColour (juce::Colours::white.withAlpha (active ? 0.28f : 0.12f));

    for (int col = 0; col < 2; ++col)
        for (int row = 0; row < 3; ++row)
            g.fillEllipse (12.0f + (float) col * 4.0f,
                           (float) getHeight() * 0.5f - 7.0f + (float) row * 5.0f,
                           2.4f, 2.4f);

    g.setColour (active ? colText : colTextMuted.withAlpha (0.5f));
    g.setFont (font (15.0f, true));
    g.drawText (displayName, getLocalBounds().withTrimmedLeft (30), juce::Justification::centredLeft);
}

void ModulePaletteChip::mouseEnter (const juce::MouseEvent&)
{
    hovered = true;
    repaint();
}

void ModulePaletteChip::mouseExit (const juce::MouseEvent&)
{
    hovered = false;
    repaint();
}

void ModulePaletteChip::mouseDown (const juce::MouseEvent&)
{
    dragStarted = false;
}

void ModulePaletteChip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStarted || ! e.mouseWasDraggedSinceMouseDown())
        return;

    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
        if (! container->isDragAndDropActive())
        {
            dragStarted = true;
            container->startDragging ("new:" + typeId, this);
        }
}

void ModulePaletteChip::mouseUp (const juce::MouseEvent& e)
{
    // Sürükleme başlamadıysa ve imleç hâlâ çipin üzerindeyse: tıkla = sona ekle.
    if (! dragStarted && contains (e.getPosition()) && onClick)
        onClick();
}
//==============================================================================
RackChainArea::RackChainArea() = default;

void RackChainArea::layoutCards()
{
    // Kartlar kendi genişlikleriyle (tek ya da çok sütunlu) soldan dizilir.
    int x = 0;

    for (auto* card : getCards())
    {
        card->setBounds (x, 0, card->getCardWidth(), ModuleCard::cardHeight);
        x += card->getCardWidth() + gap;
    }

    // Kartlar + her zaman en az bir boş yuva (sona bırakma hedefi); kısa
    // zincirlerde görünür alan boş yuvalarla dolu kalır.
    setSize (juce::jmax (widthForSlots (visibleSlots), x + ModuleCard::cardWidth),
             ModuleCard::cardHeight);
}

juce::Array<ModuleCard*> RackChainArea::getCards() const
{
    juce::Array<ModuleCard*> result;

    for (auto* child : getChildren())
        if (auto* card = dynamic_cast<ModuleCard*> (child))
            result.add (card);

    return result;
}

int RackChainArea::cardsEnd() const
{
    const auto cards = getCards();
    return cards.isEmpty() ? 0 : cards.getLast()->getRight() + gap;
}

int RackChainArea::caretXForIndex (int index) const
{
    const auto cards = getCards();
    const int x = index < cards.size() ? cards[index]->getX() : cardsEnd();
    return x - gap / 2 - 1;
}

//==============================================================================
void RackChainArea::paint (juce::Graphics& g)
{
    // Boş yuvalar: kesikli çerçeve + "+" — görünür bırakma hedefleri.
    for (int x = cardsEnd(); x + ModuleCard::cardWidth <= getWidth(); x += ModuleCard::cardWidth + gap)
    {
        const auto slot = juce::Rectangle<int> (x, 0, ModuleCard::cardWidth, ModuleCard::cardHeight);

        juce::Path outline;
        outline.addRoundedRectangle (slot.toFloat().reduced (0.75f), 8.0f);

        juce::Path dashed;
        const float dashes[] = { 4.0f, 5.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, outline, dashes, 2);

        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillPath (dashed);

        const auto centre = slot.getCentre();
        constexpr int arm = 7;

        g.setColour (juce::Colours::white.withAlpha (0.13f));
        g.drawLine ((float) (centre.x - arm), (float) centre.y,
                    (float) (centre.x + arm), (float) centre.y, 1.4f);
        g.drawLine ((float) centre.x, (float) (centre.y - arm),
                    (float) centre.x, (float) (centre.y + arm), 1.4f);
    }

    // Ekleme imleci: Ember çizgi + yumuşak parıltı.
    if (caretIndex >= 0)
    {
        const auto caretX = (float) juce::jlimit (0, getWidth() - 3, caretXForIndex (caretIndex));
        const juce::Rectangle<float> caret (caretX, 6.0f, 2.5f, (float) ModuleCard::cardHeight - 12.0f);

        g.setColour (colAccent.withAlpha (0.18f));
        g.fillRoundedRectangle (caret.expanded (3.0f, 0.0f), 3.0f);

        g.setColour (colAccent);
        g.fillRoundedRectangle (caret, 1.2f);
    }
}

//==============================================================================
bool RackChainArea::isInterestedInDragSource (const SourceDetails& details)
{
    const auto description = details.description.toString();

    if (description.startsWith ("move:"))
        return true;

    return description.startsWith ("new:");
}

void RackChainArea::itemDragEnter (const SourceDetails& details)
{
    updateCaretFor (details);
}

void RackChainArea::itemDragMove (const SourceDetails& details)
{
    updateCaretFor (details);

    // Kaydırma alanının kenarına yaklaşınca görünmeyen yuvalara doğru kay.
    if (auto* viewport = findParentComponentOfClass<juce::Viewport>())
    {
        const auto inViewport = viewport->getLocalPoint (this, details.localPosition);
        viewport->autoScroll (inViewport.x, inViewport.y, 40, 12);
    }
}

void RackChainArea::itemDragExit (const SourceDetails&)
{
    if (caretIndex != -1)
    {
        caretIndex = -1;
        repaint();
    }
}

void RackChainArea::itemDropped (const SourceDetails& details)
{
    const auto description = details.description.toString();
    const int index = insertionIndexForX (details.localPosition.x);

    caretIndex = -1;
    repaint();

    if (onItemDropped)
        onItemDropped (description, index);
}

//==============================================================================
int RackChainArea::insertionIndexForX (int x) const
{
    // İmleç kaç kartın MERKEZİNİ geçtiyse ekleme indeksi odur.
    int index = 0;

    for (const auto* card : getCards())
        if (x > card->getBounds().getCentreX())
            ++index;

    return index;
}

int RackChainArea::indexOfCardUid (int uid) const
{
    int index = 0;

    for (const auto* child : getChildren())
        if (const auto* card = dynamic_cast<const ModuleCard*> (child))
        {
            if (card->getSlotUid() == uid)
                return index;

            ++index;
        }

    return -1;
}

void RackChainArea::updateCaretFor (const SourceDetails& details)
{
    const auto description = details.description.toString();
    int index = insertionIndexForX (details.localPosition.x);

    if (description.startsWith ("move:"))
    {
        const int uid = description.fromFirstOccurrenceOf ("move:", false, false).getIntValue();
        const int from = indexOfCardUid (uid);

        // Kendi konumunun iki yanı "değişiklik yok" demektir; imleci gizle.
        if (from >= 0 && (index == from || index == from + 1))
            index = -1;
    }

    if (index != caretIndex)
    {
        caretIndex = index;
        repaint();
    }
}

