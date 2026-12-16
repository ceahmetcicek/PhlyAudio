#include "MotionStrip.h"

#include "MotionInspector.h"
#include "PhlyTheme.h"
#include "PluginProcessor.h"

using namespace phly::ui;

//==============================================================================
namespace
{
    constexpr int chipWidth = 92;
    constexpr int chipHeight = 38;
    constexpr int chipGap = 6;
    constexpr int macroKnobSize = 52;
    constexpr int macroCellWidth = 76;  // knob + etiket ortalanır
    constexpr int macroLabelHeight = 13;
}

//==============================================================================
// ModSourceChip
//==============================================================================
ModSourceChip::ModSourceChip (int sourceIdToUse, juce::String labelToUse)
    : sourceId (sourceIdToUse), label (std::move (labelToUse))
{
    setTooltip (label + " - drag onto a knob; or click once to arm, then click a knob. Click again for settings.");
}

void ModSourceChip::setArmed (bool shouldBeArmed)
{
    if (armed != shouldBeArmed)
    {
        armed = shouldBeArmed;
        repaint();
    }
}

void ModSourceChip::setLiveValue (float value)
{
    // Yalnızca görünür bir değişimde yeniden çiz (30 Hz'de ucuz kalsın).
    if (std::abs (value - liveValue) > 0.01f)
    {
        liveValue = value;
        repaint();
    }
}

void ModSourceChip::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

    g.setColour (colControlFill);
    g.fillRoundedRectangle (bounds, 6.0f);

    g.setColour (armed ? colAccent : juce::Colours::white.withAlpha (hovered ? 0.22f : 0.10f));
    g.drawRoundedRectangle (bounds, 6.0f, armed ? 1.6f : 1.2f);

    // Ad.
    g.setColour (armed ? colText : colText.withAlpha (0.85f));
    g.setFont (font (12.0f, true));
    g.drawText (label, getLocalBounds().withTrimmedBottom (10).withTrimmedLeft (8),
                juce::Justification::centredLeft);

    // Canlı değer: alt kenarda ince çizgi. LFO çift yönlü (ortadan), ENV soldan.
    const auto track = juce::Rectangle<float> (bounds.getX() + 8.0f, bounds.getBottom() - 8.0f,
                                               bounds.getWidth() - 16.0f, 2.5f);

    g.setColour (colTrack);
    g.fillRoundedRectangle (track, 1.25f);

    const bool bipolar = sourceId <= phly::core::numLfos;
    const auto value = juce::jlimit (bipolar ? -1.0f : 0.0f, 1.0f, liveValue);

    juce::Rectangle<float> fill;

    if (bipolar)
    {
        const auto centre = track.getCentreX();
        const auto half = track.getWidth() * 0.5f * std::abs (value);
        fill = juce::Rectangle<float> (value >= 0.0f ? centre : centre - half, track.getY(),
                                       juce::jmax (1.5f, half), track.getHeight());
    }
    else
    {
        fill = track.withWidth (juce::jmax (1.5f, track.getWidth() * value));
    }

    g.setColour (colAccent);
    g.fillRoundedRectangle (fill, 1.25f);
}

void ModSourceChip::mouseEnter (const juce::MouseEvent&) { hovered = true;  repaint(); }
void ModSourceChip::mouseExit  (const juce::MouseEvent&) { hovered = false; repaint(); }

void ModSourceChip::mouseDown (const juce::MouseEvent&)
{
    dragStarted = false;
}

void ModSourceChip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStarted || ! e.mouseWasDraggedSinceMouseDown())
        return;

    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
        if (! container->isDragAndDropActive())
        {
            dragStarted = true;
            container->startDragging ("mod:" + juce::String (sourceId), this);
        }
}

void ModSourceChip::mouseUp (const juce::MouseEvent& e)
{
    // Sürükleme olmadıysa tıklama: kaynağı seç / seçimi kaldır.
    if (! dragStarted && contains (e.getPosition()) && onClick)
        onClick();
}

//==============================================================================
// MotionStrip
//==============================================================================
MotionStrip::MotionStrip (PhlyNestProcessor& processorToControl)
    : processor (processorToControl)
{
    // Kaynak çipleri: LFO 1..4 + ENV (makrolar knob olarak altta).
    for (int i = 0; i < phly::core::numLfos; ++i)
    {
        const int id = phly::core::lfoSourceId (i);
        auto* chip = chips.add (new ModSourceChip (id, "LFO " + juce::String (i + 1)));
        chip->onClick = [this, id]
        {
            if (armedSource == id)
                openInspector (id);
            else
                setArmedSource (id);
        };
        addAndMakeVisible (chip);
    }

    {
        const int id = phly::core::envelopeSourceId;
        auto* chip = chips.add (new ModSourceChip (id, "ENV"));
        chip->onClick = [this, id]
        {
            if (armedSource == id)
                openInspector (id);
            else
                setArmedSource (id);
        };
        addAndMakeVisible (chip);
    }

    // Makro knob'ları: APVTS parametreleri (DAW otomasyonuna açık).
    for (int i = 0; i < phly::core::numMacros; ++i)
    {
        auto& knob = macroKnobs[(size_t) i];

        knob.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                  juce::MathConstants<float>::pi * 2.75f, true);
        knob.setValueDisplay ([] (float v) { return juce::String (juce::roundToInt (v)); },
                              [] (float) { return juce::String ("%"); });
        knob.setTooltip ("Macro " + juce::String (i + 1)
                         + " - drag the chip above onto a knob, then move this macro");
        addAndMakeVisible (knob);

        macroAttachments[(size_t) i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.getApvts(), "macro" + juce::String (i + 1), knob);
    }

    clearButton.setTooltip ("Remove every modulation route (one undo step)");
    clearButton.onClick = [this]
    {
        processor.clearModulationRoutes();
        refresh();
    };
    addAndMakeVisible (clearButton);

    refresh();
}

