#include "PluginEditor.h"

#include "RandomExclusions.h"
#include "SynthArp.h"
#include "SynthRandomizer.h"

#include <algorithm>
#include <cmath>

#include "PhlyTheme.h"
#include "PluginProcessor.h"

using namespace phly::ui;

//==============================================================================
namespace
{
    constexpr int editorWidth  = 1180; // referans tasarım ölçüsü (synth: geniş sahne)
    constexpr int editorHeight = 760;

    constexpr int margin = 20;

    constexpr int tabY        = 9;
    constexpr int tabHeight   = 24;
    constexpr int tabWidth    = 68;  // dört sekme: preset çubuğuna yer kalsın
    constexpr int tabLeft     = 150;

    constexpr int scopeY      = 46;
    constexpr int scopeHeight = 108;

    constexpr int controlsY      = 166;
    constexpr int controlsHeight = 514;

    constexpr int keyboardY      = 688;
    constexpr int keyboardHeight = 60;

    constexpr int oscPanelX = 20;
    constexpr int oscPanelW = 430;

    constexpr int centrePanelX = 466;
    constexpr int centrePanelW = 430;

    constexpr int rightPanelX = 912;
    constexpr int rightPanelW = 248;

    /** Harf aralıklı etiket: "Filter" -> "F I L T E R". */
    juce::String letterSpaced (const juce::String& text)
    {
        juce::String result;

        for (int i = 0; i < text.length(); ++i)
            result << (i > 0 ? " " : "") << juce::String::charToString (text.toUpperCase()[i]);

        return result;
    }
}

//==============================================================================
// ScopeDisplay
//==============================================================================
PhlySynthEditor::ScopeDisplay::ScopeDisplay (phly::core::SpectrumTap& tapToRead)
    : tap (tapToRead),
      scratch (static_cast<size_t> (phly::core::SpectrumTap::capacity), 0.0f),
      history (static_cast<size_t> (historySize), 0.0f)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

void PhlySynthEditor::ScopeDisplay::timerCallback()
{
    const int numRead = tap.pull (scratch.data(), static_cast<int> (scratch.size()));

    if (numRead <= 0)
        return;

    if (numRead >= historySize)
    {
        std::copy (scratch.end() - historySize, scratch.end(), history.begin());
    }
    else
    {
        std::rotate (history.begin(), history.begin() + numRead, history.end());
        std::copy (scratch.begin(), scratch.begin() + numRead, history.end() - numRead);
    }

    repaint();
}

void PhlySynthEditor::ScopeDisplay::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    // Islak cam ekran: Carbon zemin hafifçe koyulaştırılmış.
    g.setColour (juce::Colour (0xff14161b));
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);

    const auto plot = bounds.reduced (14.0f, 8.0f);
    const auto centreY = plot.getCentreY();

    // Izgara: dikey bölmeler + orta çizgi.
    g.setColour (juce::Colours::white.withAlpha (0.045f));

    for (int i = 1; i < 8; ++i)
    {
        const auto x = plot.getX() + plot.getWidth() * static_cast<float> (i) / 8.0f;
        g.drawLine (x, plot.getY(), x, plot.getBottom(), 1.0f);
    }

    g.drawLine (plot.getX(), centreY, plot.getRight(), centreY, 1.0f);

    // Kararlı görüntü için yükselen sıfır geçişinden başla.
    int startIndex = 0;

    for (int i = 1; i < historySize / 3; ++i)
    {
        if (history[static_cast<size_t> (i - 1)] <= 0.0f && history[static_cast<size_t> (i)] > 0.0f)
        {
            startIndex = i;
            break;
        }
    }

    const int count = historySize - startIndex;
    const int stride = juce::jmax (1, count / 1400);
    const auto amplitudeScale = plot.getHeight() * 0.44f;

    juce::Path path;

    for (int i = 0; i < count; i += stride)
    {
        const auto x = plot.getX() + plot.getWidth() * static_cast<float> (i)
                                             / static_cast<float> (count - 1);
        const auto value = juce::jlimit (-1.25f, 1.25f,
                                         history[static_cast<size_t> (startIndex + i)] * 1.7f);
        const auto y = juce::jlimit (plot.getY(), plot.getBottom(), centreY - value * amplitudeScale);

        if (i == 0)
            path.startNewSubPath (x, y);
        else
            path.lineTo (x, y);
    }

    // Parıltı + ana çizgi (marka: Ember).
    g.setColour (colAccent.withAlpha (0.12f));
    g.strokePath (path, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));
    g.setColour (colAccent);
    g.strokePath (path, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));

    // Etiketler.
    g.setColour (colTextMuted);
    g.setFont (font (9.0f, true));
    g.drawText (letterSpaced ("Output"), juce::roundToInt (plot.getX()), juce::roundToInt (bounds.getY()) + 7,
                220, 12, juce::Justification::centredLeft);

    // "Canlı" göstergesi: son 512 örnekte sinyal varsa Ember noktası yanar.
    float peak = 0.0f;

    for (int i = historySize - 512; i < historySize; ++i)
        peak = juce::jmax (peak, std::abs (history[static_cast<size_t> (i)]));

    const auto live = peak > 0.001f;
    const auto dotArea = juce::Rectangle<float> (5.0f, 5.0f)
                             .withCentre ({ plot.getRight() - 62.0f, bounds.getY() + 13.0f });

    g.setColour (live ? colAccent : colTextMuted.withAlpha (0.35f));
    g.fillEllipse (dotArea);

    g.setColour (colTextMuted);
    g.drawText (letterSpaced ("Live"), juce::roundToInt (plot.getRight()) - 52,
                juce::roundToInt (bounds.getY()) + 7, 52, 12, juce::Justification::centredRight);
}

//==============================================================================
// ChoiceRow
//==============================================================================
PhlySynthEditor::VaryAmountBox::VaryAmountBox (PhlySynthProcessor& processorToEdit)
    : processor (processorToEdit)
{
    setTooltip ("Vary amount - drag to change, double-click for 50%");
}

void PhlySynthEditor::VaryAmountBox::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

    g.setColour (colControlFill);
    g.fillRoundedRectangle (bounds, 5.0f);
    g.setColour (colControlBorder);
    g.drawRoundedRectangle (bounds, 5.0f, 1.0f);

    // Dolu kısım miktarı gösterir: knob yerine ince bir seviye çubuğu.
    const auto amount = processor.getVaryAmount();
    auto fill = bounds.reduced (2.0f);
    fill.setWidth (fill.getWidth() * amount);

    g.setColour (colAccent.withAlpha (0.28f));
    g.fillRoundedRectangle (fill, 4.0f);

    g.setColour (colText);
    g.setFont (font (11.0f, true));
    g.drawText (juce::String (juce::roundToInt (amount * 100.0f)) + " %",
                getLocalBounds(), juce::Justification::centred);
}

void PhlySynthEditor::VaryAmountBox::mouseDown (const juce::MouseEvent&)
{
    dragStartAmount = processor.getVaryAmount();
}

void PhlySynthEditor::VaryAmountBox::mouseDrag (const juce::MouseEvent& e)
{
    // Sağa/yukarı = artı; Shift ince ayar.
    const auto delta = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY());
    const auto step = e.mods.isShiftDown() ? 0.002f : 0.008f;

    processor.setVaryAmount (dragStartAmount + delta * step);
    repaint();
}

void PhlySynthEditor::VaryAmountBox::mouseDoubleClick (const juce::MouseEvent&)
{
    processor.setVaryAmount (0.5f);
    repaint();
}

//==============================================================================
PhlySynthEditor::FilterCurveDisplay::FilterCurveDisplay (juce::AudioProcessorValueTreeState& stateToRead)
    : state (stateToRead)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (20); // knob çevrilirken eğri takip etsin
}

std::complex<float> PhlySynthEditor::FilterCurveDisplay::response (float frequency, float cutoff,
                                                                   float resonance01, int mode,
                                                                   double sampleRate)
{
    // TPT SVF'in analog prototipi: s = j*omega, omega = tan(pi f / fs) / g.
    // Böylece dijital çarpıklık (warping) dahil edilir ve eğri SESLE aynı olur.
    const auto fs = (float) sampleRate;
    const auto fc = juce::jlimit (20.0f, 0.45f * fs, cutoff);
    const auto g = std::tan (juce::MathConstants<float>::pi * fc / fs);
    const auto warped = std::tan (juce::MathConstants<float>::pi
                                  * juce::jlimit (1.0f, 0.49f * fs, frequency) / fs);

    const std::complex<float> s { 0.0f, warped / juce::jmax (1.0e-6f, g) };

    // Rezonans: ses tarafıyla aynı eşleme (bkz. SynthVoice::resonanceToK24).
    const auto stageQ = 0.7071f * std::pow (4.4721f, juce::jlimit (0.0f, 1.0f, resonance01));
    const auto k = 1.0f / stageQ;

    const auto denominator = s * s + k * s + std::complex<float> (1.0f, 0.0f);

    switch (mode)
    {
        case 1:  return (s * s) / denominator * ((s * s) / denominator);   // HP 24
        case 2:  return s / denominator;                                   // BP 12
        case 3:  return (s * s + std::complex<float> (1.0f, 0.0f)) / denominator; // Notch
        case 0:
        default: return (1.0f / denominator) * (1.0f / denominator);       // LP 24
    }
}

