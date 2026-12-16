#include "Eq8Panel.h"

#include <cmath>
#include <limits>

#include "Eq8Module.h"
#include "PhlyEqDsp.h"
#include "PhlyTheme.h"

namespace phly::ui
{
namespace
{
    using Eq8 = phly::core::Eq8Module;

    constexpr float lowHz  = 20.0f;
    constexpr float highHz = 20000.0f;
    constexpr int curvePoints = 240;
    constexpr float nodeRadius = 8.0f;
    constexpr float hitRadius = 12.0f;

    int idx (int band, Eq8::BandParam which) { return Eq8::paramIndex (band, which); }

    juce::String frequencyText (float hz)
    {
        if (hz < 999.5f)
            return juce::String (juce::roundToInt (hz)) + " Hz";

        return (hz < 9995.0f ? juce::String (hz / 1000.0f, 2) : juce::String (hz / 1000.0f, 1)) + " kHz";
    }

    juce::String signedDbText (float db)
    {
        const auto rounded = std::round (db * 10.0f) / 10.0f + 0.0f;
        return (rounded >= 0.0f ? "+" : "") + juce::String (rounded, 1) + " dB";
    }

    const juce::StringArray& typeNames()
    {
        static const juce::StringArray names = Eq8::getStaticType().params[1].choices;
        return names;
    }
}

//==============================================================================
// Eq8Display
//==============================================================================
Eq8Display::Eq8Display (PhlyParamAccess& access)
    : params (access)
{
}

double Eq8Display::sampleRate() const
{
    const auto rate = getSampleRate ? getSampleRate() : 0.0;
    return rate > 0.0 ? rate : 48000.0;
}

juce::Rectangle<float> Eq8Display::plotArea() const
{
    return getLocalBounds().toFloat().reduced (6.0f, 8.0f);
}

float Eq8Display::xForHz (float hz) const
{
    const auto area = plotArea();
    const auto t = std::log (juce::jlimit (lowHz, highHz, hz) / lowHz) / std::log (highHz / lowHz);
    return area.getX() + t * area.getWidth();
}

float Eq8Display::hzForX (float x) const
{
    const auto area = plotArea();
    const auto t = juce::jlimit (0.0f, 1.0f, (x - area.getX()) / juce::jmax (1.0f, area.getWidth()));
    return lowHz * std::pow (highHz / lowHz, t);
}

float Eq8Display::yForDb (float db) const
{
    const auto area = plotArea();
    const auto t = (displayRangeDb - db) / (2.0f * displayRangeDb);
    return area.getY() + t * area.getHeight();
}

float Eq8Display::dbForY (float y) const
{
    const auto area = plotArea();
    const auto t = (y - area.getY()) / juce::jmax (1.0f, area.getHeight());
    return displayRangeDb - t * 2.0f * displayRangeDb;
}

juce::Point<float> Eq8Display::nodePosition (int band) const
{
    const auto type = juce::roundToInt (params.get (idx (band, Eq8::bandType)));
    const auto gain = Eq8::typeUsesGain (type) ? params.get (idx (band, Eq8::bandGain)) : 0.0f;

    return { xForHz (params.get (idx (band, Eq8::bandFreq))),
             yForDb (juce::jlimit (-displayRangeDb, displayRangeDb, gain)) };
}

int Eq8Display::bandAt (juce::Point<float> position) const
{
    // En yakın nokta (seçili bant eşitlikte öne geçer).
    int best = -1;
    float bestDistance = hitRadius;
    const int selected = getSelectedBand ? getSelectedBand() : -1;

    for (int b = 0; b < Eq8::numBands; ++b)
    {
        const auto distance = nodePosition (b).getDistanceFrom (position) - (b == selected ? 2.0f : 0.0f);

        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = b;
        }
    }

    return best;
}

