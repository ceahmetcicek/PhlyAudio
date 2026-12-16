#include "PhlyReductionMeter.h"

#include "PhlyTheme.h"

namespace
{
    constexpr float fallDbPerSecond = 30.0f; // çubuk düşüş hızı
}

//==============================================================================
PhlyReductionMeter::PhlyReductionMeter()
{
    setInterceptsMouseClicks (false, false);
}

void PhlyReductionMeter::update (float reductionDb, float elapsedSeconds)
{
    const auto target = juce::jlimit (0.0f, maxReductionDb, reductionDb);
    const auto next = juce::jmax (target, displayDb - fallDbPerSecond * elapsedSeconds);

    // Görünür bir değişim yoksa yeniden çizme (CPU dostu).
    if (std::abs (next - displayDb) > 0.01f)
    {
        displayDb = next;
        repaint();
    }
}

void PhlyReductionMeter::setDimmed (bool shouldBeDimmed)
{
    if (dimmed != shouldBeDimmed)
    {
        dimmed = shouldBeDimmed;
        repaint();
    }
}

//==============================================================================
void PhlyReductionMeter::paint (juce::Graphics& g)
{
    using namespace phly::ui;

    const auto bounds = getLocalBounds().toFloat();
    const auto alpha = dimmed ? 0.35f : 1.0f;

    // Yerleşim: değer (üst %45) + çubuk + ölçek + etiket (alt).
    const auto labelHeight = 16.0f;
    const auto scaleHeight = 13.0f;
    const auto barHeight   = juce::jlimit (8.0f, 12.0f, bounds.getHeight() * 0.09f);

    auto area = bounds.reduced (6.0f, 2.0f);
    const auto labelArea = area.removeFromBottom (labelHeight);
    const auto scaleArea = area.removeFromBottom (scaleHeight);
    const auto barArea   = area.removeFromBottom (barHeight + 4.0f).withSizeKeepingCentre (area.getWidth(), barHeight);
    const auto valueArea = area;

    // Değer: "−4.2" + "dB" (azaltım yokken "0.0").
    const auto valueText = displayDb >= 0.05f
                               ? juce::String::charToString (static_cast<juce::juce_wchar> (0x2212))
                                     + juce::String (displayDb, 1)
                               : juce::String ("0.0");

    const auto valueHeight = juce::jlimit (14.0f, 30.0f, valueArea.getHeight() * 0.55f);

    g.setColour (colText.withMultipliedAlpha (alpha));
    g.setFont (font (valueHeight, true));
    g.drawText (valueText, valueArea.withTrimmedBottom (valueArea.getHeight() * 0.32f),
                juce::Justification::centredBottom);

    g.setColour (colTextMuted.withMultipliedAlpha (alpha));
    g.setFont (font (11.0f, true));
    g.drawText ("dB", valueArea.withTrimmedTop (valueArea.getHeight() * 0.68f),
                juce::Justification::centredTop);

    // Çubuk: iz + Ember dolgu (0 dB solda).
    g.setColour (colTrack.withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (barArea, barHeight * 0.5f);

    const auto fraction = displayDb / maxReductionDb;

    if (fraction > 0.0f)
    {
        const auto fill = barArea.withWidth (juce::jmax (barHeight, barArea.getWidth() * fraction));

        g.setColour (colAccent.withAlpha (0.25f * alpha));
        g.fillRoundedRectangle (fill.expanded (0.0f, 2.0f), barHeight * 0.5f + 2.0f);

        g.setColour (colAccent.withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (fill, barHeight * 0.5f);
    }

    // Ölçek: 0 / 6 / 12 / 24 dB.
    g.setColour (colTextMuted.withMultipliedAlpha (0.8f * alpha));
    g.setFont (font (10.0f, true));

    for (const float db : { 0.0f, 6.0f, 12.0f, 24.0f })
    {
        const auto x = barArea.getX() + barArea.getWidth() * (db / maxReductionDb);
        const auto justification = db <= 0.0f ? juce::Justification::centredLeft
                                              : (db >= maxReductionDb ? juce::Justification::centredRight
                                                                      : juce::Justification::centred);
        const auto box = db <= 0.0f ? scaleArea.withX (x).withWidth (24.0f)
                                    : (db >= maxReductionDb ? scaleArea.withX (x - 24.0f).withWidth (24.0f)
                                                            : scaleArea.withX (x - 12.0f).withWidth (24.0f));

        g.drawText (juce::String (juce::roundToInt (db)), box, justification);
    }

    // Etiket.
    g.setColour (colTextMuted.withMultipliedAlpha (alpha));
    g.setFont (font (11.5f, true));
    g.drawFittedText ("GAIN REDUCTION", labelArea.toNearestInt(), juce::Justification::centred, 1, 0.8f);
}
