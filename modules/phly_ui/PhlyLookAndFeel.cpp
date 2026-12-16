#include "PhlyLookAndFeel.h"

#include <cmath>

#include "PhlyKnob.h"
#include "PhlyTheme.h"

//==============================================================================
void PhlyLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPosProportional, float rotaryStartAngle,
                                        float rotaryEndAngle, juce::Slider& slider)
{
    using namespace phly::ui;

    // Geometri ölçeği: tasarım 200 px ve üstü knob'lar için çizildi (tek
    // başına editörler: ölçek tam 1, görünüm birebir aynı). Küçük knob'larda
    // (PhlyNest kartları) kenar payları ve kalınlıklar orantılı küçülür;
    // böylece gövde — ve içindeki değer metni — okunur büyüklükte kalır.
    const auto knobArea   = juce::Rectangle<int> (x, y, width, height).toFloat();
    const auto geomScale  = juce::jlimit (0.3f, 1.0f, (juce::jmin (knobArea.getWidth(), knobArea.getHeight()) - 20.0f) / 180.0f);

    const auto bounds     = knobArea.reduced (10.0f * geomScale);
    const auto centre     = bounds.getCentre();
    const auto radius     = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;

    const auto arcRadius  = radius - 4.0f * geomScale;
    const auto arcThick   = juce::jmax (3.0f, 6.0f * geomScale);
    const auto bodyRadius = radius - 26.0f * geomScale;

    // Slider konumundan gerçek açıya (radyan) çevrim.
    const auto radians    = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

    // Fare üzerindeyken / sürüklerken vurgu bir tık parlaklaşır.
    const bool active     = slider.isMouseOverOrDragging();
    const auto accent     = active ? colAccentBright : colAccent;

    // --- Arka iz: tüm yay boyunca sönük çizgi ---
    {
        juce::Path track;
        track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                             rotaryStartAngle, rotaryEndAngle, true);

        g.setColour (colTrack);
        g.strokePath (track, juce::PathStrokeType (arcThick,
                                                   juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

    // --- Değer yayı: parıltı katmanları + ana çizgi ---
    // Çift yönlü knob'larda (ör. EQ kazancı) yay başlangıç değerinden (0 dB)
    // çizilir: artı sağa, eksi sola; başlangıçta yay görünmez.
    auto arcStart = rotaryStartAngle;

    if (auto* phlyKnob = dynamic_cast<PhlyKnob*> (&slider))
        arcStart = rotaryStartAngle + (float) phlyKnob->getArcOriginProportion() * (rotaryEndAngle - rotaryStartAngle);

    if (std::abs (radians - arcStart) > 0.001f)
    {
        juce::Path valueArc;
        valueArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                                juce::jmin (arcStart, radians), juce::jmax (arcStart, radians), true);

        g.setColour (accent.withAlpha (0.12f));
        g.strokePath (valueArc, juce::PathStrokeType (arcThick + 8.0f * geomScale,
                                                      juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));

        g.setColour (accent.withAlpha (0.25f));
        g.strokePath (valueArc, juce::PathStrokeType (arcThick + 3.5f * geomScale,
                                                      juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));

        g.setColour (accent);
        g.strokePath (valueArc, juce::PathStrokeType (arcThick,
                                                      juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
    }

    // --- Gövde: dikey gradyanlı daire ---
    const auto body = juce::Rectangle<float> (bodyRadius * 2.0f, bodyRadius * 2.0f).withCentre (centre);
    {
        g.setGradientFill (juce::ColourGradient (colKnobTop, centre.x, body.getY(),
                                                 colKnobBottom, centre.x, body.getBottom(), false));
        g.fillEllipse (body);

        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawEllipse (body, 1.0f);
    }

    // --- İbre: gövde ile yay arasındaki bölgede kısa bir çizgi ---
    {
        const auto pointerInner = bodyRadius + 5.0f * geomScale;
        const auto pointerOuter = arcRadius - arcThick - 5.0f * geomScale;

        const juce::Point<float> inner (centre.x + pointerInner * std::sin (radians),
                                        centre.y - pointerInner * std::cos (radians));
        const juce::Point<float> outer (centre.x + pointerOuter * std::sin (radians),
                                        centre.y - pointerOuter * std::cos (radians));

        g.setColour (juce::Colours::white.withAlpha (active ? 0.95f : 0.75f));
        g.drawLine ({ inner, outer }, juce::jmax (1.6f, 2.2f * geomScale));
    }

    // --- Yay ucundaki nokta (kesin konum göstergesi) ---
    {
        const juce::Point<float> dot (centre.x + arcRadius * std::sin (radians),
                                      centre.y - arcRadius * std::cos (radians));

        g.setColour (juce::Colours::white);
        const auto dotSize = juce::jmax (4.5f, 7.0f * geomScale);
        g.fillEllipse (juce::Rectangle<float> (dotSize, dotSize).withCentre (dot));
    }

    // --- Değer metni: gövdenin içinde (büyük değer + küçük birim) ---
    {
        // Değer gösterimi knob'a aittir (bkz. PhlyKnob::setValueDisplay):
        // ör. PhlyGain "+0.00"/"-∞" + "dB", PhlyWidth "100" + "%".
        juce::String valueText;
        juce::String unitText;

        if (auto* phlyKnob = dynamic_cast<PhlyKnob*> (&slider))
        {
            valueText = phlyKnob->getDisplayValueText();
            unitText  = phlyKnob->getDisplayUnitText();
        }
        else
        {
            valueText = juce::String::formatted ("%+.2f", slider.getValue());
        }

        // Değer yazısı: tasarım boyu 30 px; küçük gövdelerde gövdeye göre
        // küçülür ve gövde genişliğine sığmayan metin orantılı daraltılır
        // (ör. "+24.00" 62 px'lik bir kart knob'unda kesilmeden okunur).
        auto valueHeight = juce::jmin (30.0f, body.getHeight() * 0.34f);
        const auto valueWidth = juce::GlyphArrangement::getStringWidth (font (valueHeight, true), valueText);
        const auto maxWidth = body.getWidth() * 0.88f;

        if (valueWidth > maxWidth)
            valueHeight *= maxWidth / valueWidth;

        g.setColour (colText);
        g.setFont (font (valueHeight, true));
        g.drawText (valueText,
                    body.withTrimmedTop (body.getHeight() * 0.18f)
                        .withTrimmedBottom (body.getHeight() * 0.42f),
                    juce::Justification::centred);

        if (unitText.isNotEmpty())
        {
            g.setColour (colTextMuted);
            g.setFont (font (geomScale < 1.0f ? juce::jmax (10.0f, valueHeight * 0.5f) : 11.0f, true));
            g.drawText (unitText,
                        body.withTrimmedTop (body.getHeight() * 0.60f)
                            .withTrimmedBottom (body.getHeight() * 0.14f),
                        juce::Justification::centred);
        }
    }
}

//==============================================================================
PhlyLookAndFeel::PhlyLookAndFeel()
{
    using namespace phly::ui;

    // Tooltip balonu da kimliğimize uysun.
    setColour (juce::TooltipWindow::backgroundColourId, colControlFill);
    setColour (juce::TooltipWindow::textColourId,       colText);
    setColour (juce::TooltipWindow::outlineColourId,    juce::Colours::white.withAlpha (0.10f));

    // Değer girişi balonu (sağ tık): metin kutusu renkleri.
    setColour (juce::TextEditor::backgroundColourId,      colControlFill);
    setColour (juce::TextEditor::textColourId,            colText);
    setColour (juce::TextEditor::outlineColourId,         colControlBorder);
    setColour (juce::TextEditor::focusedOutlineColourId,  colAccent);
    setColour (juce::TextEditor::highlightColourId,       colAccent.withAlpha (0.35f));
    setColour (juce::TextEditor::highlightedTextColourId, colText);
    setColour (juce::CaretComponent::caretColourId,       colAccent);
}

//==============================================================================
void PhlyLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                            const juce::Colour&,
                                            bool shouldDrawButtonAsHighlighted,
                                            bool shouldDrawButtonAsDown)
{
    using namespace phly::ui;

    const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const auto corner = 6.0f;
    const bool on     = button.getToggleState();
    const bool active = shouldDrawButtonAsHighlighted || shouldDrawButtonAsDown;

    // Dolgu
    g.setColour (on ? colAccent.withAlpha (0.16f) : colControlFill);
    g.fillRoundedRectangle (bounds, corner);

    // Çerçeve
    g.setColour (on ? colAccent.withAlpha (active ? 1.0f : 0.9f)
                    : juce::Colours::white.withAlpha (active ? 0.22f : 0.10f));
    g.drawRoundedRectangle (bounds, corner, 1.2f);

    // "Açık" halde çok hafif dış parıltı
    if (on)
    {
        g.setColour (colAccent.withAlpha (0.10f));
        g.drawRoundedRectangle (bounds.expanded (1.5f), corner + 1.5f, 2.5f);
    }
}

//==============================================================================
void PhlyLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button,
                                      bool, bool)
{
    using namespace phly::ui;

    // Kapalı düğme soluk okunur; bileşen kendi kapalı-metin rengini
    // verdiyse (ör. PhlyNest'teki seçiciler) o kullanılır.
    const auto offColour = button.isColourSpecified (juce::TextButton::textColourOffId)
                               ? button.findColour (juce::TextButton::textColourOffId)
                               : colTextMuted;

    g.setColour (button.getToggleState() ? colText : offColour);
    g.setFont (font (15.0f, true));
    g.drawFittedText (button.getButtonText(), button.getLocalBounds(),
                      juce::Justification::centred, 1);
}

//==============================================================================
void PhlyLookAndFeel::drawCallOutBoxBackground (juce::CallOutBox& box, juce::Graphics& g,
                                                const juce::Path& path, juce::Image& cachedImage)
{
    using namespace phly::ui;

    // V4'teki yumuşak gölgeyi koru; zemini Carbon, çerçeveyi Ember yap.
    if (cachedImage.isNull())
    {
        cachedImage = { juce::Image::ARGB, box.getWidth(), box.getHeight(), true };
        cachedImage.setBackupEnabled (false);

        juce::Graphics g2 (cachedImage);
        juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 8, { 0, 2 }).drawForPath (g2, path);
    }

    g.setColour (juce::Colours::black);
    g.drawImageAt (cachedImage, 0, 0);

    g.setColour (colBackgroundTop);
    g.fillPath (path);

    g.setColour (colAccent.withAlpha (0.55f));
    g.strokePath (path, juce::PathStrokeType (1.6f));
}

