#include "BandStrip.h"

#include <cmath>

#include "PhlyTheme.h"
#include "PluginProcessor.h"

using namespace phly::ui;

//==============================================================================
namespace
{
    constexpr int crossoverGrabRadius = 6;    // crossover tutma payı (px)
    constexpr double fineDragFactor   = 0.1;  // Shift = ince ayar (PhlyKnob ile aynı)
    constexpr int buttonSize          = 26;
    constexpr int buttonGap           = 4;

    /** Kısa frekans metni: "60 Hz", "200 Hz", "2.0 kHz", "12 kHz". */
    juce::String formatHz (float hz)
    {
        if (hz < 1000.0f)
            return juce::String (juce::roundToInt (hz)) + " Hz";

        const auto khz = hz / 1000.0f;
        return (khz < 10.0f ? juce::String (khz, 1) : juce::String (juce::roundToInt (khz))) + " kHz";
    }

    /** Eksen etiketi: "50", "100", "1k", "10k". */
    juce::String axisLabel (float hz)
    {
        return hz < 1000.0f ? juce::String (juce::roundToInt (hz))
                            : juce::String (juce::roundToInt (hz / 1000.0f)) + "k";
    }

    juce::String enDash()
    {
        return juce::String::charToString (static_cast<juce::juce_wchar> (0x2013));
    }

    juce::String middleDot()
    {
        return juce::String::charToString (static_cast<juce::juce_wchar> (0x00b7));
    }
}

//==============================================================================
BandStrip::BandStrip (PhlyNestProcessor& processorToControl)
    : processor (processorToControl)
{
    rebuild();
}

BandStrip::~BandStrip() = default;

//==============================================================================
void BandStrip::rebuild()
{
    controls.clear();

    const int numBands = processor.getNumBands();

    for (int b = 0; b < numBands; ++b)
    {
        auto* band = controls.add (new BandControls());

        band->solo.setTooltip ("Solo this band");
        band->solo.setClickingTogglesState (true);
        band->solo.onClick = [this, b, band]
        {
            processor.setBandSolo (b, band->solo.getToggleState());
            repaint();
        };

        band->mute.setTooltip ("Mute this band");
        band->mute.setClickingTogglesState (true);
        band->mute.onClick = [this, b, band]
        {
            processor.setBandMute (b, band->mute.getToggleState());
            repaint();
        };

        band->remove.setButtonText (juce::String::charToString (static_cast<juce::juce_wchar> (0x00d7))); // ×
        band->remove.setTooltip ("Remove this band (its modules are removed too)");
        band->remove.onClick = [this, b]
        {
            // Düğme kendi olay işleyicisinde silinmemeli: kaldırma ve
            // tazeleme bir sonraki olay turuna ertelenir.
            juce::Component::SafePointer<BandStrip> safe (this);

            juce::MessageManager::callAsync ([safe, b]
            {
                if (safe == nullptr)
                    return;

                safe->processor.removeBand (b);

                if (safe->onBandsEdited)
                    safe->onBandsEdited();
            });
        };

        addAndMakeVisible (band->solo);
        addAndMakeVisible (band->mute);

        if (numBands > 1)
            addAndMakeVisible (band->remove);
    }

    syncButtonStates();
    resized();
    repaint();
}

void BandStrip::updateSpectrum (float elapsedSeconds)
{
    const auto sampleRate = processor.getPreparedSampleRate();
    const bool inputChanged  = inputAnalyzer.update (processor.getInputTap(), sampleRate, elapsedSeconds);
    const bool outputChanged = outputAnalyzer.update (processor.getOutputTap(), sampleRate, elapsedSeconds);

    if (inputChanged || outputChanged)
        repaint();
}

