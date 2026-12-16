#include "ModuleCard.h"

#include <cmath>
#include <iterator>

#include "CustomCards.h"
#include "Modulation.h"
#include "PhlyModule.h"
#include "PhlyTheme.h"

using namespace phly::ui;

//==============================================================================
namespace
{
    // Okunurluk (7d geri bildirimi: "yazılar çok küçük"): knob'lar kart
    // genişliğine yakın, her knob'un altında adı; düğmeler tam genişlikte.
    constexpr int maxKnobSize     = 104;
    constexpr int knobLabelHeight = 16;
    constexpr int toggleRowHeight = 26;
    constexpr int togglePadding   = 6;
    constexpr int toggleGap       = 4;
    constexpr int bypassRowHeight = 34;
}

//==============================================================================
ModuleCard::ModuleCard (phly::ui::FxRackHost& processorToControl, int bandIndexToUse,
                        int slotIndexToUse, int slotUid)
    : processor (processorToControl), uid (slotUid),
      bandIndex (bandIndexToUse), slotIndex (slotIndexToUse)
{
    if (const auto* type = phly::core::findModuleType (processor.getSlotTypeId (bandIndex, slotIndex)))
    {
        columns = juce::jmax (1, type->cardColumns);

        if (type->hasGainReductionMeter)
        {
            reductionMeter = std::make_unique<PhlyReductionMeter>();
            addAndMakeVisible (*reductionMeter);
        }
    }

    // Özel panel (EQ8 gibi): üretilen kontroller yerine ortak panel.
    customBody = createCustomCardBody (processor, uid, processor.getSlotTypeId (bandIndex, slotIndex));

    if (customBody != nullptr)
        addAndMakeVisible (*customBody);
    else
        buildControls();

    bypassButton.setTooltip ("Bypass this slot (click-free, 20 ms crossfade)");
    bypassButton.setClickingTogglesState (true);

    if (processor.isSlotBypassed (bandIndex, slotIndex))
        bypassButton.setToggleState (true, juce::dontSendNotification);

    bypassButton.onClick = [this]
    {
        if (int band, slot; currentAddress (band, slot))
            processor.setSlotBypassed (band, slot, bypassButton.getToggleState());

        applyBypassVisuals();
    };

    addAndMakeVisible (bypassButton);

    closeButton.setTooltip ("Remove this module from the chain");
    closeButton.onClick = [this]
    {
        if (int band, slot; currentAddress (band, slot))
            processor.removeSlot (band, slot);
    };

    addAndMakeVisible (closeButton);

    applyBypassVisuals();
}

ModuleCard::~ModuleCard()
{
    // Açık bir değer girişi balonu varsa kapat (balon kendini asenkron kapatır;
    // knob silinmeden önce çağrılmalı — aksi hâlde sarkan işaretçi kalır).
    for (auto* knob : knobs)
        knob->closeValueEntry();
}