void PhlySynthEditor::FilterCurveDisplay::timerCallback()
{
    // Yalnızca ilgili parametreler değiştiğinde yeniden çiz.
    const char* ids[] { "cutoff", "resonance", "filterMode", "filterBOn", "filterBCutoff",
                        "filterBResonance", "filterBMode", "filterRouting", "filterEnvAmount",
                        "filterBEnvAmount" };

    bool changed = false;

    for (size_t i = 0; i < lastValues.size(); ++i)
    {
        const auto* parameter = state.getRawParameterValue (ids[i]);
        const auto value = parameter != nullptr ? parameter->load() : 0.0f;

        if (std::abs (value - lastValues[i]) > 1.0e-4f)
        {
            lastValues[i] = value;
            changed = true;
        }
    }

    if (changed)
        repaint();
}

void PhlySynthEditor::FilterCurveDisplay::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);

    const auto read = [this] (const char* id, float fallback)
    {
        const auto* parameter = state.getRawParameterValue (id);
        return parameter != nullptr ? parameter->load() : fallback;
    };

    constexpr double sampleRate = 48000.0; // gösterim için sabit referans
    constexpr float lowHz = 20.0f, highHz = 20000.0f;
    constexpr float topDb = 18.0f, bottomDb = -42.0f;

    //--- Zemin: eğri bir "ekran" gibi dursun ---------------------------------
    g.setColour (colBackgroundBottom.withAlpha (0.55f));
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (colControlBorder);
    g.drawRoundedRectangle (bounds, 6.0f, 1.0f);

    //--- Izgara ---------------------------------------------------------------
    g.setColour (colTrack);

    for (const float hz : { 100.0f, 1000.0f, 10000.0f })
    {
        const auto t = std::log (hz / lowHz) / std::log (highHz / lowHz);
        const auto x = bounds.getX() + bounds.getWidth() * t;
        g.drawVerticalLine ((int) x, bounds.getY(), bounds.getBottom());
    }

    const auto zeroY = bounds.getY() + bounds.getHeight() * (topDb / (topDb - bottomDb));
    g.drawHorizontalLine ((int) zeroY, bounds.getX(), bounds.getRight());

    //--- Eğri -----------------------------------------------------------------
    const auto cutoffA = read ("cutoff", 1000.0f);
    const auto resoA = read ("resonance", 0.0f) * 0.01f;
    const auto modeA = juce::roundToInt (read ("filterMode", 0.0f));

    const bool bOn = read ("filterBOn", 0.0f) > 0.5f;
    const auto cutoffB = read ("filterBCutoff", 1000.0f);
    const auto resoB = read ("filterBResonance", 0.0f) * 0.01f;
    const auto modeB = juce::roundToInt (read ("filterBMode", 0.0f));
    const bool serial = read ("filterRouting", 0.0f) < 0.5f;

    // Zarf açıldığında kesimler `2^amount` oktav yukarı kayar (bkz.
    // SynthVoice: cutoff * exp2(fenv * envAmount)); eğri, bandın nereye
    // gittiğini göstermek için o konumu da soluk çizer.
    const auto drawResponse = [&] (float envA, float envB, juce::Colour colour, float thickness)
    {
        juce::Path curve;
        const int steps = juce::jmax (2, (int) bounds.getWidth());
        const auto cutoffAEnv = juce::jlimit (20.0f, 20000.0f, cutoffA * std::exp2 (envA));
        const auto cutoffBEnv = juce::jlimit (20.0f, 20000.0f, cutoffB * std::exp2 (envB));

        for (int i = 0; i <= steps; ++i)
        {
            const auto t = (float) i / (float) steps;
            const auto hz = lowHz * std::pow (highHz / lowHz, t);

            auto total = response (hz, cutoffAEnv, resoA, modeA, sampleRate);

            if (bOn)
            {
                const auto b = response (hz, cutoffBEnv, resoB, modeB, sampleRate);
                total = serial ? total * b : total + b;
            }

            const auto db = juce::Decibels::gainToDecibels (std::abs (total), -90.0f);
            const auto y = bounds.getY() + bounds.getHeight()
                           * juce::jlimit (0.0f, 1.0f, (topDb - db) / (topDb - bottomDb));
            const auto x = bounds.getX() + bounds.getWidth() * t;

            if (i == 0)
                curve.startNewSubPath (x, y);
            else
                curve.lineTo (x, y);
        }

        g.setColour (colour);
        g.strokePath (curve, juce::PathStrokeType (thickness));
    };

    const auto envAmountA = read ("filterEnvAmount", 0.0f);
    const auto envAmountB = read ("filterBEnvAmount", 0.0f);

    if (std::abs (envAmountA) > 0.02f || (bOn && std::abs (envAmountB) > 0.02f))
        drawResponse (envAmountA, bOn ? envAmountB : 0.0f,
                      colAccent.withAlpha (0.28f), 1.1f);

    drawResponse (0.0f, 0.0f, colAccent, 1.6f);

    // Kesim noktaları: knob ile eğri arasındaki bağ görünsün.
    const auto markerFor = [&] (float cutoff)
    {
        const auto t = juce::jlimit (0.0f, 1.0f,
                                     std::log (cutoff / lowHz) / std::log (highHz / lowHz));
        return bounds.getX() + bounds.getWidth() * t;
    };

    g.setColour (colAccent.withAlpha (0.35f));
    g.drawVerticalLine ((int) markerFor (cutoffA), bounds.getY(), bounds.getBottom());

    if (bOn)
        g.drawVerticalLine ((int) markerFor (cutoffB), bounds.getY(), bounds.getBottom());
}

//==============================================================================
PhlySynthEditor::ArpStepDisplay::ArpStepDisplay (PhlySynthProcessor& processorToRead)
    : processor (processorToRead)
{
    setInterceptsMouseClicks (false, false);
}

