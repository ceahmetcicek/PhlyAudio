#include "PluginEditor.h"

#include "PhlyTheme.h"
#include "PluginProcessor.h"

using namespace phly::ui;

//==============================================================================
namespace
{
    constexpr int editorWidth  = 700;
    constexpr int editorHeight = 450;

    constexpr int meterTimerHz = 20;

    constexpr float meterMinDb = -60.0f;
    constexpr float meterMaxDb = 0.0f;

    /** Harf aralıklı etiket: "Integrated" -> "I N T E G R A T E D". */
    juce::String letterSpaced (const juce::String& text)
    {
        juce::String result;
        const auto upper = text.toUpperCase();

        for (int i = 0; i < upper.length(); ++i)
            result << (i > 0 ? " " : "") << juce::String::charToString (upper[i]);

        return result;
    }

    juce::String levelText (float value)
    {
        return value <= -100.0f ? juce::String ("-inf") : juce::String (value, 1);
    }
}

//==============================================================================
PhlyMeterEditor::PhlyMeterEditor (PhlyMeterProcessor& processorToControl)
    : PhlyEditorBase (processorToControl, editorWidth, editorHeight, JucePlugin_VersionString),
      processor (processorToControl)
{
    setPresetManager (processorToControl.getPresetManager()); // marka satırında preset çubuğu

    const auto& descriptor = phly::core::MeterModule::getStaticType().params[0];

    targetKnob.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                    juce::MathConstants<float>::pi * 2.75f,
                                    true);
    targetKnob.setValueDisplay (descriptor.displayValueFromValue, descriptor.displayUnitFromValue);
    targetKnob.setTooltip (descriptor.name + " (hold Shift for fine, right-click to type)");
    contentLayer().addAndMakeVisible (targetKnob);

    targetAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.getParameters(), descriptor.id, targetKnob);

    resetButton.setButtonText ("RESET");
    resetButton.setTooltip ("Clear integrated, short-term, momentary and peak measurements");
    resetButton.onClick = [this]
    {
        processor.resetMetering();

        integratedLufs = -120.0f;
        shortTermLufs  = -120.0f;
        momentaryLufs  = -120.0f;
        peakDb         = -120.0f;
        correlation    = 0.0f;
        repaint();
    };
    contentLayer().addAndMakeVisible (resetButton);

    layoutContent();
    startUiTimer (meterTimerHz);
}

PhlyMeterEditor::~PhlyMeterEditor()
{
    targetKnob.closeValueEntry();
}

//==============================================================================
void PhlyMeterEditor::timerTick()
{
    const auto readings = processor.getReadings();

    integratedLufs = readings.integratedLufs;
    shortTermLufs  = readings.shortTermLufs;
    momentaryLufs  = readings.momentaryLufs;
    peakDb         = readings.peakDb;
    correlation    = readings.correlation;

    repaint();
}

//==============================================================================
void PhlyMeterEditor::paintContent (juce::Graphics& g)
{
    const auto target = processor.getParameters().getRawParameterValue ("target")->load();
    const auto targetNorm = juce::jlimit (0.0f, 1.0f,
                                          (target - meterMinDb) / (meterMaxDb - meterMinDb));

    const auto x = 60;
    const auto barWidth = 430.0f;
    const auto barHeight = 6.0f;

    const auto drawLevelRow = [&] (const juce::String& label, float value,
                                   const juce::String& unit, int y)
    {
        g.setColour (colTextMuted);
        g.setFont (font (11.0f, true));
        g.drawText (letterSpaced (label), x, y, 180, 16, juce::Justification::left);

        g.setColour (colText);
        g.setFont (font (24.0f, false));
        g.drawText (levelText (value), x, y + 16, 120, 30, juce::Justification::left);

        g.setColour (colTextMuted);
        g.setFont (font (10.5f, true));
        g.drawText (unit, x + 118, y + 30, 80, 14, juce::Justification::left);

        const auto bar = juce::Rectangle<float> ((float) x, (float) y + 52.0f, barWidth, barHeight);
        g.setColour (colTrack);
        g.fillRoundedRectangle (bar, barHeight * 0.5f);

        const auto norm = juce::jlimit (0.0f, 1.0f,
                                        (value - meterMinDb) / (meterMaxDb - meterMinDb));

        if (norm > 0.0f)
        {
            g.setGradientFill (juce::ColourGradient (colAccent.withAlpha (0.75f), bar.getX(), bar.getY(),
                                                    colAccentBright, bar.getRight(), bar.getY(),
                                                    false));
            g.fillRoundedRectangle (bar.withWidth (barWidth * norm), barHeight * 0.5f);
        }

        // Hedef çizgisi: kullanıcı referansı (LUFS).
        const auto targetX = bar.getX() + barWidth * targetNorm;
        g.setColour (colTextMuted.withAlpha (0.8f));
        g.fillRect (targetX - 1.0f, bar.getY() - 3.0f, 2.0f, barHeight + 6.0f);
    };

    drawLevelRow ("Integrated", integratedLufs, "LUFS", 92);
    drawLevelRow ("Short-term", shortTermLufs,  "LUFS", 150);
    drawLevelRow ("Momentary",  momentaryLufs,  "LUFS", 208);
    drawLevelRow ("Peak",       peakDb,         "dBFS", 266);

    // --- Korrelasyon ---------------------------------------------------------
    const auto corrY = 324;
    g.setColour (colTextMuted);
    g.setFont (font (11.0f, true));
    g.drawText (letterSpaced ("Correlation"), x, corrY, 180, 16, juce::Justification::left);

    g.setColour (colText);
    g.setFont (font (20.0f, false));
    g.drawText (juce::String (correlation, 2), x, corrY + 16, 100, 26, juce::Justification::left);

    const auto corrBar = juce::Rectangle<float> ((float) x, (float) corrY + 52.0f, barWidth, barHeight);
    g.setColour (colTrack);
    g.fillRoundedRectangle (corrBar, barHeight * 0.5f);

    const auto centreX = corrBar.getCentreX();
    const auto corr = juce::jlimit (-1.0f, 1.0f, correlation);
    const auto halfWidth = barWidth * 0.5f;

    if (corr > 0.0f)
    {
        g.setColour (colAccentBright);
        g.fillRoundedRectangle ({ centreX, corrBar.getY(), halfWidth * corr, barHeight },
                                barHeight * 0.5f);
    }
    else if (corr < 0.0f)
    {
        g.setColour (colAccent);
        g.fillRoundedRectangle ({ centreX + halfWidth * corr, corrBar.getY(),
                                  halfWidth * -corr, barHeight },
                                barHeight * 0.5f);
    }

    g.setColour (colTextMuted.withAlpha (0.8f));
    g.fillRect (centreX - 1.0f, corrBar.getY() - 3.0f, 2.0f, barHeight + 6.0f);

    // --- Hedef knob'u --------------------------------------------------------
    g.setColour (colTextMuted);
    g.setFont (font (11.0f, true));
    g.drawText (letterSpaced ("Target"),
                juce::Rectangle<int> (545, 372, 110, 16),
                juce::Justification::centred);
}

void PhlyMeterEditor::layoutContent()
{
    targetKnob.setBounds (juce::Rectangle<int> (110, 110).withCentre ({ 600, 310 }));
    resetButton.setBounds (60, 398, 100, 28);
}