//==============================================================================
void PhlyLookAndFeel::drawCornerResizer (juce::Graphics& g, int w, int h,
                                         bool isMouseOver, bool isMouseDragging)
{
    using namespace phly::ui;

    const auto active = isMouseOver || isMouseDragging;

    g.setColour (active ? colAccent.withAlpha (0.9f) : colTextMuted.withAlpha (0.5f));

    for (float i = 0.0f; i < 1.0f; i += 0.35f)
        g.drawLine (static_cast<float> (w) * i,
                    static_cast<float> (h),
                    static_cast<float> (w),
                    static_cast<float> (h) * i,
                    1.6f);
}

//==============================================================================
namespace
{
    /** Tooltip metin düzeni: JUCE'nin varsayılanıyla aynı (13px, kalın,
        karakter bazlı sarma) — yalnızca marka fontuyla. */
    juce::TextLayout makeTooltipLayout (const juce::String& text, juce::Colour textColour)
    {
        juce::AttributedString s;
        s.setWordWrap (juce::AttributedString::WordWrap::byChar);
        s.setJustification (juce::Justification::centred);
        s.append (text, phly::ui::fontOptions (13.0f, true), textColour);

        juce::TextLayout tl;
        tl.createLayoutWithBalancedLineLengths (s, 400.0f);
        return tl;
    }
}

//==============================================================================
juce::Rectangle<int> PhlyLookAndFeel::getTooltipBounds (const juce::String& tipText,
                                                        juce::Point<int> screenPos,
                                                        juce::Rectangle<int> parentArea)
{
    const auto tl = makeTooltipLayout (tipText, juce::Colours::black);

    const auto w = (int) std::ceil (tl.getWidth())  + 14;
    const auto h = (int) std::ceil (tl.getHeight()) + 6;

    return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                 screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6)  : screenPos.y + 6,
                                 w, h)
               .constrainedWithin (parentArea);
}

//==============================================================================
void PhlyLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto bounds = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);

    // V4'ün yuvarlak köşeli stili; marka renkleri + marka fontu ile.
    g.setColour (findColour (juce::TooltipWindow::backgroundColourId));
    g.fillRoundedRectangle (bounds, 5.0f);

    g.setColour (findColour (juce::TooltipWindow::outlineColourId));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 5.0f, 1.0f);

    makeTooltipLayout (text, findColour (juce::TooltipWindow::textColourId))
        .draw (g, bounds);
}