void PhlySynthEditor::ArpStepDisplay::paint (juce::Graphics& g)
{
    const auto& arp = processor.getArpeggiator();
    const auto numSteps = juce::jlimit (0, 64, arp.getNumSteps());

    // Bölüm başlığı (Pattern) üstte kalır; gösterge kartın içine çizilir.
    auto bounds = getLocalBounds().toFloat().reduced (10.0f);
    bounds.removeFromTop (14.0f);

    if (numSteps <= 0)
    {
        g.setColour (colTextMuted);
        g.setFont (font (11.0f, true));
        g.drawText (letterSpaced ("Hold a chord to see the notes"),
                    bounds, juce::Justification::centred);
        return;
    }

    // Adım boyunun ne kadarı çalınıyor: gate düğmesiyle aynı kaynak.
    float gate = 0.5f;

    if (auto* gateParam = processor.getParameters().getRawParameterValue ("arpGate"))
        gate = juce::jlimit (0.05f, 1.0f, gateParam->load (std::memory_order_relaxed));

    constexpr int history = phly::core::Arpeggiator::uiHistorySize;
    const int writePos = arp.getPlayedNoteWritePos();

    // Perde aralığı: son 64 notanın en tiz/en pesti, oktava yuvarlanır.
    int lowNote = 127, highNote = 0;

    for (int slot = 0; slot < history; ++slot)
    {
        const int note = arp.getPlayedNoteAt (slot);

        if (note >= 0)
        {
            lowNote = juce::jmin (lowNote, note);
            highNote = juce::jmax (highNote, note);
        }
    }

    if (highNote < lowNote)
    {
        g.setColour (colTextMuted);
        g.setFont (font (10.0f, true));
        g.drawText (letterSpaced ("Listening..."), bounds, juce::Justification::centred);
        return;
    }

    lowNote = juce::jmax (0, lowNote - 1);
    highNote = juce::jmin (127, highNote + 1);

    // En az bir oktav göster: tek notada bile ızgara oturur.
    if (highNote - lowNote < 12)
    {
        const int centre = (lowNote + highNote) / 2;
        lowNote = juce::jmax (0, centre - 6);
        highNote = juce::jmin (127, lowNote + 12);
    }

    constexpr float gutter = 28.0f;
    auto plot = bounds;
    plot.removeFromLeft (gutter);

    const float columnWidth = plot.getWidth() / (float) history;
    const float rowHeight = plot.getHeight() / (float) (highNote - lowNote + 1);

    const auto rowTop = [&] (int note)
    {
        return plot.getBottom() - (float) (note - lowNote + 1) * rowHeight;
    };

    // Yatay ızgara + oktav etiketleri (C = C3, C4 ...; MIDI 60 = C4).
    for (int note = lowNote; note <= highNote; ++note)
    {
        const bool isC = (note % 12) == 0;
        const float y = rowTop (note);

        g.setColour (colTextMuted.withAlpha (isC ? 0.22f : 0.07f));
        g.drawHorizontalLine (juce::roundToInt (y), plot.getX(), plot.getRight());

        if (isC && rowHeight * 12.0f >= 10.0f)
        {
            g.setColour (colTextMuted.withAlpha (0.55f));
            g.setFont (font (8.5f, false));
            g.drawText ("C" + juce::String (note / 12 - 1),
                        juce::Rectangle<float> (bounds.getX() + 5.0f, y,
                                                gutter - 8.0f, juce::jmax (rowHeight, 9.0f)),
                        juce::Justification::centredLeft, false);
        }
    }

    // Dikey ızgara: her 4 adım (1/16'da bir vuruş).
    for (int step = 0; step <= history; step += 4)
    {
        const float x = plot.getX() + (float) step * columnWidth;
        g.setColour (colTextMuted.withAlpha (step % 16 == 0 ? 0.16f : 0.07f));
        g.drawVerticalLine (juce::roundToInt (x), plot.getY(), plot.getBottom());
    }

    // Notalar: soldan (eski) sağa (yeni); en yeni nota parlak.
    for (int i = 0; i < history; ++i)
    {
        const int slot = (writePos - history + i + 2 * history) % history;
        const int note = arp.getPlayedNoteAt (slot);

        if (note < 0)
            continue;

        const bool newest = (i == history - 1);
        const float x = plot.getX() + (float) i * columnWidth + 1.0f;
        const float width = juce::jmax (2.0f,
                                        juce::jmin (columnWidth * gate, plot.getRight() - x));
        const float height = juce::jmax (2.0f, rowHeight - 1.0f);

        g.setColour (newest ? colAccentBright : colAccent.withAlpha (0.62f));
        g.fillRoundedRectangle (x, rowTop (note) + 0.5f, width, height, 1.5f);

        if (newest)
        {
            g.setColour (colAccent.withAlpha (0.30f));
            g.drawRoundedRectangle (x - 0.5f, rowTop (note) + 0.0f, width + 1.0f,
                                    height + 1.0f, 2.0f, 1.0f);
        }
    }

    // Çalma çizgisi: en yeni adımın sağ kenarı.
    g.setColour (colAccent.withAlpha (0.35f));
    g.drawVerticalLine (juce::roundToInt (plot.getRight()), plot.getY(), plot.getBottom());
}

//==============================================================================
PhlySynthEditor::SeqGrid::SeqGrid (juce::AudioProcessorValueTreeState& state)
{
    for (int i = 0; i < (int) steps.size(); ++i)
    {
        auto& step = steps[(size_t) i];

        step.note.setSliderStyle (juce::Slider::LinearVertical);
        step.note.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 42, 14);
        step.note.setColour (juce::Slider::backgroundColourId,
                             juce::Colours::white.withAlpha (0.035f));
        step.note.setColour (juce::Slider::trackColourId, colAccent.withAlpha (0.30f));
        step.note.setColour (juce::Slider::thumbColourId, colAccent);
        step.note.setColour (juce::Slider::textBoxTextColourId, colTextMuted);
        step.note.setColour (juce::Slider::textBoxBackgroundColourId,
                             juce::Colours::transparentBlack);
        step.note.setColour (juce::Slider::textBoxOutlineColourId,
                             juce::Colours::transparentBlack);
        step.note.setDoubleClickReturnValue (true, 0.0);
        step.note.setTooltip ("Step " + juce::String (i + 1)
                              + ": drag = semitones, double-click = reset");
        addAndMakeVisible (step.note);

        step.on.setButtonText (juce::String (i + 1));
        step.on.setClickingTogglesState (true);
        step.on.setTooltip ("Step " + juce::String (i + 1) + ": mute / unmute");
        addAndMakeVisible (step.on);

        const auto number = juce::String (i + 1);

        step.noteAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            state, "seqNote" + number, step.note);

        step.onAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            state, "seqStepOn" + number, step.on);
    }
}

void PhlySynthEditor::SeqGrid::resized()
{
    constexpr int columns = 8;
    constexpr int rows = 2;

    auto area = getLocalBounds();
    const int cellWidth  = area.getWidth() / columns;
    const int cellHeight = area.getHeight() / rows;

    for (int i = 0; i < (int) steps.size(); ++i)
    {
        auto cell = juce::Rectangle<int> (area.getX() + (i % columns) * cellWidth,
                                          area.getY() + (i / columns) * cellHeight,
                                          cellWidth, cellHeight)
                        .reduced (3, 2);

        auto& step = steps[(size_t) i];

        step.on.setBounds (cell.removeFromBottom (18));
        cell.removeFromBottom (2);
        step.note.setBounds (cell);
    }
}

//==============================================================================
PhlySynthEditor::ChoiceRow::ChoiceRow (juce::AudioProcessorValueTreeState& state,
                                       const juce::String& paramId, juce::StringArray labels)
    : attachment (*state.getParameter (paramId),
                  [this] (float value) { updateButtons (value); })
{
    for (int i = 0; i < labels.size(); ++i)
    {
        auto* button = buttons.add (new juce::TextButton (labels[i]));
        button->setClickingTogglesState (false);
        button->onClick = [this, i] { attachment.setValueAsCompleteGesture (static_cast<float> (i)); };
        addAndMakeVisible (button);
    }

    attachment.sendInitialUpdate();
}

void PhlySynthEditor::ChoiceRow::resized()
{
    auto area = getLocalBounds();
    const int count = buttons.size();

    if (count <= 0)
        return;

    constexpr int gap = 4;
    const int buttonWidth = (area.getWidth() - gap * (count - 1)) / count;

    for (int i = 0; i < count; ++i)
        buttons[i]->setBounds (area.getX() + i * (buttonWidth + gap), area.getY(),
                               buttonWidth, area.getHeight());
}

void PhlySynthEditor::ChoiceRow::updateButtons (float value)
{
    const auto selected = juce::roundToInt (value);

    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setToggleState (i == selected, juce::dontSendNotification);
}

//==============================================================================
// ComboRow
//==============================================================================
PhlySynthEditor::ComboRow::ComboRow (juce::AudioProcessorValueTreeState& state,
                                     const juce::String& paramId, juce::StringArray labels)
{
    combo.setColour (juce::ComboBox::backgroundColourId, colControlFill);
    combo.setColour (juce::ComboBox::textColourId, colText);
    combo.setColour (juce::ComboBox::outlineColourId, colControlBorder);
    combo.setColour (juce::ComboBox::arrowColourId, colTextMuted);
    combo.setJustificationType (juce::Justification::centredLeft);

    for (int i = 0; i < labels.size(); ++i)
        combo.addItem (labels[i], i + 1);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        state, paramId, combo);

    addAndMakeVisible (combo);
}

void PhlySynthEditor::ComboRow::resized()
{
    combo.setBounds (getLocalBounds());
}