//==============================================================================
void Eq8Display::paint (juce::Graphics& g)
{
    const auto area = plotArea();
    const auto rate = sampleRate();
    const int selected = getSelectedBand ? getSelectedBand() : -1;

    // Zemin.
    g.setColour (colControlFill.withAlpha (0.55f));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);

    // Izgara: frekans (oktav referansları) + dB.
    g.setFont (font (10.5f, true));

    for (const float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const auto x = xForHz (hz);
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.fillRect (x - 0.5f, area.getY(), 1.0f, area.getHeight());

        g.setColour (colTextMuted.withAlpha (0.55f));
        g.drawText (hz < 1000.0f ? juce::String (juce::roundToInt (hz)) : juce::String (juce::roundToInt (hz / 1000.0f)) + "k",
                    juce::Rectangle<float> (x - 20.0f, area.getBottom() - 14.0f, 40.0f, 13.0f),
                    juce::Justification::centred);
    }

    for (const float db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
    {
        const auto y = yForDb (db);
        g.setColour (juce::Colours::white.withAlpha (db == 0.0f ? 0.10f : 0.04f));
        g.fillRect (area.getX(), y - 0.5f, area.getWidth(), 1.0f);

        if (db != 0.0f)
        {
            g.setColour (colTextMuted.withAlpha (0.5f));
            g.drawText ((db > 0.0f ? "+" : "") + juce::String (juce::roundToInt (db)),
                        juce::Rectangle<float> (area.getRight() - 26.0f, y - 7.0f, 24.0f, 13.0f),
                        juce::Justification::centredRight);
        }
    }

    // Canlı spektrum (varsa): eğrinin ve noktaların altında.
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (area.toNearestInt());
        paintSpectrum (g, area);
    }

    // Bant katsayıları (parametrelerden; sesle aynı formül).
    std::array<phly::eq_dsp::Cascade, Eq8::numBands> coefficients;
    std::array<bool, Eq8::numBands> enabled {};

    for (int b = 0; b < Eq8::numBands; ++b)
    {
        enabled[(size_t) b] = params.get (idx (b, Eq8::bandOn)) > 0.5f;
        coefficients[(size_t) b] = phly::eq_dsp::makeCascade (
            Eq8::shapeFor (juce::roundToInt (params.get (idx (b, Eq8::bandType)))),
            params.get (idx (b, Eq8::bandFreq)), params.get (idx (b, Eq8::bandGain)),
            params.get (idx (b, Eq8::bandQ)), rate,
            juce::roundToInt (params.get (Eq8::slopeParamIndex (b))));
    }

    const auto outputDb = params.get (Eq8::outputParam);
    const auto zeroY = yForDb (0.0f);

    juce::Path total, selectedFill;
    const bool showSelected = selected >= 0 && enabled[(size_t) selected];

    for (int p = 0; p < curvePoints; ++p)
    {
        const auto hz = lowHz * std::pow (highHz / lowHz, (float) p / (float) (curvePoints - 1));
        const auto x = xForHz (hz);

        double magnitude = 1.0;

        for (int b = 0; b < Eq8::numBands; ++b)
            if (enabled[(size_t) b])
                magnitude *= phly::eq_dsp::magnitudeAt (coefficients[(size_t) b], hz, rate);

        const auto db = (float) juce::Decibels::gainToDecibels (magnitude, -60.0) + outputDb;
        const auto y = juce::jlimit (area.getY() - 4.0f, area.getBottom() + 4.0f, yForDb (db));

        if (p == 0) total.startNewSubPath (x, y); else total.lineTo (x, y);

        if (showSelected)
        {
            const auto own = (float) juce::Decibels::gainToDecibels (
                phly::eq_dsp::magnitudeAt (coefficients[(size_t) selected], hz, rate), -60.0);
            const auto ownY = juce::jlimit (area.getY(), area.getBottom(), yForDb (own));

            if (p == 0) selectedFill.startNewSubPath (x, zeroY);
            selectedFill.lineTo (x, ownY);
        }
    }

    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (area.toNearestInt());

        if (showSelected)
        {
            selectedFill.lineTo (area.getRight(), zeroY);
            selectedFill.closeSubPath();
            g.setColour (colAccent.withAlpha (0.12f));
            g.fillPath (selectedFill);
        }

        // Toplam eğri: parıltı + ana çizgi.
        g.setColour (colAccent.withAlpha (0.18f));
        g.strokePath (total, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (colAccentBright);
        g.strokePath (total, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Noktalar: önce seçili olmayanlar, en son seçili (üstte kalsın).
    auto drawNode = [&] (int b)
    {
        const auto centre = nodePosition (b);
        const auto circle = juce::Rectangle<float> (nodeRadius * 2.0f, nodeRadius * 2.0f).withCentre (centre);
        const bool on = enabled[(size_t) b];
        const bool isSelected = b == selected;
        const bool hot = b == hoveredBand || b == draggingBand;

        if (on)
        {
            g.setColour (hot ? colAccentBright : colAccent);
            g.fillEllipse (circle);
        }
        else
        {
            g.setColour (colBackgroundTop.withAlpha (0.85f));
            g.fillEllipse (circle);
            g.setColour (colTextMuted.withAlpha (hot ? 0.9f : 0.55f));
            g.drawEllipse (circle, 1.3f);
        }

        if (isSelected)
        {
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.drawEllipse (circle.expanded (2.5f), 1.5f);
        }

        g.setColour (on ? colBackgroundBottom : colText.withAlpha (0.75f));
        g.setFont (font (10.5f, true));
        g.drawText (juce::String (b + 1), circle, juce::Justification::centred);

        // Stereo dışı mod rozeti: "M" / "S" / "L" / "R" (noktanın sağ üstünde).
        const int stereoMode = juce::roundToInt (params.get (Eq8::stereoParamIndex (b)));

        if (stereoMode != Eq8::stereo)
        {
            static const char* badges[] { "", "M", "S", "L", "R" };
            const auto badge = juce::Rectangle<float> (13.0f, 13.0f).withCentre (centre.translated (nodeRadius + 3.0f, -nodeRadius - 2.0f));

            g.setColour (colBackgroundTop);
            g.fillEllipse (badge);
            g.setColour (on ? colAccent : colTextMuted);
            g.drawEllipse (badge, 1.0f);
            g.setFont (font (9.0f, true));
            g.drawText (badges[juce::jlimit (0, 4, stereoMode)], badge, juce::Justification::centred);
        }
    };

    for (int b = 0; b < Eq8::numBands; ++b)
        if (b != selected)
            drawNode (b);

    if (selected >= 0)
        drawNode (selected);
}

//==============================================================================
void Eq8Display::paintSpectrum (juce::Graphics& g, juce::Rectangle<float> area)
{
    using Analyzer = phly::core::SpectrumAnalyzer;

    const bool hasInput = inputSpectrum != nullptr && ! inputSpectrum->isSilent();
    const bool hasOutput = outputSpectrum != nullptr && ! outputSpectrum->isSilent();

    if (! hasInput && ! hasOutput)
        return;

    // Spektrum ölçeği eğriden bağımsız: taban alt kenar, 0 dB üst %15'te.
    const auto bottom = area.getBottom();
    const auto top = area.getY() + area.getHeight() * 0.15f;

    auto makePath = [&] (const Analyzer& analyzer, bool closed)
    {
        juce::Path path;
        const auto& levels = analyzer.getLevelsDb();

        for (int p = 0; p < Analyzer::numPoints; ++p)
        {
            const auto t = juce::jlimit (0.0f, 1.0f, (levels[(size_t) p] - Analyzer::floorDb) / -Analyzer::floorDb);
            const juce::Point<float> point (xForHz (Analyzer::frequencyForPoint (p)), bottom + (top - bottom) * t);

            if (p == 0)
            {
                if (closed) { path.startNewSubPath (point.x, bottom); path.lineTo (point); }
                else          path.startNewSubPath (point);
            }
            else
            {
                path.lineTo (point);
            }
        }

        if (closed)
        {
            path.lineTo (area.getRight(), bottom);
            path.closeSubPath();
        }

        return path;
    };

    if (hasOutput)
    {
        g.setGradientFill (juce::ColourGradient (colAccent.withAlpha (0.14f), 0.0f, top,
                                                 colAccent.withAlpha (0.02f), 0.0f, bottom, false));
        g.fillPath (makePath (*outputSpectrum, true));
    }

    if (hasInput)
    {
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.strokePath (makePath (*inputSpectrum, false), juce::PathStrokeType (1.0f));
    }
}

//==============================================================================
void Eq8Display::mouseMove (const juce::MouseEvent& e)
{
    const auto band = bandAt (e.position);

    if (band != hoveredBand)
    {
        hoveredBand = band;
        setMouseCursor (band >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void Eq8Display::mouseExit (const juce::MouseEvent&)
{
    if (hoveredBand != -1 && draggingBand < 0)
    {
        hoveredBand = -1;
        repaint();
    }
}

void Eq8Display::mouseDown (const juce::MouseEvent& e)
{
    const auto band = bandAt (e.position);

    if (band < 0)
        return;

    if (onBandSelected)
        onBandSelected (band);

    if (e.mods.isPopupMenu())
    {
        showBandMenu (band);
        return;
    }

    draggingBand = band;
    dragMoved = false;
    dragNode = nodePosition (band);
    lastMouse = e.position;
    params.beginGesture();
}

void Eq8Display::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingBand < 0)
        return;

    // Olay bazlı birikim: Shift = ince (×0.1), anında devreye girer/çıkar.
    const auto fine = e.mods.isShiftDown() ? 0.1f : 1.0f;
    dragNode += (e.position - lastMouse) * fine;
    lastMouse = e.position;

    if (! dragMoved)
    {
        dragMoved = true;

        // Kapalı bant sürüklenince açılır (Pro-Q gibi).
        if (params.get (idx (draggingBand, Eq8::bandOn)) < 0.5f)
            params.set (idx (draggingBand, Eq8::bandOn), 1.0f);
    }

    params.set (idx (draggingBand, Eq8::bandFreq), hzForX (dragNode.x));

    if (Eq8::typeUsesGain (juce::roundToInt (params.get (idx (draggingBand, Eq8::bandType)))))
        params.set (idx (draggingBand, Eq8::bandGain),
                    juce::jlimit (-displayRangeDb, displayRangeDb, std::round (dbForY (dragNode.y) * 10.0f) / 10.0f));

    repaint();
}

void Eq8Display::mouseUp (const juce::MouseEvent&)
{
    if (draggingBand >= 0)
        params.endGesture();

    draggingBand = -1;
    repaint();
}

void Eq8Display::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto band = bandAt (e.position);

    params.beginGesture();

    if (band >= 0)
    {
        // Nokta: aç / kapa.
        params.set (idx (band, Eq8::bandOn), params.get (idx (band, Eq8::bandOn)) > 0.5f ? 0.0f : 1.0f);
    }
    else
    {
        // Boş alan: ilk kapalı bandı buraya çan olarak ekle.
        for (int b = 0; b < Eq8::numBands; ++b)
        {
            if (params.get (idx (b, Eq8::bandOn)) < 0.5f)
            {
                params.set (idx (b, Eq8::bandType), (float) Eq8::bell);
                params.set (idx (b, Eq8::bandFreq), hzForX (e.position.x));
                params.set (idx (b, Eq8::bandGain),
                            juce::jlimit (-displayRangeDb, displayRangeDb, std::round (dbForY (e.position.y) * 10.0f) / 10.0f));
                params.set (idx (b, Eq8::bandOn), 1.0f);

                if (onBandSelected)
                    onBandSelected (b);

                break;
            }
        }
    }

    params.endGesture();
    repaint();
}

void Eq8Display::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (juce::approximatelyEqual (wheel.deltaY, 0.0f))
        return;

    auto band = bandAt (e.position);

    if (band < 0)
        band = getSelectedBand ? getSelectedBand() : -1;

    if (band < 0)
        return;

    const auto q = params.get (idx (band, Eq8::bandQ));

    params.beginGesture();
    params.set (idx (band, Eq8::bandQ), juce::jlimit (0.1f, 18.0f, q * (wheel.deltaY > 0.0f ? 1.12f : 1.0f / 1.12f)));
    params.endGesture();
    repaint();
}