MotionStrip::~MotionStrip()
{
    if (inspectorBox != nullptr)
        inspectorBox->dismiss();

    for (auto& knob : macroKnobs)
        knob.closeValueEntry();
}

void MotionStrip::openInspector (int sourceId)
{
    if (inspectorBox != nullptr)
        inspectorBox->dismiss();

    ModSourceChip* chip = nullptr;

    for (auto* candidate : chips)
        if (candidate->getSourceId() == sourceId)
            chip = candidate;

    if (chip == nullptr)
        return;

    auto content = std::make_unique<MotionInspector> (processor, sourceId);
    inspectorBox = &juce::CallOutBox::launchAsynchronously (std::move (content),
                                                            chip->getScreenBounds(),
                                                            nullptr);
    inspectorBox->setLookAndFeel (&getLookAndFeel());
}

//==============================================================================
void MotionStrip::setArmedSource (int sourceId)
{
    armedSource = sourceId;

    for (auto* chip : chips)
        chip->setArmed (chip->getSourceId() == sourceId);

    repaint();
}

void MotionStrip::clearArmedSource()
{
    setArmedSource (0);
}

void MotionStrip::updateLiveValues()
{
    for (auto* chip : chips)
        chip->setLiveValue (processor.getModulationSourceValue (chip->getSourceId()));
}

void MotionStrip::refresh()
{
    const auto count = processor.getMotionState().numRoutes;

    if (count != shownRouteCount)
    {
        shownRouteCount = count;
        clearButton.setEnabled (count > 0);
        clearButton.setAlpha (count > 0 ? 1.0f : 0.4f);
        repaint();
    }
}

//==============================================================================
void MotionStrip::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.setColour (colControlFill.withAlpha (0.35f));
    g.fillRoundedRectangle (bounds, 8.0f);

    g.setColour (colTextMuted);
    g.setFont (font (13.0f, true));
    g.drawText ("M O T I O N", 12, 8, 160, 16, juce::Justification::centredLeft);

    // Makro etiketleri (knob'ların altında, hücre genişliğinde ortalı).
    g.setFont (font (10.0f, true));
    g.setColour (colTextMuted);

    for (int i = 0; i < phly::core::numMacros; ++i)
    {
        const auto knobBounds = macroKnobs[(size_t) i].getBounds();
        g.drawText ("MACRO " + juce::String (i + 1),
                    juce::Rectangle<int> (knobBounds.getCentreX() - macroCellWidth / 2,
                                          knobBounds.getBottom() + 1, macroCellWidth, macroLabelHeight),
                    juce::Justification::centred);
    }

    // Route sayacı + ipucu.
    g.setColour (shownRouteCount > 0 ? colAccent : colTextMuted);
    g.setFont (font (12.0f, true));
    g.drawText (juce::String (shownRouteCount) + (shownRouteCount == 1 ? " ROUTE" : " ROUTES"),
                clearButton.getX() - 12 - 90, clearButton.getY(), 90, clearButton.getHeight(),
                juce::Justification::centredRight);

    // İpucu: başlığın altında (çip satırıyla aynı hizada başlar).
    g.setColour (armedSource != 0 ? colAccent.withAlpha (0.9f) : colTextMuted.withAlpha (0.65f));
    g.setFont (font (10.5f, armedSource != 0));
    g.drawFittedText (armedSource != 0 ? "Now click a knob" : "Drag a chip onto a knob",
                      12, 30, 110, 28, juce::Justification::topLeft, 2, 0.9f);
}

void MotionStrip::resized()
{
    auto area = getLocalBounds().reduced (12, 8);
    area.removeFromLeft (120); // "M O T I O N" başlığı + ipucu

    // Üst satır: kaynak çipleri.
    auto chipRow = area.removeFromTop (chipHeight);

    for (auto* chip : chips)
    {
        chip->setBounds (chipRow.removeFromLeft (chipWidth));
        chipRow.removeFromLeft (chipGap);
    }

    area.removeFromTop (6);

    // Alt satır: makro hücreleri (knob + etiket), sağda CLEAR.
    auto bottomRow = area.removeFromTop (macroKnobSize + macroLabelHeight);
    clearButton.setBounds (bottomRow.removeFromRight (72).withSizeKeepingCentre (72, 24));

    for (int i = 0; i < phly::core::numMacros; ++i)
    {
        const auto cell = bottomRow.removeFromLeft (macroCellWidth);
        macroKnobs[(size_t) i].setBounds (juce::Rectangle<int> (macroKnobSize, macroKnobSize)
                                              .withCentre ({ cell.getCentreX(), cell.getY() + macroKnobSize / 2 }));
    }
}