//==============================================================================
// PhlySynthEditor
//==============================================================================
PhlySynthEditor::PhlySynthEditor (PhlySynthProcessor& processorToControl)
    : PhlyEditorBase (processorToControl, editorWidth, editorHeight, JucePlugin_VersionString),
      processor (processorToControl),
      scope (processorToControl.getScopeTap()),
      keyboard (processorToControl.getKeyboardState(), juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setPresetManager (processorToControl.getPresetManager());

    //--- Sayfa katmanları ----------------------------------------------------
    synthPage.setBounds (0, 0, editorWidth, editorHeight);
    modPage.setBounds (0, 0, editorWidth, editorHeight);
    fxPage.setBounds (0, 0, editorWidth, editorHeight);
    synthPage.setInterceptsMouseClicks (false, true);
    modPage.setInterceptsMouseClicks (false, true);
    fxPage.setInterceptsMouseClicks (false, true);
    contentLayer().addAndMakeVisible (synthPage);
    contentLayer().addAndMakeVisible (modPage);
    contentLayer().addAndMakeVisible (fxPage);
    modPage.setVisible (false);
    fxPage.setVisible (false);

    //--- ARP sekmesi ---------------------------------------------------------
    arpPage.setBounds (0, 0, editorWidth, editorHeight);
    arpPage.setInterceptsMouseClicks (false, true);
    contentLayer().addAndMakeVisible (arpPage);
    arpPage.setVisible (false);

    arpOn = std::make_unique<ChoiceRow> (processor.getParameters(), "arpOn",
                                         juce::StringArray { "OFF", "ON" });
    arpPage.addAndMakeVisible (*arpOn);

    arpMode = std::make_unique<ChoiceRow> (processor.getParameters(), "arpMode",
                                           phly::core::Arpeggiator::getModeChoices());
    arpPage.addAndMakeVisible (*arpMode);

    arpRate = std::make_unique<ChoiceRow> (processor.getParameters(), "arpRate",
                                           phly::core::Arpeggiator::getDivisionChoices());
    arpPage.addAndMakeVisible (*arpRate);

    arpOctaves = std::make_unique<ChoiceRow> (processor.getParameters(), "arpOctaves",
                                              juce::StringArray { "1", "2", "3", "4" });
    arpPage.addAndMakeVisible (*arpOctaves);

    arpHold = std::make_unique<ChoiceRow> (processor.getParameters(), "arpHold",
                                           juce::StringArray { "OFF", "ON" });
    arpPage.addAndMakeVisible (*arpHold);

    addKnob ("arpGate", "Gate", &arpPage);
    addKnob ("arpSwing", "Swing", &arpPage);

    arpSteps = std::make_unique<ArpStepDisplay> (processor);
    arpPage.addAndMakeVisible (*arpSteps);

    // Step sequencer: 16 adımli desen + kendi acma/kapama anahtari.
    // Acikken arp deseninin yerine gecer; saat/kapı/swing arp ayarlarindan.
    seqOn = std::make_unique<ChoiceRow> (processor.getParameters(), "seqOn",
                                         juce::StringArray { "OFF", "ON" });
    arpPage.addAndMakeVisible (*seqOn);

    addKnob ("seqLength", "Length", &arpPage);

    seqGrid = std::make_unique<SeqGrid> (processor.getParameters());
    arpPage.addAndMakeVisible (*seqGrid);

    //--- FX sekmesi: palet + zincir (PhlyNest ile ortak bileşenler) ----------
    // Palet, kayıtlı modül türlerinden üretilir (tek doğruluk kaynağı
    // phly_core). Tıkla = zincirin sonuna ekle; sürükle = istenen konuma.
    for (const auto& type : phly::core::allModuleTypes())
    {
        auto* chip = paletteChips.add (new ModulePaletteChip (type));

        chip->onClick = [this, chip]
        {
            if (processor.addFxModule (chip->getTypeId()))
            {
                fxScrollToEndPending = true;
                requestFxRebuild();
            }
        };

        fxPage.addAndMakeVisible (chip);
    }

    fxViewport.setViewedComponent (&fxChainArea, false);
    fxViewport.setScrollBarsShown (false, true);
    fxViewport.setScrollBarThickness (8);
    fxViewport.getHorizontalScrollBar().setColour (juce::ScrollBar::thumbColourId,
                                                   colAccent.withAlpha (0.55f));
    fxPage.addAndMakeVisible (fxViewport);

    fxChainArea.onItemDropped = [this] (const juce::String& description, int insertIndex)
    {
        if (description.startsWith ("new:"))
        {
            processor.insertFxModule (description.fromFirstOccurrenceOf ("new:", false, false),
                                      insertIndex);
        }
        else if (description.startsWith ("move:"))
        {
            const auto uid = description.fromFirstOccurrenceOf ("move:", false, false).getIntValue();
            const auto address = processor.findSlot (uid);

            if (address.isValid())
            {
                // Ekleme indeksi "boşluk" sayar; kart kendi solundan sağa
                // giderken bir yuva kayar.
                const int target = juce::jlimit (0, processor.getNumFxSlots() - 1,
                                                 insertIndex > address.slot ? insertIndex - 1
                                                                            : insertIndex);
                processor.moveFxSlot (address.slot, target);
            }
        }

        requestFxRebuild();
    };

    //--- Osilatörler ---------------------------------------------------------
    addKnob ("osc1Octave", "Oct");
    addKnob ("osc1Tune", "Tune");
    addKnob ("osc1Level", "Level");
    addKnob ("osc1Width", "Width");

    addKnob ("osc2Octave", "Oct");
    addKnob ("osc2Tune", "Tune");
    addKnob ("osc2Level", "Level");
    addKnob ("osc2Width", "Width");

    addKnob ("osc3Octave", "Oct");
    addKnob ("osc3Tune", "Tune");
    addKnob ("osc3Level", "Level");
    addKnob ("osc3Width", "Width");

    addKnob ("subLevel", "Sub Level");
    addKnob ("noiseLevel", "Noise");

    osc1Wave = std::make_unique<ChoiceRow> (processor.getParameters(), "osc1Wave",
                                            juce::StringArray { "SIN", "TRI", "SAW", "PLS" });
    synthPage.addAndMakeVisible (*osc1Wave);

    osc2Wave = std::make_unique<ChoiceRow> (processor.getParameters(), "osc2Wave",
                                            juce::StringArray { "SIN", "TRI", "SAW", "PLS" });
    synthPage.addAndMakeVisible (*osc2Wave);

    osc3Wave = std::make_unique<ChoiceRow> (processor.getParameters(), "osc3Wave",
                                            juce::StringArray { "SIN", "TRI", "SAW", "PLS" });
    synthPage.addAndMakeVisible (*osc3Wave);

    subWave = std::make_unique<ChoiceRow> (processor.getParameters(), "subWave",
                                           juce::StringArray { "SQR", "SIN" });
    synthPage.addAndMakeVisible (*subWave);

    subOctave = std::make_unique<ChoiceRow> (processor.getParameters(), "subOctave",
                                             juce::StringArray { "-1 OCT", "-2 OCT" });
    synthPage.addAndMakeVisible (*subOctave);

    //--- Filtre --------------------------------------------------------------
    addKnob ("cutoff", "Cutoff");
    addKnob ("resonance", "Reso");
    addKnob ("filterEnvAmount", "Env Amt");
    addKnob ("filterDrive", "Drive");
    addKnob ("filterKeyTrack", "Key");
    addKnob ("filterVelocity", "Vel");

    addKnob ("filterBCutoff", "Cutoff");
    addKnob ("filterBResonance", "Reso");
    addKnob ("filterBEnvAmount", "Env Amt");

    filterMode = std::make_unique<ChoiceRow> (processor.getParameters(), "filterMode",
                                              juce::StringArray { "LP 24", "HP 24", "BP", "NOTCH" });
    synthPage.addAndMakeVisible (*filterMode);

    filterBOn = std::make_unique<ChoiceRow> (processor.getParameters(), "filterBOn",
                                             juce::StringArray { "OFF", "ON" });
    synthPage.addAndMakeVisible (*filterBOn);

    filterBMode = std::make_unique<ChoiceRow> (processor.getParameters(), "filterBMode",
                                               juce::StringArray { "LP 24", "HP 24", "BP", "NOTCH" });
    synthPage.addAndMakeVisible (*filterBMode);

    filterRouting = std::make_unique<ChoiceRow> (processor.getParameters(), "filterRouting",
                                                 juce::StringArray { "SERIAL", "PARALLEL" });
    synthPage.addAndMakeVisible (*filterRouting);

    //--- Filtre zarfı --------------------------------------------------------
    addKnob ("filterAttack", "Attack");
    addKnob ("filterDecay", "Decay");
    addKnob ("filterSustain", "Sustain");
    addKnob ("filterRelease", "Release");

    //--- Amp zarfı -----------------------------------------------------------
    addKnob ("ampAttack", "Attack");
    addKnob ("ampDecay", "Decay");
    addKnob ("ampSustain", "Sustain");
    addKnob ("ampRelease", "Release");

    //--- LFO -----------------------------------------------------------------
    addKnob ("lfoRate", "Rate");
    addKnob ("lfoToCutoff", "To Cut");
    addKnob ("lfoToPitch", "To Pitch");

    lfoWave = std::make_unique<ChoiceRow> (processor.getParameters(), "lfoWave",
                                           juce::StringArray { "SIN", "TRI", "SAW", "SQR", "DWN", "S&H" });
    synthPage.addAndMakeVisible (*lfoWave);

    lfoSync = std::make_unique<ChoiceRow> (processor.getParameters(), "lfoSync",
                                           juce::StringArray { "FREE", "SYNC" });
    synthPage.addAndMakeVisible (*lfoSync);

    lfoPolarity = std::make_unique<ChoiceRow> (processor.getParameters(), "lfoPolarity",
                                               juce::StringArray { "BI", "UNI" });
    synthPage.addAndMakeVisible (*lfoPolarity);

    lfoDivision = std::make_unique<ComboRow> (processor.getParameters(), "lfoDivision",
                                              phly::core::Arpeggiator::getDivisionChoices());
    synthPage.addAndMakeVisible (*lfoDivision);

    //--- MOD sayfası: LFO 2, mod zarfı, mod matrisi, ses modları --------------
    lfo2Wave = std::make_unique<ChoiceRow> (processor.getParameters(), "lfo2Wave",
                                            juce::StringArray { "SIN", "TRI", "SAW", "SQR", "DWN", "S&H" });
    modPage.addAndMakeVisible (*lfo2Wave);

    lfo2Sync = std::make_unique<ChoiceRow> (processor.getParameters(), "lfo2Sync",
                                            juce::StringArray { "FREE", "SYNC" });
    modPage.addAndMakeVisible (*lfo2Sync);

    lfo2Polarity = std::make_unique<ChoiceRow> (processor.getParameters(), "lfo2Polarity",
                                                juce::StringArray { "BI", "UNI" });
    modPage.addAndMakeVisible (*lfo2Polarity);

    lfo2Division = std::make_unique<ComboRow> (processor.getParameters(), "lfo2Division",
                                               phly::core::Arpeggiator::getDivisionChoices());
    modPage.addAndMakeVisible (*lfo2Division);

    lfo2Retrigger = std::make_unique<ChoiceRow> (processor.getParameters(), "lfo2Retrigger",
                                                 juce::StringArray { "FREE", "RETRIG" });
    modPage.addAndMakeVisible (*lfo2Retrigger);

    addKnob ("lfo2Rate", "Rate", &modPage);
    addKnob ("lfo2Phase", "Phase", &modPage);
    addKnob ("lfo2Fade", "Fade", &modPage);

    addKnob ("modAttack", "Attack", &modPage);
    addKnob ("modDecay", "Decay", &modPage);
    addKnob ("modSustain", "Sustain", &modPage);
    addKnob ("modRelease", "Release", &modPage);

    for (int slot = 0; slot < 8; ++slot)
    {
        const auto prefix = "mod" + juce::String (slot + 1);

        modSourceBoxes[static_cast<size_t> (slot)] = std::make_unique<ComboRow> (
            processor.getParameters(), prefix + "Source",
            phly::core::SynthEngine::getModSourceChoices());
        modPage.addAndMakeVisible (*modSourceBoxes[static_cast<size_t> (slot)]);

        modDestBoxes[static_cast<size_t> (slot)] = std::make_unique<ComboRow> (
            processor.getParameters(), prefix + "Dest",
            phly::core::SynthEngine::getModDestinationChoices());
        modPage.addAndMakeVisible (*modDestBoxes[static_cast<size_t> (slot)]);

        addKnob (prefix + "Amount", "", &modPage);
    }

    unisonCount = std::make_unique<ChoiceRow> (processor.getParameters(), "unisonCount",
                                               juce::StringArray { "1", "2", "3", "4" });
    modPage.addAndMakeVisible (*unisonCount);

    voiceMode = std::make_unique<ChoiceRow> (processor.getParameters(), "voiceMode",
                                             juce::StringArray { "POLY", "MONO", "LEGATO" });
    modPage.addAndMakeVisible (*voiceMode);

    syncOsc2 = std::make_unique<ChoiceRow> (processor.getParameters(), "syncOsc2",
                                            juce::StringArray { "OFF", "ON" });
    modPage.addAndMakeVisible (*syncOsc2);

    syncOsc3 = std::make_unique<ChoiceRow> (processor.getParameters(), "syncOsc3",
                                            juce::StringArray { "OFF", "ON" });
    modPage.addAndMakeVisible (*syncOsc3);

    addKnob ("unisonDetune", "Detune", &modPage);
    addKnob ("drift", "Drift", &modPage);
    addKnob ("ringMod", "Ring", &modPage);
    addKnob ("stereoSpread", "Spread", &modPage);

    //--- Genel ---------------------------------------------------------------
    addKnob ("glide", "Glide");
    addKnob ("output", "Output");

    //--- Filtre tepki eğrisi --------------------------------------------------
    filterCurve = std::make_unique<FilterCurveDisplay> (processor.getParameters());
    synthPage.addAndMakeVisible (*filterCurve);

    //--- Osiloskop -----------------------------------------------------------
    contentLayer().addAndMakeVisible (scope);

    //--- Sayfa sekmeleri -----------------------------------------------------
    for (auto* tab : { &synthTab, &modTab, &arpTab, &fxTab })
    {
        tab->setClickingTogglesState (true);
        tab->setRadioGroupId (0x5100);
        tab->setColour (juce::TextButton::buttonColourId, colControlFill);
        tab->setColour (juce::TextButton::buttonOnColourId, colAccent);
        tab->setColour (juce::TextButton::textColourOffId, colTextMuted);
        tab->setColour (juce::TextButton::textColourOnId, colBackgroundTop);
        contentLayer().addAndMakeVisible (*tab);
    }

    synthTab.onClick = [this] { setActivePage (0); };
    modTab.onClick   = [this] { setActivePage (1); };
    arpTab.onClick   = [this] { setActivePage (2); };
    fxTab.onClick    = [this] { setActivePage (3); };

    //--- Ayar düğmesi --------------------------------------------------------
    settingsButton.setColour (juce::TextButton::buttonColourId, colControlFill);
    settingsButton.setColour (juce::TextButton::textColourOffId, colTextMuted);
    settingsButton.setTooltip ("Settings - interface size");
    settingsButton.onClick = [this] { showSettingsMenu(); };
    contentLayer().addAndMakeVisible (settingsButton);

    //--- Fikir üreteci -------------------------------------------------------
    for (auto* button : { &randomButton, &varyButton })
    {
        button->setColour (juce::TextButton::buttonColourId, colControlFill);
        button->setColour (juce::TextButton::textColourOffId, colTextMuted);
        contentLayer().addAndMakeVisible (*button);
    }

    randomButton.setTooltip ("New patch at random - right-click for scope");
    varyButton.setTooltip ("Vary the current patch - right-click for scope");
    randomButton.onClick = [this] { randomizePatch (false); };
    varyButton.onClick   = [this] { randomizePatch (true); };

    // Sağ tık: kapsam menüsü (hangi bölümler rastgelelensin).
    varyAmountBox = std::make_unique<VaryAmountBox> (processor);
    contentLayer().addAndMakeVisible (*varyAmountBox);

    randomButton.onPopupMenu = [this] { showRandomScopeMenu(); };
    varyButton.onPopupMenu   = [this] { showRandomScopeMenu(); };

    //--- Ekran klavyesi ------------------------------------------------------
    keyboard.setAvailableRange (36, 96); // C2 ... C7 (5 oktav)
    keyboard.setKeyWidth (30.0f);
    keyboard.setOctaveForMiddleC (4);
    keyboard.setKeyPressBaseOctave (4);
    keyboard.setScrollButtonsVisible (false);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffd9d5cc));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff14161a));
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0x33000000));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, colAccent.withAlpha (0.18f));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, colAccent.withAlpha (0.55f));
    keyboard.setColour (juce::MidiKeyboardComponent::textLabelColourId, juce::Colour (0x66000000));
    keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::black.withAlpha (0.4f));
    keyboard.setColour (juce::KeyboardComponentBase::upDownButtonBackgroundColourId, colControlFill);
    keyboard.setColour (juce::KeyboardComponentBase::upDownButtonArrowColourId, colTextMuted);
    contentLayer().addAndMakeVisible (keyboard);

    setActivePage (0);
    layoutContent();

    rebuildFxCards();
    startUiTimer (30); // FX kartı göstergeleri + yapı sürümü yoklaması
}