void Eq8Display::showBandMenu (int band)
{
    juce::PopupMenu menu;
    const int currentType = juce::roundToInt (params.get (idx (band, Eq8::bandType)));
    const bool on = params.get (idx (band, Eq8::bandOn)) > 0.5f;

    for (int t = 0; t < typeNames().size(); ++t)
        menu.addItem (t + 1, typeNames()[t], true, t == currentType);

    menu.addSeparator();
    menu.addItem (100, on ? "Disable band" : "Enable band");

    juce::Component::SafePointer<Eq8Display> safe (this);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this)
                                                  .withMousePosition(),
                        [safe, band] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;

                            auto& p = safe->params;
                            p.beginGesture();

                            if (result == 100)
                                p.set (idx (band, Eq8::bandOn), p.get (idx (band, Eq8::bandOn)) > 0.5f ? 0.0f : 1.0f);
                            else
                                p.set (idx (band, Eq8::bandType), (float) (result - 1));

                            p.endGesture();
                            safe->repaint();
                        });
}

//==============================================================================
// Eq8Panel
//==============================================================================
Eq8Panel::Eq8Panel (std::unique_ptr<PhlyParamAccess> accessToUse)
    : access (std::move (accessToUse)),
      display (*access)
{
    display.getSampleRate = [this] { return getSampleRate ? getSampleRate() : 0.0; };
    display.getSelectedBand = [this] { return selectedBand; };
    display.onBandSelected = [this] (int band) { setSelectedBand (band); };
    addAndMakeVisible (display);

    // Bant seçici: 1 … 8 (açık bant Ember, seçili bant çerçeveli).
    for (int b = 0; b < Eq8::numBands; ++b)
    {
        auto* button = bandButtons.add (new juce::TextButton (juce::String (b + 1)));
        button->setTooltip ("Select band " + juce::String (b + 1) + " (double-click a node to switch it on/off)");
        button->onClick = [this, b] { setSelectedBand (b); };
        addAndMakeVisible (button);
    }

    typeButton.setTooltip ("Filter type of the selected band");
    typeButton.onClick = [this] { showTypeMenu(); };
    addAndMakeVisible (typeButton);

    slopeButton.setTooltip ("Cut slope: 12 / 24 / 48 dB per octave (cut filters only) - click to switch");
    slopeButton.onClick = [this]
    {
        const auto index = Eq8::slopeParamIndex (selectedBand);
        const int next = (juce::roundToInt (access->get (index)) + 1) % Eq8::numSlopes;

        access->beginGesture();
        access->set (index, (float) next);
        access->endGesture();
        syncControls();
        display.repaint();
    };
    addAndMakeVisible (slopeButton);

    stereoButton.setTooltip ("Stereo placement of the selected band: Stereo / Mid / Side / Left / Right - click to switch");
    stereoButton.onClick = [this]
    {
        const auto index = Eq8::stereoParamIndex (selectedBand);
        const int next = (juce::roundToInt (access->get (index)) + 1) % Eq8::numStereoModes;

        access->beginGesture();
        access->set (index, (float) next);
        access->endGesture();
        syncControls();
        display.repaint();
    };
    addAndMakeVisible (stereoButton);

    onButton.setTooltip ("Switch the selected band on/off (click-free)");
    onButton.onClick = [this]
    {
        access->beginGesture();
        access->set (idx (selectedBand, Eq8::bandOn), access->get (idx (selectedBand, Eq8::bandOn)) > 0.5f ? 0.0f : 1.0f);
        access->endGesture();
        syncControls();
    };
    addAndMakeVisible (onButton);

    // Değer kutuları: seçili bandın frekans / kazanç / Q'su + çıkış.
    const auto& descriptors = Eq8::getStaticType().params;

    auto setupBox = [this, &descriptors] (PhlyValueBox& box, std::function<int()> index, bool highlight,
                                          std::function<juce::String (float)> format, const juce::String& tooltip)
    {
        box.highlightWhenChanged = highlight;
        box.format = std::move (format);
        box.getValue = [this, index] { return access->get (index()); };
        box.setValue = [this, index] (float v) { access->set (index(), v); display.repaint(); };
        box.onGestureStart = [this] { access->beginGesture(); };
        box.onGestureEnd = [this] { access->endGesture(); };
        box.range = descriptors[(size_t) index()].range;
        box.defaultValue = descriptors[(size_t) index()].defaultValue;
        box.setTooltip (tooltip);
        addAndMakeVisible (box);
    };

    setupBox (freqBox, [this] { return idx (selectedBand, Eq8::bandFreq); }, false, frequencyText,
              "Frequency - drag (Shift = fine), wheel, double-click = default");
    setupBox (gainBox, [this] { return idx (selectedBand, Eq8::bandGain); }, true, signedDbText,
              "Gain - drag (Shift = fine), wheel, double-click = 0 dB");
    setupBox (qBox, [this] { return idx (selectedBand, Eq8::bandQ); }, false,
              [] (float q) { return "Q " + juce::String (q, 2); },
              "Q (bandwidth) - drag, wheel over a node, double-click = 0.71");
    setupBox (outputBox, [] { return (int) Eq8::outputParam; }, true, signedDbText,
              "Output level - drag (Shift = fine), double-click = 0 dB");

    syncControls();
    startTimerHz (30);
}