void BandStrip::paintSpectrum (juce::Graphics& g, juce::Rectangle<int> area)
{
    if (inputAnalyzer.isSilent() && outputAnalyzer.isSilent())
        return;

    // Dikey ölçek: taban şeridin altı, 0 dB şeridin %30'u — eğri alt
    // bölgede kalır, üstteki bant yazıları okunur kalır.
    const auto bottom = (float) area.getBottom() - 2.0f;
    const auto top = (float) area.getY() + (float) area.getHeight() * 0.30f;

    auto yForDb = [&] (float db)
    {
        const auto t = juce::jlimit (0.0f, 1.0f, (db - phly::core::SpectrumAnalyzer::floorDb)
                                                     / -phly::core::SpectrumAnalyzer::floorDb);
        return bottom + (top - bottom) * t;
    };

    // Eğri + alt dolgu yolu (aynı noktalar).
    auto makePaths = [&] (const std::vector<float>& levels, juce::Path& curve, juce::Path& fill)
    {
        fill.startNewSubPath (xForHz (phly::core::SpectrumAnalyzer::frequencyForPoint (0)), bottom);

        for (int p = 0; p < phly::core::SpectrumAnalyzer::numPoints; ++p)
        {
            const juce::Point<float> point (xForHz (phly::core::SpectrumAnalyzer::frequencyForPoint (p)),
                                            yForDb (levels[(size_t) p]));

            if (p == 0)
                curve.startNewSubPath (point);
            else
                curve.lineTo (point);

            fill.lineTo (point);
        }

        fill.lineTo ((float) getWidth(), bottom);
        fill.closeSubPath();
    };

    // Çıkış: Ember dolgu + çizgi (işlenmiş ses — asıl bilgi).
    {
        juce::Path curve, fill;
        makePaths (outputAnalyzer.getLevelsDb(), curve, fill);

        g.setGradientFill (juce::ColourGradient (colAccent.withAlpha (0.16f), 0.0f, top,
                                                 colAccent.withAlpha (0.02f), 0.0f, bottom, false));
        g.fillPath (fill);

        g.setColour (colAccent.withAlpha (0.50f));
        g.strokePath (curve, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved));
    }

    // Giriş: soluk beyaz çizgi (referans). İşleme yoksa çıkışla çakışır.
    {
        juce::Path curve, fill;
        makePaths (inputAnalyzer.getLevelsDb(), curve, fill);

        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.strokePath (curve, juce::PathStrokeType (1.0f, juce::PathStrokeType::curved));
    }
}

void BandStrip::paintSpectrumLegend (juce::Graphics& g)
{
    if (inputAnalyzer.isSilent() && outputAnalyzer.isSilent())
        return;

    // Eksen satırının sol ucu (ilk etiket "50"den önce boş): "— IN  — OUT".
    auto legend = juce::Rectangle<int> (4, regionArea().getBottom() + 4, 96, 16);

    g.setFont (font (10.5f, true));

    auto drawEntry = [&] (const juce::String& text, juce::Colour colour)
    {
        auto entry = legend.removeFromLeft (48);
        const auto lineY = (float) entry.getCentreY();

        g.setColour (colour);
        g.fillRect ((float) entry.getX(), lineY - 0.75f, 12.0f, 1.5f);
        g.drawText (text, entry.withTrimmedLeft (16), juce::Justification::centredLeft);
    };

    drawEntry ("IN", juce::Colours::white.withAlpha (0.45f));
    drawEntry ("OUT", colAccent.withAlpha (0.85f));
}

void BandStrip::syncButtonStates()
{
    for (int b = 0; b < controls.size(); ++b)
    {
        controls[b]->solo.setToggleState (processor.isBandSoloed (b), juce::dontSendNotification);
        controls[b]->mute.setToggleState (processor.isBandMuted (b), juce::dontSendNotification);
    }
}

//==============================================================================
juce::Rectangle<int> BandStrip::regionArea() const
{
    return getLocalBounds().withTrimmedBottom (axisHeight);
}

float BandStrip::xForHz (float hz) const
{
    const auto low  = std::log (PhlyNestProcessor::spectrumLowHz);
    const auto high = std::log (PhlyNestProcessor::spectrumHighHz);
    const auto t = (std::log (juce::jmax (1.0f, hz)) - low) / (high - low);

    return t * (float) getWidth();
}

float BandStrip::hzForX (float x) const
{
    const auto low  = std::log (PhlyNestProcessor::spectrumLowHz);
    const auto high = std::log (PhlyNestProcessor::spectrumHighHz);
    const auto t = juce::jlimit (0.0f, 1.0f, x / (float) juce::jmax (1, getWidth()));

    return std::exp (low + t * (high - low));
}