PhlySynthEditor::~PhlySynthEditor()
{
    // Açık değer girişi balonları varsa editörün LookAndFeel'inden ayır.
    for (auto& slot : knobSlots)
        slot->knob.closeValueEntry();
}

//==============================================================================
PhlySynthEditor::KnobSlot& PhlySynthEditor::addKnob (const juce::String& paramId,
                                                     const juce::String& label,
                                                     juce::Component* page)
{
    const auto& type = phly::core::SynthEngine::getParamType();
    const int index = type.indexOf (paramId);
    jassert (index >= 0);

    auto slot = std::make_unique<KnobSlot>();
    slot->paramId = paramId;
    slot->label   = label;

    const auto& descriptor = type.params[static_cast<size_t> (index)];

    slot->knob.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                    juce::MathConstants<float>::pi * 2.75f,
                                    true);
    slot->knob.setValueDisplay (descriptor.displayValueFromValue, descriptor.displayUnitFromValue);
    slot->knob.setTooltip (descriptor.name
                           + " - drag to adjust, Shift for fine, double-click to reset, right-click for menu");

    // Sağ tık: değer girişi + Random/Vary'den çıkarma (tek menüde).
    slot->knob.onRightClick = [this, paramId]
    {
        showKnobMenu (paramId);
        return true; // değer girişi kendiliğinden açılmasın
    };

    if (descriptor.bipolar)
        slot->knob.setArcOrigin (descriptor.defaultValue);

    auto& target = page != nullptr ? *page : synthPage;
    target.addAndMakeVisible (slot->knob);

    slot->page = page == &modPage ? 1
               : page == &arpPage ? 2
               : page == &fxPage  ? 3
                                  : 0;

    slot->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.getParameters(), paramId, slot->knob);

    auto& reference = *slot;
    knobSlots.push_back (std::move (slot));
    return reference;
}