Eq8Panel::~Eq8Panel()
{
    stopTimer();
}

void Eq8Panel::setSpectrumSources (phly::core::SpectrumTap* input, phly::core::SpectrumTap* output)
{
    inputTap = input;
    outputTap = output;
    display.inputSpectrum = input != nullptr ? &inputAnalyzer : nullptr;
    display.outputSpectrum = output != nullptr ? &outputAnalyzer : nullptr;
}

void Eq8Panel::setSelectedBand (int band)
{
    band = juce::jlimit (0, Eq8::numBands - 1, band);

    if (band == selectedBand)
        return;

    selectedBand = band;

    if (onSelectionChanged)
        onSelectionChanged (band);

    // Değer kutularının aralıkları bant başına aynıdır; yalnızca varsayılanlar
    // (frekans) banda göre değişir.
    freqBox.defaultValue = Eq8::getStaticType().params[(size_t) idx (band, Eq8::bandFreq)].defaultValue;

    syncControls();
    display.repaint();
}

void Eq8Panel::showTypeMenu()
{
    juce::PopupMenu menu;
    const int current = juce::roundToInt (access->get (idx (selectedBand, Eq8::bandType)));

    for (int t = 0; t < typeNames().size(); ++t)
        menu.addItem (t + 1, typeNames()[t], true, t == current);

    juce::Component::SafePointer<Eq8Panel> safe (this);
    const int band = selectedBand;

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&typeButton),
                        [safe, band] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;

                            safe->access->beginGesture();
                            safe->access->set (idx (band, Eq8::bandType), (float) (result - 1));
                            safe->access->endGesture();
                            safe->syncControls();
                            safe->display.repaint();
                        });
}