juce::Rectangle<int> BandStrip::bandBounds (int band) const
{
    const auto area = regionArea();
    const int x0 = band <= 0 ? 0 : juce::roundToInt (xForHz (processor.getBandLowHz (band)));
    const int x1 = band >= processor.getNumBands() - 1 ? getWidth()
                                                        : juce::roundToInt (xForHz (processor.getBandHighHz (band)));

    return { x0, area.getY(), juce::jmax (0, x1 - x0), area.getHeight() };
}

int BandStrip::bandAtX (float x) const
{
    const int numBands = processor.getNumBands();

    for (int b = 0; b < numBands - 1; ++b)
        if (x < xForHz (processor.getBandHighHz (b)))
            return b;

    return juce::jmax (0, numBands - 1);
}

int BandStrip::crossoverNearX (float x) const
{
    for (int b = 0; b < processor.getNumBands() - 1; ++b)
        if (std::abs (x - xForHz (processor.getBandHighHz (b))) <= (float) crossoverGrabRadius)
            return b;

    return -1;
}

//==============================================================================
void BandStrip::resized()
{
    for (int b = 0; b < controls.size(); ++b)
    {
        const auto bounds = bandBounds (b).reduced (8, 8);

        auto row = bounds.withTrimmedTop (bounds.getHeight() - buttonSize);
        controls[b]->solo.setBounds (row.removeFromLeft (buttonSize + 4));
        row.removeFromLeft (buttonGap);
        controls[b]->mute.setBounds (row.removeFromLeft (buttonSize + 4));

        controls[b]->remove.setBounds (bounds.getRight() - 22, bounds.getY() - 2, 22, 22);
    }
}