PhlySynthEditor::KnobSlot& PhlySynthEditor::knobFor (const juce::String& paramId)
{
    for (auto& slot : knobSlots)
        if (slot->paramId == paramId)
            return *slot;

    jassertfalse;
    return *knobSlots.front();
}

void PhlySynthEditor::placeKnob (const juce::String& paramId, int centreX, int top, int size)
{
    auto& slot = knobFor (paramId);
    slot.bounds = juce::Rectangle<int> (size, size).withCentre ({ centreX, top + size / 2 });
    slot.knob.setBounds (slot.bounds);
}

void PhlySynthEditor::setActivePage (int page)
{
    activePage = juce::jlimit (0, 3, page);

    synthPage.setVisible (activePage == 0);
    modPage.setVisible (activePage == 1);
    arpPage.setVisible (activePage == 2);
    fxPage.setVisible (activePage == 3);

    synthTab.setToggleState (activePage == 0, juce::dontSendNotification);
    modTab.setToggleState (activePage == 1, juce::dontSendNotification);
    arpTab.setToggleState (activePage == 2, juce::dontSendNotification);
    fxTab.setToggleState (activePage == 3, juce::dontSendNotification);

    repaint();
}

//==============================================================================
void PhlySynthEditor::paintContent (juce::Graphics& g)
{
    if (activePage == 0)
    {
    //--- Paneller ------------------------------------------------------------
    drawSection (g, { oscPanelX, controlsY, oscPanelW, controlsHeight }, "Oscillators");

    drawSection (g, { centrePanelX, controlsY, centrePanelW, 286 }, "Filter");
    drawSection (g, { centrePanelX, 466, 207, 100 }, "Amp Env");
    drawSection (g, { centrePanelX + 223, 466, 207, 100 }, "Filter Env");

    drawSection (g, { rightPanelX, controlsY, rightPanelW, 232 }, "LFO");
    drawSection (g, { rightPanelX, 412, rightPanelW, 140 }, "Out");
    drawSection (g, { rightPanelX, 564, rightPanelW, 116 }, {});

    //--- Osilatör başlıkları -------------------------------------------------
    g.setColour (colText);
    g.setFont (font (11.0f, true));
    g.drawText ("OSC 1", 32, 188, 58, 24, juce::Justification::centredLeft);
    g.drawText ("OSC 2", 32, 292, 58, 24, juce::Justification::centredLeft);
    g.drawText ("OSC 3", 32, 396, 58, 24, juce::Justification::centredLeft);

    g.setColour (colTextMuted);
    g.setFont (font (9.0f, true));
    g.drawText (letterSpaced ("Sub"), 32, 500, 60, 14, juce::Justification::centredLeft);

    //--- Filtre A/B ----------------------------------------------------------
    g.setColour (colText);
    g.setFont (font (12.0f, true));
    g.drawText ("A", 478, 184, 20, 20, juce::Justification::centredLeft);
    g.drawText ("B", 682, 184, 20, 20, juce::Justification::centredLeft);

    g.setColour (colTextMuted);
    g.setFont (font (9.0f, true));
    g.drawText (letterSpaced ("Routing"), 560, 312, 80, 12, juce::Justification::centredLeft);

    //--- Polyphony / çekirdek bilgisi ---------------------------------------
    g.setColour (colText);
    g.setFont (font (16.0f, true));
    g.drawText ("8 VOICES", rightPanelX + 12, 510, rightPanelW - 24, 22,
                juce::Justification::centredLeft);

    g.setColour (colTextMuted);
    g.setFont (font (9.0f, true));
    g.drawText (letterSpaced ("Polyphonic"), rightPanelX + 12, 532, rightPanelW - 24, 12,
                juce::Justification::centredLeft);

    g.setColour (colText);
    g.setFont (font (14.0f, true));
    g.drawText ("ANALOG CORE", rightPanelX + 12, 578, rightPanelW - 24, 22,
                juce::Justification::centredLeft);

    g.setColour (colTextMuted);
    g.setFont (font (9.0f, true));
    g.drawText (letterSpaced ("3 OSC + SUB"), rightPanelX + 12, 606, rightPanelW - 24, 12,
                juce::Justification::centredLeft);
    g.drawText (letterSpaced ("Dual filter"), rightPanelX + 12, 624, rightPanelW - 24, 12,
                juce::Justification::centredLeft);
    g.drawText (letterSpaced ("Pitch bend +/-2 st"), rightPanelX + 12, 648, rightPanelW - 24, 12,
                juce::Justification::centredLeft);

    }
    else if (activePage == 1)
    {
        drawSection (g, { 20, 166, 620, 514 }, "Mod Matrix");
        drawSection (g, { 660, 166, 240, 230 }, "LFO 2");
        drawSection (g, { 912, 166, 248, 230 }, "Mod Env");
        drawSection (g, { 660, 410, 500, 270 }, "Voice & Character");

        g.setColour (colTextMuted);
        g.setFont (font (8.5f, true));
        g.drawText (letterSpaced ("Source"), 46, 192, 150, 12, juce::Justification::centredLeft);
        g.drawText (letterSpaced ("Destination"), 250, 192, 170, 12, juce::Justification::centredLeft);
        g.drawText (letterSpaced ("Amount"), 496, 192, 48, 12, juce::Justification::centred);

        g.setColour (colText);
        g.setFont (font (9.0f, true));

        for (int slot = 0; slot < 8; ++slot)
        {
            const auto rowY = 210 + slot * 48;
            g.setColour (colTextMuted);
            g.drawText (juce::String (slot + 1), 30, rowY + 8, 16, 14, juce::Justification::centred);
        }

        g.setColour (colText);
        g.setFont (font (10.0f, true));
        g.drawText ("UNISON", 672, 430, 150, 16, juce::Justification::centredLeft);
        g.drawText ("VOICE MODE", 840, 430, 250, 16, juce::Justification::centredLeft);
        g.drawText ("SYNC", 672, 580, 150, 16, juce::Justification::centredLeft);

        g.setColour (colTextMuted);
        g.setFont (font (8.5f, true));
        g.drawText ("OSC 2 -> 1", 672, 598, 180, 12, juce::Justification::centredLeft);
        g.drawText ("OSC 3 -> 1", 880, 598, 180, 12, juce::Justification::centredLeft);
    }

    else if (activePage == 2)
    {
        drawSection (g, { 20, 166, editorWidth - 40, 380 }, "Arpeggiator");
        drawSection (g, { 756, 190, 404, 334 }, "Sequencer");
        drawSection (g, { 20, 528, editorWidth - 40, 148 }, "Pattern");

        g.setColour (colTextMuted);
        g.setFont (font (9.0f, true));
        g.drawText (letterSpaced ("Arp"), 44, 186, 200, 14, juce::Justification::centredLeft);
        g.drawText (letterSpaced ("Pattern"), 44, 252, 200, 14, juce::Justification::centredLeft);
        g.drawText (letterSpaced ("Rate"), 44, 318, 200, 14, juce::Justification::centredLeft);
        g.drawText (letterSpaced ("Octaves"), 44, 384, 200, 14, juce::Justification::centredLeft);
        g.drawText (letterSpaced ("Hold"), 364, 384, 200, 14, juce::Justification::centredLeft);

        g.setColour (colText);
        g.setFont (font (11.0f, true));
        g.drawText ("SYNCED TO HOST TEMPO", 330, 452, 400, 18, juce::Justification::centredLeft);

        g.setColour (colTextMuted);
        g.setFont (font (9.0f, true));
        g.drawText (letterSpaced ("Free-running when transport is stopped"),
                    330, 474, 400, 14, juce::Justification::centredLeft);
        g.drawText (letterSpaced ("Hold keeps the chord after you let go"),
                    330, 494, 400, 14, juce::Justification::centredLeft);
        g.drawText (letterSpaced ("SEQ replaces the arp pattern"),
                    330, 512, 400, 14, juce::Justification::centredLeft);
    }
    else
    {
        // FX: solda palet, sagda zincir. Synth cikisi soldan saga akar.
        drawSection (g, { 16, 166, 136, 420 }, "Modules");
        drawSection (g, { 164, 166, editorWidth - 190, 420 }, "FX Chain");

        g.setColour (colTextMuted);
        g.setFont (font (9.0f, true));
        g.drawText (letterSpaced ("Click = add to end / drag = insert / x = remove"),
                    30, 598, 520, 12, juce::Justification::centredLeft);
    }

    //--- Knob etiketleri -----------------------------------------------------
    drawKnobLabels (g);
}