void Eq8Panel::syncControls()
{
    for (int b = 0; b < bandButtons.size(); ++b)
    {
        auto* button = bandButtons[b];
        const bool on = access->get (idx (b, Eq8::bandOn)) > 0.5f;

        // Açık bant "yanık" düğme; seçili bant ana renk metin + parlak çerçeve.
        button->setToggleState (on, juce::dontSendNotification);
        button->setAlpha (b == selectedBand ? 1.0f : 0.7f);
        button->setColour (juce::TextButton::textColourOffId, b == selectedBand ? colText : colTextMuted);
    }

    const int type = juce::roundToInt (access->get (idx (selectedBand, Eq8::bandType)));
    typeButton.setButtonText (typeNames()[juce::jlimit (0, typeNames().size() - 1, type)]);
    typeButton.setColour (juce::TextButton::textColourOffId, colText);

    onButton.setToggleState (access->get (idx (selectedBand, Eq8::bandOn)) > 0.5f, juce::dontSendNotification);

    // Eğim: yalnızca cut tiplerinde etkin (seçici gibi: yanmaz, yazısı değişir).
    const int slope = juce::jlimit (0, Eq8::numSlopes - 1, juce::roundToInt (access->get (Eq8::slopeParamIndex (selectedBand))));
    slopeButton.setButtonText (Eq8::getStaticType().params[(size_t) Eq8::slopeParamIndex (0)].choices[slope]);
    slopeButton.setColour (juce::TextButton::textColourOffId, colText);
    slopeButton.setEnabled (Eq8::typeUsesSlope (type));
    slopeButton.setAlpha (Eq8::typeUsesSlope (type) ? 1.0f : 0.35f);

    // Stereo modu: seçici — yanmaz, yalnızca yazısı değişir (kullanıcı
    // kararı, v0.2.1: seçiciler "açık" görünmez). Stereo dışı mod noktadaki
    // rozetten (M/S/L/R) de okunur.
    const int stereoMode = juce::jlimit (0, Eq8::numStereoModes - 1,
                                         juce::roundToInt (access->get (Eq8::stereoParamIndex (selectedBand))));
    stereoButton.setButtonText (Eq8::getStaticType().params[(size_t) Eq8::stereoParamIndex (0)].choices[stereoMode]);
    stereoButton.setColour (juce::TextButton::textColourOffId, colText);

    gainBox.setActive (Eq8::typeUsesGain (type)); // cut/notch'ta kazanç yok

    for (auto* box : { &freqBox, &gainBox, &qBox, &outputBox })
        box->repaint();

    repaint(); // seçili bant etiketi
}