//==============================================================================
void ModuleCard::buildControls()
{
    const auto* type = phly::core::findModuleType (processor.getSlotTypeId (bandIndex, slotIndex));

    if (type == nullptr)
        return;

    for (int p = 0; p < (int) type->params.size(); ++p)
    {
        const auto& descriptor = type->params[(size_t) p];
        const auto value = processor.getSlotParamValue (bandIndex, slotIndex, p);

        if (descriptor.kind == phly::core::ParamKind::Knob)
        {
            auto* knob = knobs.add (new PhlyKnob());
            knob->setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                       juce::MathConstants<float>::pi * 2.75f,
                                       true);

            // Modül aralığı float'tur; Slider double aralık ister: alanları taşı.
            const auto& source = descriptor.range;
            juce::NormalisableRange<double> range ((double) source.start, (double) source.end);
            range.interval = (double) source.interval;
            range.skew = (double) source.skew;
            range.symmetricSkew = source.symmetricSkew;

            knob->setNormalisableRange (range);
            knob->setValueDisplay (descriptor.displayValueFromValue,
                                   descriptor.displayUnitFromValue);
            knob->setDoubleClickReturnValue (true, (double) descriptor.defaultValue);

            if (descriptor.bipolar)
                // Çift yönlü parametrede yay SIFIRDAN başlar.
                knob->setArcOrigin (descriptor.range.start < 0.0f && descriptor.range.end > 0.0f
                                        ? 0.0 : (double) descriptor.defaultValue);
            knob->setTooltip (descriptor.name + " - hold Shift for fine, right-click to type");
            knob->setValue (value, juce::dontSendNotification);
            knob->onValueChange = [this, p, knob] { applyParamValue (p, (float) knob->getValue()); };

            // DAW otomasyon jesti: sürükleme boyunca tek begin/end çifti.
            knob->onDragStart = [this, p]
            {
                if (int band, slot; currentAddress (band, slot))
                    processor.beginSlotParamGesture (band, slot, p);
            };

            knob->onDragEnd = [this, p]
            {
                if (int band, slot; currentAddress (band, slot))
                    processor.endSlotParamGesture (band, slot, p);
            };

            // Seçili (armed) bir modülasyon kaynağı varsa knob'a tıklamak
            // route kurar (sürükleyemeyen kullanıcı için ikinci yol).
            knob->onArmedClick = [this, p]
            {
                const int source = getArmedModulationSource ? getArmedModulationSource() : 0;

                if (source == 0)
                    return false;

                processor.addModulationRoute (source, uid, p, 0.35f);

                if (onModulationChanged)
                    onModulationChanged();

                return true;
            };

            // Sağ tık: route varsa derinlik/silme menüsü; yoksa PhlyKnob'un
            // normal değer girişi açılır (callback false döner).
            knob->onRightClick = [this, p]
            {
                if (processor.findModulationRoute (uid, p, false).sourceId == 0)
                    return false;

                showRouteMenu (p);
                return true;
            };

            addAndMakeVisible (knob);
            knobEntries.push_back ({ knob, p, descriptor.name.toUpperCase() });
        }
        else
        {
            auto* button = toggleButtons.add (new juce::TextButton());
            const bool isSelector = descriptor.kind == phly::core::ParamKind::Selector;
            const int numChoices = descriptor.choices.size();

            button->setTooltip (isSelector ? descriptor.name + " - click to switch"
                                           : descriptor.name);

            if (isSelector)
            {
                button->onClick = [this, p, numChoices, button]
                {
                    int band = -1, slot = -1;

                    if (! currentAddress (band, slot) || numChoices < 2)
                        return;

                    const int next = ((int) std::lround (processor.getSlotParamValue (band, slot, p)) + 1)
                                     % numChoices;
                    applyParamValue (p, (float) next);
                    syncToggleVisuals();
                };
            }
            else
            {
                button->setClickingTogglesState (true);
                button->onClick = [this, p, button]
                {
                    applyParamValue (p, button->getToggleState() ? 1.0f : 0.0f);
                };
            }

            addAndMakeVisible (button);
            toggleEntries.push_back ({ button, p, isSelector });
        }
    }

    syncToggleVisuals();
}

//==============================================================================
void ModuleCard::applyParamValue (int paramIndex, float value)
{
    if (int band, slot; currentAddress (band, slot))
        processor.setSlotParamValue (band, slot, paramIndex, value);
}

void ModuleCard::syncToggleVisuals()
{
    const auto* type = phly::core::findModuleType (processor.getSlotTypeId (bandIndex, slotIndex));

    if (type == nullptr)
        return;

    for (const auto& entry : toggleEntries)
    {
        const auto value = processor.getSlotParamValue (bandIndex, slotIndex, entry.paramIndex);
        const auto& descriptor = type->params[(size_t) entry.paramIndex];

        if (entry.isSelector)
        {
            const auto lastChoice = juce::jmax (0, descriptor.choices.size() - 1);
            const auto choice = juce::jlimit (0, lastChoice, (int) std::lround (value));

            // Seçici bir aç/kapa düğmesi değildir: hiçbir seçenek "açık"
            // (Ember) yanmaz; yalnızca yazı seçenekler arasında değişir
            // (Low-pass <-> High-pass). Okunur kalsın diye metin her zaman
            // ana renkte çizilir (bkz. PhlyLookAndFeel: açık = ana renk).
            entry.button->setButtonText (descriptor.choices.size() > 0
                                             ? descriptor.choices[choice]
                                             : juce::String());
            entry.button->setToggleState (false, juce::dontSendNotification);
            entry.button->setColour (juce::TextButton::textColourOffId, colText);
        }
        else
        {
            entry.button->setButtonText (descriptor.id.toUpperCase());
            entry.button->setToggleState (value >= 0.5f, juce::dontSendNotification);
        }
    }
}