//==============================================================================
void PhlySynthEditor::showRandomScopeMenu()
{
    const auto currentScope = processor.getRandomScope();

    juce::PopupMenu menu;
    menu.addSectionHeader ("Randomise");
    menu.addItem (1, "Sound (osc / filter / envelopes / mod)", true, currentScope.sound);
    menu.addItem (2, "Sequencer pattern", true, currentScope.sequencer);
    menu.addItem (3, "FX knobs (chain stays as is)", true, currentScope.fx);

    juce::Component::SafePointer<PhlySynthEditor> safe (this);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&randomButton),
                        [safe] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;

                            auto updated = safe->processor.getRandomScope();

                            if (result == 1) updated.sound = ! updated.sound;
                            if (result == 2) updated.sequencer = ! updated.sequencer;
                            if (result == 3) updated.fx = ! updated.fx;

                            // En az bir kapsam açık kalmalı: hepsi kapalıyken
                            // düğme hiçbir şey yapmaz, kullanıcı bozulduğunu sanır.
                            if (! updated.sound && ! updated.sequencer && ! updated.fx)
                                updated.sound = true;

                            safe->processor.setRandomScope (updated);
                        });
}

void PhlySynthEditor::randomizePatch (bool vary)
{
    auto& state = processor.getParameters();
    const auto& type = phly::core::SynthEngine::getParamType();

    std::map<juce::String, float> current;

    for (const auto& descriptor : type.params)
        if (const auto* value = state.getRawParameterValue (descriptor.id))
            current[descriptor.id] = value->load();

    // Tohum her tıklamada zaman tabanlı: aynı butona basmak hep yeni fikir verir.
    juce::Random random;

    const auto patchScope = processor.getRandomScope();

    auto values = phly::core::SynthRandomizer::generate (
        type, current,
        vary ? phly::core::SynthRandomizer::Mode::vary
             : phly::core::SynthRandomizer::Mode::randomize,
        processor.getVaryAmount(), random, patchScope);

    // Kullanıcının sabitlediği parametreler: üreteç onları hiç yazmaz
    // (VARY'de de). Durum ağacında değil, işlemcide tutulur.
    phly::core::RandomExclusions::removeExcluded (values, processor.getRandomExclusions());

    // Parametreler APVTS üzerinden yazılır: arayüz, host ve preset kaydı aynı
    // anda görür (motorun kilitliz setParam'ı burada kullanılmaz).
    for (const auto& [id, value] : values)
        if (auto* parameter = state.getParameter (id))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));

    // FX knob'ları APVTS'te değil, FX ağacında yaşar: işlemci yazar.
    if (patchScope.fx)
        processor.randomizeFxParams (random);
}

//==============================================================================
void PhlySynthEditor::showKnobMenu (const juce::String& paramId)
{
    const bool excluded = processor.isRandomExcluded (paramId);

    juce::PopupMenu menu;
    menu.addItem (1, "Exclude from Random/Vary", true, excluded);
    menu.addSeparator();
    menu.addItem (2, "Type value...");

    auto& knob = knobFor (paramId).knob;

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&knob),
                        [safe = juce::Component::SafePointer<PhlySynthEditor> (this), paramId] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;

                            if (result == 1)
                            {
                                safe->processor.setRandomExcluded (
                                    paramId, ! safe->processor.isRandomExcluded (paramId));
                                safe->repaint(); // etiket isareti tazelensin
                            }
                            else if (result == 2)
                            {
                                safe->knobFor (paramId).knob.showValueEntry();
                            }
                        });
}

//==============================================================================
void PhlySynthEditor::showSettingsMenu()
{
    // Şimdilik tek tercih var: arayüz boyutu. Menü, ileride eklenecek
    // tercihler için ortak giriş noktasıdır.
    showUiScaleMenu (&settingsButton);
}

//==============================================================================
void PhlySynthEditor::timerTick()
{
    // Yapi surumu degistiyse kartlari yeniden kur (islemci tek dogruluk
    // kaynagi: preset / proje yuklemesi de bu yolla yansir).
    if (processor.getFxStructureVersion() != lastFxVersion)
        rebuildFxCards();

    for (auto* card : fxCards)
    {
        card->updateMeter (1.0f / 30.0f);
        card->refreshParameterValues();
    }

    // Arp adım göstergesi yalnızca görünürken tazelenir.
    if (arpSteps != nullptr && arpPage.isVisible())
        arpSteps->repaint();

    // Rastgelelikten çıkarma listesi durum geri yüklemesiyle değişebilir;
    // editör o yolda bilgilendirilmez, imza değişince rozetler tazelenir.
    const auto sig = phly::core::RandomExclusions::encode (processor.getRandomExclusions());

    if (sig != lastRandomSig)
    {
        lastRandomSig = sig;
        repaint();
    }
}

void PhlySynthEditor::requestFxRebuild()
{
    // Surukleme/silme olayinin icinde kart silinmemeli: bir sonraki olay
    // turuna ertelenir (kaynak bilesen hala surukleme makinesinde olabilir).
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<PhlySynthEditor> (this)]
    {
        if (safe != nullptr)
            safe->rebuildFxCards();
    });
}

void PhlySynthEditor::rebuildFxCards()
{
    fxCards.clear(); // eski kartlar: dtor'lari acik deger balonlarini da kapatir

    lastFxVersion = processor.getFxStructureVersion();
    const int count = processor.getNumFxSlots();

    for (int i = 0; i < count; ++i)
    {
        auto* card = fxCards.add (new ModuleCard (processor, 0, i, processor.getFxSlotUid (i)));
        fxChainArea.addAndMakeVisible (card);
    }

    fxChainArea.layoutCards();
    fxChainArea.repaint();

    if (fxScrollToEndPending)
    {
        fxScrollToEndPending = false;
        fxViewport.setViewPosition (fxChainArea.getWidth(), 0); // sona kirpilir
    }
}

void PhlySynthEditor::drawSection (juce::Graphics& g, juce::Rectangle<int> bounds,
                                   const juce::String& title) const
{
    const auto area = bounds.toFloat();

    g.setColour (juce::Colours::white.withAlpha (0.022f));
    g.fillRoundedRectangle (area, 10.0f);

    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawRoundedRectangle (area.reduced (0.5f), 10.0f, 1.0f);

    if (title.isNotEmpty())
    {
        g.setColour (colTextMuted);
        g.setFont (font (9.0f, true));
        g.drawText (letterSpaced (title),
                    bounds.getX() + 12, bounds.getY() + 8, bounds.getWidth() - 24, 12,
                    juce::Justification::centredLeft);
    }
}

void PhlySynthEditor::drawKnobLabels (juce::Graphics& g) const
{
    g.setColour (colTextMuted);
    g.setFont (font (9.5f, true));

    for (const auto& slot : knobSlots)
    {
        if (slot->page != activePage || slot->label.isEmpty())
            continue;

        const bool excluded = processor.isRandomExcluded (slot->paramId);

        // Üreteçten çıkarılan parametrenin etiketi soluklaşır ve başına
        // küçük bir nokta gelir: hangi knob'un sabit olduğu tek bakışta.
        g.setColour (excluded ? colTextMuted.withAlpha (0.5f) : colTextMuted);

        g.drawFittedText (slot->label.toUpperCase(),
                          slot->bounds.getX() - 8, slot->bounds.getBottom() + 2,
                          slot->bounds.getWidth() + 16, 12,
                          juce::Justification::centred, 1);

        if (excluded)
        {
            g.setColour (colAccent.withAlpha (0.7f));
            g.fillEllipse ((float) slot->bounds.getX() - 6.0f,
                           (float) slot->bounds.getBottom() + 7.0f, 3.0f, 3.0f);
        }
    }
}