//==============================================================================
void BandStrip::paint (juce::Graphics& g)
{
    const auto area = regionArea();
    const int numBands = processor.getNumBands();
    const int selected = processor.getSelectedBand();

    bool anySolo = false;

    for (int b = 0; b < numBands; ++b)
        anySolo = anySolo || processor.isBandSoloed (b);

    // Zemin + çerçeve.
    g.setColour (colControlFill.withAlpha (0.55f));
    g.fillRoundedRectangle (area.toFloat(), 8.0f);

    // Izgara: oktav referansları (soluk dikey çizgiler) + alt eksen etiketleri.
    // Etkin crossover'ın frekans balonu eksen satırındadır: altında kalan
    // etiket çizilmez.
    const int activeCrossover = draggingCrossover >= 0 ? draggingCrossover : hoveredCrossover;
    const auto activeX = activeCrossover >= 0 && activeCrossover < numBands - 1
                             ? xForHz (processor.getBandHighHz (activeCrossover)) : -1000.0f;

    g.setFont (font (11.5f, true));

    for (const float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const auto x = xForHz (hz);

        g.setColour (juce::Colours::white.withAlpha (0.035f));
        g.fillRect (x - 0.5f, (float) area.getY() + 4.0f, 1.0f, (float) area.getHeight() - 8.0f);

        if (std::abs (x - activeX) < 52.0f)
            continue;

        g.setColour (colTextMuted.withAlpha (0.7f));
        g.drawText (axisLabel (hz), juce::roundToInt (x) - 24, area.getBottom() + 4, 48, 16,
                    juce::Justification::centred);
    }

    // Canlı giriş spektrumu: bant vurgularının ve yazıların altında.
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (area);
        paintSpectrum (g, area);
    }

    paintSpectrumLegend (g);

    // Bant bölgeleri.
    for (int b = 0; b < numBands; ++b)
    {
        const auto bounds = bandBounds (b);
        const auto boundsF = bounds.toFloat().reduced (1.5f, 0.0f);
        const bool isSelected = b == selected;
        const bool muted = processor.isBandMuted (b);

        // Solo başka bir banddaysa bu bant duyulmaz: soluk okunur.
        const bool silent = muted || (anySolo && numBands > 1 && ! processor.isBandSoloed (b));

        if (isSelected)
        {
            g.setColour (colAccent.withAlpha (0.10f));
            g.fillRoundedRectangle (boundsF, 7.0f);
            g.setColour (colAccent.withAlpha (0.85f));
            g.drawRoundedRectangle (boundsF.reduced (0.5f), 7.0f, 1.4f);
        }

        if (b == dropTargetBand)
        {
            g.setColour (colAccent.withAlpha (0.18f));
            g.fillRoundedRectangle (boundsF, 7.0f);
        }

        const auto textArea = bounds.reduced (10, 8);
        const auto titleColour = silent ? colTextMuted.withAlpha (0.45f)
                                       : (isSelected ? colText : colText.withAlpha (0.85f));

        // Başlık: "BAND 2" (× düğmesine yer bırakılır).
        g.setColour (titleColour);
        g.setFont (font (14.0f, true));
        g.drawFittedText ("BAND " + juce::String (b + 1),
                          textArea.withHeight (18).withTrimmedRight (numBands > 1 ? 22 : 0),
                          juce::Justification::centredLeft, 1, 0.8f);

        // Frekans aralığı: "200 Hz – 2.0 kHz".
        g.setColour (silent ? colTextMuted.withAlpha (0.4f) : colTextMuted.withAlpha (0.95f));
        g.setFont (font (12.0f, true));
        g.drawFittedText (formatHz (processor.getBandLowHz (b)) + " " + enDash() + " "
                              + formatHz (processor.getBandHighHz (b)),
                          textArea.withY (textArea.getY() + 20).withHeight (16),
                          juce::Justification::centredLeft, 1, 0.75f);

        // Modül özeti: "GAIN · FILTER" ya da "No modules" / "MUTED".
        juce::StringArray names;

        for (int s = 0; s < processor.getNumSlots (b); ++s)
            if (const auto* type = phly::core::findModuleType (processor.getSlotTypeId (b, s)))
                names.add (type->displayName);

        // Kalabalık bantta ilk üç modül + kalan sayı: "GAIN · WIDTH · FILTER +9".
        constexpr int maxNamesShown = 3;
        const int hiddenCount = names.size() - maxNamesShown;

        if (hiddenCount > 0)
            names.removeRange (maxNamesShown, hiddenCount);

        auto list = names.joinIntoString (" " + middleDot() + " ");

        if (hiddenCount > 0)
            list << " +" << hiddenCount;

        const auto summary = muted ? juce::String ("MUTED")
                                   : (names.isEmpty() ? juce::String ("No modules") : list);

        g.setColour (muted ? colAccent.withAlpha (0.7f)
                           : (names.isEmpty() || silent ? colTextMuted.withAlpha (0.6f) : colText.withAlpha (0.8f)));
        g.setFont (font (12.0f, ! names.isEmpty() || muted));
        g.drawFittedText (summary, textArea.withY (textArea.getY() + 40).withHeight (32),
                          juce::Justification::topLeft, 2, 0.8f);

        // Çıkış kazancı (0 dB değilse; S/M'nin sağında yer varsa).
        const auto gainDb = std::round (processor.getBandGainDb (b) * 10.0f) / 10.0f;

        if (std::abs (gainDb) >= 0.05f && b < controls.size())
        {
            const auto row = controls[b]->mute.getBounds();
            const auto gainArea = juce::Rectangle<int> (row.getRight() + 8, row.getY(),
                                                        bounds.getRight() - 10 - (row.getRight() + 8),
                                                        row.getHeight());

            if (gainArea.getWidth() >= 46)
            {
                g.setColour (silent ? colAccent.withAlpha (0.4f) : colAccent);
                g.setFont (font (12.0f, true));
                g.drawText ((gainDb > 0.0f ? "+" : juce::String::charToString (static_cast<juce::juce_wchar> (0x2212)))
                                + juce::String (std::abs (gainDb), 1) + " dB",
                            gainArea, juce::Justification::centredLeft);
            }
        }
    }

    // Crossover'lar: ince çizgi; üzerine gelince / sürüklerken Ember +
    // frekans balonu.
    for (int b = 0; b < numBands - 1; ++b)
    {
        const auto x = xForHz (processor.getBandHighHz (b));
        const bool active = b == hoveredCrossover || b == draggingCrossover;

        g.setColour (active ? colAccent : juce::Colours::white.withAlpha (0.22f));
        g.fillRect (x - (active ? 1.0f : 0.5f), (float) area.getY() + 6.0f,
                    active ? 2.0f : 1.0f, (float) area.getHeight() - 12.0f);

        // Tutamaç: dikey ortada küçük hap.
        const juce::Rectangle<float> grip (x - 3.0f, (float) area.getCentreY() - 12.0f, 6.0f, 24.0f);
        g.setColour (active ? colAccent : juce::Colours::white.withAlpha (0.30f));
        g.fillRoundedRectangle (grip, 3.0f);

        if (active)
        {
            // Frekans balonu eksen satırında: bant yazılarının üstüne binmez,
            // eksen üzerinde bir okuma gibi durur.
            const auto label = formatHz (processor.getBandHighHz (b));
            const auto pill = juce::Rectangle<float> (74.0f, 20.0f)
                                  .withCentre ({ juce::jlimit (40.0f, (float) getWidth() - 40.0f, x),
                                                 (float) area.getBottom() + (float) axisHeight * 0.5f + 1.0f });

            g.setColour (colBackgroundTop);
            g.fillRoundedRectangle (pill, 6.0f);
            g.setColour (colAccent);
            g.drawRoundedRectangle (pill, 6.0f, 1.2f);
            g.setFont (font (12.5f, true));
            g.drawText (label, pill, juce::Justification::centred);
        }
    }
}