void ModuleCard::applyBypassVisuals()
{
    const bool bypassed = bypassButton.getToggleState();

    for (auto* knob : knobs)
        knob->setAlpha (bypassed ? 0.35f : 1.0f);

    for (auto* button : toggleButtons)
        button->setAlpha (bypassed ? 0.35f : 1.0f);

    if (reductionMeter != nullptr)
        reductionMeter->setDimmed (bypassed);

    if (customBody != nullptr)
        customBody->setAlpha (bypassed ? 0.45f : 1.0f);

    repaint();
}

void ModuleCard::updateMeter (float elapsedSeconds)
{
    if (reductionMeter != nullptr)
        reductionMeter->update (processor.getSlotGainReduction (uid), elapsedSeconds);
}

void ModuleCard::refreshParameterValues()
{
    int band = -1, slot = -1;

    if (! currentAddress (band, slot))
        return;

    for (const auto& entry : knobEntries)
        if (entry.knob != nullptr)
            entry.knob->setValue ((double) processor.getSlotParamValue (band, slot, entry.paramIndex),
                                  juce::dontSendNotification);

    syncToggleVisuals();
}

void ModuleCard::updateModulationRings()
{
    // Route'lu knob'ların halkası canlı hareket eder: yalnızca onları
    // yeniden çiz (kartın tamamı değil).
    for (const auto& entry : knobEntries)
    {
        const auto route = processor.findModulationRoute (uid, entry.paramIndex, false);

        if (route.sourceId != 0)
            repaint (entry.knob->getBounds().expanded (4));
    }
}

int ModuleCard::knobParamAt (juce::Point<int> position) const
{
    for (const auto& entry : knobEntries)
        if (entry.knob->getBounds().contains (position))
            return entry.paramIndex;

    return -1;
}

//==============================================================================
bool ModuleCard::isInterestedInDragSource (const SourceDetails& details)
{
    return details.description.toString().startsWith ("mod:");
}

void ModuleCard::itemDragEnter (const SourceDetails& details)
{
    itemDragMove (details);
}

void ModuleCard::itemDragMove (const SourceDetails& details)
{
    const auto target = knobParamAt (details.localPosition);

    if (target != modulationDropTarget)
    {
        modulationDropTarget = target;
        repaint();
    }
}

void ModuleCard::itemDragExit (const SourceDetails&)
{
    if (modulationDropTarget != -1)
    {
        modulationDropTarget = -1;
        repaint();
    }
}

void ModuleCard::itemDropped (const SourceDetails& details)
{
    const auto target = knobParamAt (details.localPosition);
    const auto sourceId = details.description.toString().fromFirstOccurrenceOf ("mod:", false, false).getIntValue();

    modulationDropTarget = -1;
    repaint();

    if (target < 0 || sourceId <= 0)
        return;

    processor.addModulationRoute (sourceId, uid, target, 0.35f);

    if (onModulationChanged)
        onModulationChanged();
}

//==============================================================================
void ModuleCard::showRouteMenu (int paramIndex)
{
    const auto route = processor.findModulationRoute (uid, paramIndex, false);

    if (route.sourceId == 0)
        return;

    static constexpr int depthChoices[] { 100, 50, 25, -25, -50, -100 };

    juce::PopupMenu menu;
    menu.addSectionHeader (phly::core::sourceName (route.sourceId));

    for (int i = 0; i < (int) std::size (depthChoices); ++i)
    {
        const auto depth = depthChoices[i] * 0.01f;
        menu.addItem (i + 1, juce::String (depthChoices[i]) + " %", true,
                      std::abs (route.depth - depth) < 0.005f);
    }

    menu.addSeparator();
    menu.addItem (100, "Remove modulation");

    juce::Component::SafePointer<ModuleCard> safe (this);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [safe, paramIndex, route] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;

                            if (result == 100)
                                safe->processor.removeModulationRoutes (safe->uid, paramIndex, false);
                            else if (result >= 1 && result <= (int) std::size (depthChoices))
                                safe->processor.addModulationRoute (route.sourceId, safe->uid, paramIndex,
                                                                    depthChoices[result - 1] * 0.01f);

                            if (safe->onModulationChanged)
                                safe->onModulationChanged();

                            safe->repaint();
                        });
}

bool ModuleCard::currentAddress (int& band, int& slot) const
{
    const auto address = processor.findSlot (uid);
    band = address.band;
    slot = address.slot;
    return address.isValid();
}