//==============================================================================
void PhlySynthEditor::layoutContent()
{
    scope.setBounds (margin, scopeY, editorWidth - 2 * margin, scopeHeight);

    synthTab.setBounds (tabLeft, tabY, tabWidth, tabHeight);
    modTab.setBounds (tabLeft + tabWidth + 6, tabY, tabWidth, tabHeight);
    arpTab.setBounds (tabLeft + 2 * (tabWidth + 6), tabY, tabWidth, tabHeight);
    fxTab.setBounds (tabLeft + 3 * (tabWidth + 6), tabY, tabWidth, tabHeight);

    // Ayar düğmesi: sürüm yazısının solunda.
    settingsButton.setBounds (editorWidth - 122, tabY, 26, tabHeight);

    // Fikir üreteci: sekme satırının sağında, ayar düğmesinin solunda.
    randomButton.setBounds (editorWidth - 300, tabY, 72, tabHeight);
    varyButton.setBounds (editorWidth - 222, tabY, 48, tabHeight);
    varyAmountBox->setBounds (editorWidth - 170, tabY, 42, tabHeight);

    //--- ARP sekmesi ---------------------------------------------------------
    {
        constexpr int left = 44;
        constexpr int rowH = 26;

        arpOn->setBounds (left, 206, 150, rowH);
        arpMode->setBounds (left, 272, 560, rowH);
        arpRate->setBounds (left, 338, 700, rowH);
        arpOctaves->setBounds (left, 404, 240, rowH);
        arpHold->setBounds (left + 320, 404, 150, rowH);

        placeKnob ("arpGate", left + 52, 448, 64);
        placeKnob ("arpSwing", left + 192, 448, 64);

        // Step sequencer paneli (sag ust): 2 x 8 adim.
        seqOn->setBounds (768, 214, 100, rowH);
        placeKnob ("seqLength", 952, 200, 48);
        seqGrid->setBounds (766, 268, 384, 248);

        arpSteps->setBounds (20, 528, editorWidth - 40, 148);
    }

    //--- FX sekmesi ----------------------------------------------------------
    {
        constexpr int paletteX = 24;
        constexpr int paletteW = 120;
        constexpr int chipH = 30;
        constexpr int chipGap = 6;
        const int fxTop = controlsY + 34;

        for (int i = 0; i < paletteChips.size(); ++i)
            paletteChips[i]->setBounds (paletteX, fxTop + i * (chipH + chipGap), paletteW, chipH);

        const int chainX = paletteX + paletteW + 20;

        fxViewport.setBounds (chainX, fxTop,
                              editorWidth - chainX - 24,
                              ModuleCard::cardHeight + fxViewport.getScrollBarThickness() + 4);

        fxChainArea.layoutCards();
    }

    //--- OSC 1 ---------------------------------------------------------------
    osc1Wave->setBounds (105, 190, 310, 22);
    placeKnob ("osc1Octave", 95, 218, 58);
    placeKnob ("osc1Tune", 180, 218, 58);
    placeKnob ("osc1Level", 265, 218, 58);
    placeKnob ("osc1Width", 350, 218, 58);

    //--- OSC 2 ---------------------------------------------------------------
    osc2Wave->setBounds (105, 294, 310, 22);
    placeKnob ("osc2Octave", 95, 322, 58);
    placeKnob ("osc2Tune", 180, 322, 58);
    placeKnob ("osc2Level", 265, 322, 58);
    placeKnob ("osc2Width", 350, 322, 58);

    //--- OSC 3 ---------------------------------------------------------------
    osc3Wave->setBounds (105, 398, 310, 22);
    placeKnob ("osc3Octave", 95, 426, 58);
    placeKnob ("osc3Tune", 180, 426, 58);
    placeKnob ("osc3Level", 265, 426, 58);
    placeKnob ("osc3Width", 350, 426, 58);

    //--- Sub + noise ---------------------------------------------------------
    subWave->setBounds (105, 502, 145, 22);
    subOctave->setBounds (258, 502, 145, 22);
    placeKnob ("subLevel", 130, 528, 62);
    placeKnob ("noiseLevel", 280, 528, 62);

    //--- Filtre A ------------------------------------------------------------
    placeKnob ("cutoff", 505, 202, 52);
    placeKnob ("resonance", 560, 202, 52);
    placeKnob ("filterEnvAmount", 615, 202, 52);
    filterMode->setBounds (476, 272, 190, 22);

    //--- Filtre B ------------------------------------------------------------
    placeKnob ("filterBCutoff", 720, 202, 52);
    placeKnob ("filterBResonance", 775, 202, 52);
    placeKnob ("filterBEnvAmount", 830, 202, 52);
    filterBMode->setBounds (682, 272, 190, 22);
    filterBOn->setBounds (760, 184, 110, 22);

    //--- Filtre drive + routing ---------------------------------------------
    placeKnob ("filterDrive", 505, 312, 54);
    placeKnob ("filterKeyTrack", 775, 310, 52);
    placeKnob ("filterVelocity", 845, 310, 52);
    filterRouting->setBounds (560, 328, 160, 22);
    filterCurve->setBounds (centrePanelX + 12, 388, centrePanelW - 24, 58);

    //--- Amp zarfı -----------------------------------------------------------
    placeKnob ("ampAttack", 490, 494, 50);
    placeKnob ("ampDecay", 542, 494, 50);
    placeKnob ("ampSustain", 594, 494, 50);
    placeKnob ("ampRelease", 646, 494, 50);

    //--- Filtre zarfı --------------------------------------------------------
    placeKnob ("filterAttack", 713, 494, 50);
    placeKnob ("filterDecay", 765, 494, 50);
    placeKnob ("filterSustain", 817, 494, 50);
    placeKnob ("filterRelease", 869, 494, 50);

    //--- LFO -----------------------------------------------------------------
    lfoWave->setBounds (924, 190, 224, 22);
    placeKnob ("lfoRate", 950, 222, 54);
    placeKnob ("lfoToCutoff", 1012, 222, 54);
    placeKnob ("lfoToPitch", 1074, 222, 54);

    //--- Çıkış ---------------------------------------------------------------
    lfoSync->setBounds (924, 296, 108, 22);
    lfoPolarity->setBounds (1040, 296, 108, 22);
    lfoDivision->setBounds (924, 326, 224, 24);

    placeKnob ("glide", 970, 428, 64);
    placeKnob ("output", 1060, 428, 64);

    //--- MOD sayfası ---------------------------------------------------------
    lfo2Wave->setBounds (672, 190, 216, 22);
    lfo2Sync->setBounds (672, 334, 104, 22);
    lfo2Polarity->setBounds (784, 334, 104, 22);
    lfo2Division->setBounds (672, 362, 216, 24);
    placeKnob ("lfo2Rate", 692, 222, 50);
    placeKnob ("lfo2Phase", 760, 222, 50);
    placeKnob ("lfo2Fade", 828, 222, 50);
    lfo2Retrigger->setBounds (672, 304, 216, 22);

    placeKnob ("modAttack", 936, 210, 48);
    placeKnob ("modDecay", 998, 210, 48);
    placeKnob ("modSustain", 1060, 210, 48);
    placeKnob ("modRelease", 1122, 210, 48);

    for (int slot = 0; slot < 8; ++slot)
    {
        const auto rowY = 210 + slot * 48;
        const auto prefix = "mod" + juce::String (slot + 1);

        modSourceBoxes[static_cast<size_t> (slot)]->setBounds (46, rowY + 4, 170, 30);
        modDestBoxes[static_cast<size_t> (slot)]->setBounds (250, rowY + 4, 190, 30);
        placeKnob (prefix + "Amount", 520, rowY + 2, 44);
    }

    unisonCount->setBounds (672, 450, 150, 22);
    voiceMode->setBounds (840, 450, 250, 22);

    placeKnob ("unisonDetune", 720, 490, 56);
    placeKnob ("drift", 810, 490, 56);
    placeKnob ("ringMod", 900, 490, 56);
    placeKnob ("stereoSpread", 990, 490, 56);

    syncOsc2->setBounds (672, 612, 180, 22);
    syncOsc3->setBounds (880, 612, 180, 22);

    //--- Klavye --------------------------------------------------------------
    keyboard.setBounds (margin, keyboardY, editorWidth - 2 * margin, keyboardHeight);
}