void Eq8Panel::timerCallback()
{
    // Dışarıdan değişim (otomasyon, geri alma, kart dışı yazım): tazele.
    const auto numParams = (int) Eq8::getStaticType().params.size();

    if ((int) lastValues.size() != numParams)
        lastValues.assign ((size_t) numParams, std::numeric_limits<float>::quiet_NaN());

    bool changed = false;

    for (int i = 0; i < numParams; ++i)
    {
        const auto value = access->get (i);

        if (! juce::exactlyEqual (value, lastValues[(size_t) i]))
        {
            lastValues[(size_t) i] = value;
            changed = true;
        }
    }

    // Spektrum (kaynak varsa): yeni örnekler -> analizör -> yeniden çiz.
    bool spectrumChanged = false;
    const auto rate = getSampleRate ? getSampleRate() : 0.0;
    constexpr float tick = 1.0f / 30.0f;

    if (inputTap != nullptr)
        spectrumChanged = inputAnalyzer.update (*inputTap, rate, tick) || spectrumChanged;

    if (outputTap != nullptr)
        spectrumChanged = outputAnalyzer.update (*outputTap, rate, tick) || spectrumChanged;

    if (changed)
        syncControls();

    if (changed || spectrumChanged)
        display.repaint();
}

//==============================================================================
void Eq8Panel::paint (juce::Graphics& g)
{
    // Değer kutularının üstündeki küçük etiketler.
    g.setColour (colTextMuted);
    g.setFont (font (11.0f, true));

    const auto labelFor = [&g] (const juce::Component& box, const juce::String& text)
    {
        g.drawText (text, box.getBounds().withY (box.getY() - 15).withHeight (14), juce::Justification::centred);
    };

    labelFor (freqBox, "FREQ");
    labelFor (gainBox, "GAIN");
    labelFor (qBox, "Q");
    labelFor (outputBox, "OUTPUT");
}