//==============================================================================
void BandStrip::mouseMove (const juce::MouseEvent& e)
{
    const int near = e.y < regionArea().getBottom() ? crossoverNearX ((float) e.x) : -1;

    if (near != hoveredCrossover)
    {
        hoveredCrossover = near;
        repaint();
    }

    setMouseCursor (near >= 0 ? juce::MouseCursor::LeftRightResizeCursor
                              : juce::MouseCursor::PointingHandCursor);
}

void BandStrip::mouseExit (const juce::MouseEvent&)
{
    if (hoveredCrossover != -1 && draggingCrossover < 0)
    {
        hoveredCrossover = -1;
        repaint();
    }
}

void BandStrip::mouseDown (const juce::MouseEvent& e)
{
    draggingCrossover = e.y < regionArea().getBottom() ? crossoverNearX ((float) e.x) : -1;
    dragLastX = (float) e.x;

    if (draggingCrossover < 0 && onBandSelected)
        onBandSelected (bandAtX ((float) e.x));
}

void BandStrip::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingCrossover < 0)
        return;

    // Olay bazlı birikim (PhlyKnob gibi): Shift anında devreye girer/çıkar.
    const auto fine = e.mods.isShiftDown() ? fineDragFactor : 1.0;
    const auto currentX = xForHz (processor.getBandHighHz (draggingCrossover));
    const auto targetX = currentX + (float) (((double) e.x - (double) dragLastX) * fine);
    dragLastX = (float) e.x;

    processor.setCrossoverHz (draggingCrossover, hzForX (targetX));

    resized(); // düğmeler bant sınırlarını izler
    repaint();
}

void BandStrip::mouseUp (const juce::MouseEvent& e)
{
    draggingCrossover = -1;
    hoveredCrossover = crossoverNearX ((float) e.x);
    repaint();
}

//==============================================================================
bool BandStrip::isInterestedInDragSource (const SourceDetails& details)
{
    const auto description = details.description.toString();
    return description.startsWith ("move:") || description.startsWith ("new:");
}

void BandStrip::itemDragEnter (const SourceDetails& details)
{
    itemDragMove (details);
}

void BandStrip::itemDragMove (const SourceDetails& details)
{
    const int band = bandAtX ((float) details.localPosition.x);

    if (band != dropTargetBand)
    {
        dropTargetBand = band;
        repaint();
    }
}

void BandStrip::itemDragExit (const SourceDetails&)
{
    dropTargetBand = -1;
    repaint();
}

void BandStrip::itemDropped (const SourceDetails& details)
{
    const int band = bandAtX ((float) details.localPosition.x);

    dropTargetBand = -1;
    repaint();

    if (onItemDropped)
        onItemDropped (details.description.toString(), band);
}
