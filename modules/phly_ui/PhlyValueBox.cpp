#include "PhlyValueBox.h"

#include "PhlyTheme.h"

namespace
{
    constexpr double pixelsPerRange = 300.0; // tüm aralık = 300 px sürükleme
    constexpr double wheelStep = 0.02;       // tekerlek: aralığın %2'si
}

//==============================================================================
PhlyValueBox::PhlyValueBox()
{
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
}

void PhlyValueBox::setActive (bool shouldBeActive)
{
    if (active != shouldBeActive)
    {
        active = shouldBeActive;
        setMouseCursor (active ? juce::MouseCursor::UpDownLeftRightResizeCursor
                               : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void PhlyValueBox::applyProportion (double proportion)
{
    if (setValue)
        setValue (range.convertFrom0to1 ((float) juce::jlimit (0.0, 1.0, proportion)));

    repaint();
}

//==============================================================================
void PhlyValueBox::paint (juce::Graphics& g)
{
    using namespace phly::ui;

    const auto value = getValue ? getValue() : defaultValue;
    const bool changed = highlightWhenChanged
                         && std::abs (value - defaultValue) > (range.end - range.start) * 0.001f;
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    const auto alpha = active ? 1.0f : 0.4f;

    g.setColour (colControlFill.withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (bounds, 6.0f);

    g.setColour (changed && active ? colAccent.withAlpha (hovered ? 1.0f : 0.8f)
                                   : juce::Colours::white.withAlpha ((hovered && active ? 0.22f : 0.10f) * alpha));
    g.drawRoundedRectangle (bounds, 6.0f, 1.2f);

    g.setColour ((changed || hovered ? colText : colText.withAlpha (0.85f)).withMultipliedAlpha (alpha));
    g.setFont (font (13.5f, true));
    g.drawFittedText (format ? format (value) : juce::String (value, 2),
                      getLocalBounds().reduced (4, 0), juce::Justification::centred, 1, 0.8f);
}

void PhlyValueBox::mouseEnter (const juce::MouseEvent&) { hovered = true;  repaint(); }
void PhlyValueBox::mouseExit  (const juce::MouseEvent&) { hovered = false; repaint(); }

void PhlyValueBox::mouseDown (const juce::MouseEvent& e)
{
    if (! active)
        return;

    lastDragPosition = e.getPosition();
    dragProportion = range.convertTo0to1 (getValue ? getValue() : defaultValue);

    if (onGestureStart)
        onGestureStart();
}

void PhlyValueBox::mouseDrag (const juce::MouseEvent& e)
{
    if (! active)
        return;

    // Olay bazlı birikim (PhlyKnob gibi): Shift anında devreye girer/çıkar.
    const auto delta = (e.x - lastDragPosition.x) + (lastDragPosition.y - e.y);
    lastDragPosition = e.getPosition();

    if (delta == 0)
        return;

    dragProportion = juce::jlimit (0.0, 1.0, dragProportion
                                                 + (double) delta * (e.mods.isShiftDown() ? 0.1 : 1.0) / pixelsPerRange);
    applyProportion (dragProportion);
}

void PhlyValueBox::mouseUp (const juce::MouseEvent&)
{
    if (active && onGestureEnd)
        onGestureEnd();
}

void PhlyValueBox::mouseDoubleClick (const juce::MouseEvent&)
{
    if (! active)
        return;

    if (onGestureStart) onGestureStart();
    applyProportion (range.convertTo0to1 (defaultValue));
    if (onGestureEnd) onGestureEnd();
}

void PhlyValueBox::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (! active || ! getValue || juce::approximatelyEqual (wheel.deltaY, 0.0f))
        return;

    const auto current = range.convertTo0to1 (getValue());

    if (onGestureStart) onGestureStart();
    applyProportion (current + (wheel.deltaY > 0.0f ? wheelStep : -wheelStep));
    if (onGestureEnd) onGestureEnd();
}