//==============================================================================
void ModuleCard::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

    // Kart zemini: hafif dikey gradyan + ince çerçeve.
    g.setGradientFill (juce::ColourGradient (colKnobTop.withAlpha (0.55f), 0.0f, 0.0f,
                                             colControlFill, 0.0f, (float) getHeight(), false));
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawRoundedRectangle (bounds, 8.0f, 1.0f);

    // "Lamba ışığı": knob'ların ardında sıcak parıltı (tek başına editörlerle aynı dil).
    // Bypass'ta parıltı da sönükleşir: kart bütünüyle "kapalı" okunur.
    const float glowAlpha = bypassButton.getToggleState() ? 0.02f : 0.07f;

    for (const auto& entry : knobEntries)
    {
        // Parametre adı: knob'un hemen altında (FILTER'da CUTOFF/RESONANCE
        // ayrımı buradan okunur).
        g.setColour (bypassButton.getToggleState() ? colTextMuted.withAlpha (0.35f) : colTextMuted);
        g.setFont (font (11.5f, true));
        g.drawText (entry.label,
                    entry.knob->getBounds().withY (entry.knob->getBottom() - 4)
                        .withHeight (knobLabelHeight).expanded (4, 0),
                    juce::Justification::centred);

        const auto centre = entry.knob->getBounds().toFloat().getCentre();
        g.setGradientFill (juce::ColourGradient (colAccent.withAlpha (glowAlpha), centre.x, centre.y - 24.0f,
                                                 colAccent.withAlpha (0.0f),     centre.x, centre.y + 120.0f,
                                                 true));
        g.fillEllipse (centre.x - 120.0f, centre.y - 120.0f, 240.0f, 240.0f);
    }

    // Üst şerit: ince ayırıcı çizgi.
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.fillRect (8, nameStripHeight - 1, getWidth() - 16, 1);

    // Tutamaç noktaları (sürüklenebilir işareti).
    g.setColour (juce::Colours::white.withAlpha (0.22f));
    for (int col = 0; col < 2; ++col)
        for (int row = 0; row < 3; ++row)
            g.fillEllipse (10.0f + (float) col * 4.0f, 10.0f + (float) row * 5.0f, 2.4f, 2.4f);

    // Modül adı.
    const auto* type = phly::core::findModuleType (processor.getSlotTypeId (bandIndex, slotIndex));

    g.setColour (bypassButton.getToggleState() ? colTextMuted : colText);
    g.setFont (font (14.0f, true));
    g.drawText (type != nullptr ? type->displayName : "?",
                getLocalBounds().withHeight (nameStripHeight)
                    .withTrimmedLeft (22).withTrimmedRight (22),
                juce::Justification::centred);
}

//==============================================================================
void ModuleCard::paintOverChildren (juce::Graphics& g)
{
    // Halkalar knob'ların ÜSTÜNE çizilir: knob'lar kartın çocuğudur ve
    // kartın paint'inden sonra çizilir.
    paintModulationRings (g);
}

void ModuleCard::paintModulationRings (juce::Graphics& g)
{
    // Host modülasyon sunmuyorsa (ör. PhlySynth FX zinciri) halka yoktur.
    if (! processor.supportsModulation())
        return;

    for (const auto& entry : knobEntries)
    {
        const auto route = processor.findModulationRoute (uid, entry.paramIndex, false);
        const bool isDropTarget = entry.paramIndex == modulationDropTarget;

        if (route.sourceId == 0 && ! isDropTarget)
            continue;

        const auto bounds = entry.knob->getBounds().toFloat();
        const auto centre = bounds.getCentre();
        const auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - 2.0f;

        if (isDropTarget)
        {
            // Bırakma hedefi: kesintisiz Ember halka.
            g.setColour (colAccent.withAlpha (0.85f));
            g.drawEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre), 2.0f);
            continue;
        }

        // Route var: knob yayının DIŞINDA ince bir halka. Renk beyazdır:
        // knob'un kendi değer yayı Ember olduğu için aynı renk ayırt
        // edilemiyordu. Dolu kısım kaynağın anlık değeri kadar uzar.
        const auto value = processor.getModulationSourceValue (route.sourceId);
        const auto amount = juce::jlimit (-1.0f, 1.0f, value * route.depth * (route.invert ? -1.0f : 1.0f));

        constexpr auto start = juce::MathConstants<float>::pi * 1.25f;
        constexpr auto end = juce::MathConstants<float>::pi * 2.75f;
        const auto centreAngle = (start + end) * 0.5f;
        const auto angle = centreAngle + amount * (end - start) * 0.5f;

        juce::Path ring;
        ring.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, start, end, true);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.strokePath (ring, juce::PathStrokeType (1.6f));

        if (std::abs (amount) > 0.005f)
        {
            juce::Path active;
            active.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                                  juce::jmin (centreAngle, angle), juce::jmax (centreAngle, angle), true);
            g.setColour (juce::Colours::white.withAlpha (0.92f));
            g.strokePath (active, juce::PathStrokeType (2.8f, juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::rounded));
        }

        // Orta işaret: modülasyonun sıfır noktası.
        const juce::Point<float> zero (centre.x + radius * std::sin (centreAngle),
                                       centre.y - radius * std::cos (centreAngle));
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre (zero));
    }
}