void Eq8Panel::resized()
{
    auto area = getLocalBounds();

    // Alt: iki satır (bant seçici + tip/ON; etiketli değer kutuları).
    constexpr int rowHeight = 26;
    constexpr int labelHeight = 15;
    constexpr int gap = 6;

    auto boxRow = area.removeFromBottom (rowHeight);
    area.removeFromBottom (labelHeight);
    area.removeFromBottom (gap);
    auto selectorRow = area.removeFromBottom (rowHeight);
    area.removeFromBottom (gap + 2);

    display.setBounds (area);

    // Seçici satırı: [1]…[8] solda, [tip][eğim][stereo][ON] sağda.
    const int buttonWidth = juce::jlimit (22, 34, (selectorRow.getWidth() - 340) / 8 - 4);

    for (auto* button : bandButtons)
    {
        button->setBounds (selectorRow.removeFromLeft (buttonWidth));
        selectorRow.removeFromLeft (4);
    }

    onButton.setBounds (selectorRow.removeFromRight (52));
    selectorRow.removeFromRight (6);
    stereoButton.setBounds (selectorRow.removeFromRight (64));
    selectorRow.removeFromRight (6);
    slopeButton.setBounds (selectorRow.removeFromRight (62));
    selectorRow.removeFromRight (6);
    typeButton.setBounds (selectorRow.removeFromRight (juce::jmin (128, selectorRow.getWidth() - 4)));

    // Kutu satırı: dört eşit kutu.
    const int boxWidth = (boxRow.getWidth() - 3 * 8) / 4;

    for (auto* box : { &freqBox, &gainBox, &qBox, &outputBox })
    {
        box->setBounds (boxRow.removeFromLeft (boxWidth));
        boxRow.removeFromLeft (8);
    }
}
} // namespace phly::ui