void ModuleCard::resized()
{
    auto area = getLocalBounds();

    // Üst şerit: ad ortada, kaldırma düğmesi sağda.
    auto strip = area.removeFromTop (nameStripHeight);
    closeButton.setBounds (strip.removeFromRight (24).reduced (3, 6));

    // Alt: BYPASS düğmesi.
    bypassButton.setBounds (area.removeFromBottom (bypassRowHeight).reduced (6, 3));

    // Özel panel: orta bölgenin tamamı.
    if (customBody != nullptr)
    {
        customBody->setBounds (area.reduced (6, 4));
        return;
    }

    // Toggle/seçici satırları: alt alta, tam genişlikte (etiketler sıkışmaz).
    const int numToggles = (int) toggleEntries.size();

    if (numToggles > 0)
    {
        auto toggleArea = area.removeFromBottom (numToggles * toggleRowHeight
                                                 + (numToggles + 1) * toggleGap)
                              .reduced (togglePadding, toggleGap);

        for (int i = 0; i < numToggles; ++i)
        {
            toggleEntries[(size_t) i].button->setBounds (toggleArea.removeFromTop (toggleRowHeight));
            toggleArea.removeFromTop (toggleGap);
        }
    }

    // Knob ızgarası: hücreler soldan sağa, yukarıdan aşağı (sütun = yuva
    // genişliği). Her hücre knob + altındaki ad etiketidir; knob boyu hem
    // hücreye hem sütun genişliğine sığar. GR göstergesi son hücredir.
    const int numKnobs = (int) knobEntries.size();
    const int numCells = numKnobs + (reductionMeter != nullptr ? 1 : 0);

    if (numCells > 0)
    {
        const int rows = (numCells + columns - 1) / columns;
        const int rowHeight = area.getHeight() / rows;
        const int size = juce::jmin (maxKnobSize, cardWidth - 4, rowHeight - knobLabelHeight);

        auto cellBounds = [&] (int index)
        {
            return juce::Rectangle<int> (area.getX() + (index % columns) * (cardWidth + cardGap),
                                         area.getY() + (index / columns) * rowHeight,
                                         cardWidth, rowHeight);
        };

        for (int i = 0; i < numKnobs; ++i)
        {
            const auto knobCentre = cellBounds (i).getCentre().translated (0, -knobLabelHeight / 2);

            knobEntries[(size_t) i].knob->setBounds (juce::Rectangle<int> (size, size)
                                                         .withCentre (knobCentre));
        }

        if (reductionMeter != nullptr)
            reductionMeter->setBounds (cellBounds (numKnobs).reduced (2, 6));
    }
}

//==============================================================================
void ModuleCard::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (e.y < nameStripHeight ? juce::MouseCursor::DraggingHandCursor
                                          : juce::MouseCursor::NormalCursor);
}

void ModuleCard::mouseDown (const juce::MouseEvent& e)
{
    draggingFromStrip = e.y < nameStripHeight;
}

void ModuleCard::mouseDrag (const juce::MouseEvent& e)
{
    if (! draggingFromStrip || ! e.mouseWasDraggedSinceMouseDown())
        return;

    draggingFromStrip = false; // tek seferlik: her sürükleme yeniden başlamalı

    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
        if (! container->isDragAndDropActive())
            container->startDragging ("move:" + juce::String (uid), this);
}
