#include "PluginEditor.h"

#include "PhlyTheme.h"
#include "PluginProcessor.h"

using namespace phly::ui;

//==============================================================================
namespace
{
    constexpr int editorWidth  = 560;  // referans tasarım ölçüsü (3 x 2 ızgara)
    constexpr int editorHeight = 450;

    constexpr int knobSize = 150;
    constexpr int columnX[3] = { 100, 280, 460 };
    constexpr int rowY[2]    = { 146, 322 };
    constexpr int meterTimerHz = 30;

    juce::String letterSpaced (const juce::String& text)
    {
        juce::String result;
        const auto upper = text.toUpperCase();

        for (int i = 0; i < upper.length(); ++i)
            result << (i > 0 ? " " : "") << juce::String::charToString (upper[i]);

        return result;
    }
}

//==============================================================================
PhlyLimitEditor::PhlyLimitEditor (PhlyLimitProcessor& processorToControl)
    : PhlyEditorBase (processorToControl, editorWidth, editorHeight, JucePlugin_VersionString),
      processor (processorToControl),
      characterAttachment (*processorToControl.getParameters().getParameter ("character"),
                           [this] (float value) { applyCharacterToButtons (value); })
{
    setPresetManager (processorToControl.getPresetManager()); // marka satırında preset çubuğu

    // Fikir üreteci: marka satırının sağında (RND / VARY / miktar).
    // Çubuğun sahibi taban sınıftır; dışlama listesi ve miktar ürün adıyla
    // saklanır.
    {
        auto bar = std::make_unique<phly::ui::RandomBar> (
            processorToControl.getParameters(),
            phly::core::LimiterModule::getStaticType(),
            "PhlyLimit");

        randomBar = bar.get();
        setRandomBar (std::move (bar), phly::ui::RandomBar::preferredWidth);
    }

    const auto& params = phly::core::LimiterModule::getStaticType().params;

    for (int i = 0; i < numKnobs; ++i)
    {
        auto& knob = knobs[(size_t) i];
        const auto& descriptor = params[(size_t) i];

        knob.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                  juce::MathConstants<float>::pi * 2.75f, true);
        knob.setValueDisplay (descriptor.displayValueFromValue, descriptor.displayUnitFromValue);
        knob.setTooltip (descriptor.name
                         + " (Shift = fine, right-click = menu)");

        // Sağ tık: değer girişi + "Exclude from Random/Vary".
        knob.onRightClick = [this, &knob, id = descriptor.id]
        {
            return randomBar->showKnobMenu (id, &knob, [&knob] { knob.showValueEntry(); });
        };
        contentLayer().addAndMakeVisible (knob);

        attachments[(size_t) i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.getParameters(), descriptor.id, knob);
    }

    // Karakter: iki radyo düğmesi, tek parametre (görünüm parametreden türer).
    const auto& choices = params[(size_t) phly::core::LimiterModule::character].choices;
    const char* tooltips[2] { "Clean - hard ceiling, keeps transients tight",
                              "Warm - soft saturation at the ceiling" };

    for (int c = 0; c < 2; ++c)
    {
        auto& button = characterButtons[(size_t) c];
        button.setButtonText (choices[c].toUpperCase());
        button.setTooltip (tooltips[c]);
        button.onClick = [this, c] { characterAttachment.setValueAsCompleteGesture ((float) c); };
        contentLayer().addAndMakeVisible (button);
    }

    contentLayer().addAndMakeVisible (reductionMeter);

    layoutContent();
    characterAttachment.sendInitialUpdate();
    startUiTimer (meterTimerHz);
}

PhlyLimitEditor::~PhlyLimitEditor()
{
    for (auto& knob : knobs)
        knob.closeValueEntry();
}

void PhlyLimitEditor::timerTick()
{
    reductionMeter.update (processor.getGainReductionDb(), 1.0f / (float) meterTimerHz);
}

void PhlyLimitEditor::applyCharacterToButtons (float value)
{
    const auto selected = juce::roundToInt (value);

    for (int c = 0; c < 2; ++c)
        characterButtons[(size_t) c].setToggleState (c == selected, juce::dontSendNotification);
}

//==============================================================================
void PhlyLimitEditor::paintContent (juce::Graphics& g)
{
    const auto& params = phly::core::LimiterModule::getStaticType().params;

    for (int i = 0; i < numKnobs; ++i)
    {
        const auto bounds = knobs[(size_t) i].getBounds();
        const auto centre = bounds.toFloat().getCentre();

        g.setGradientFill (juce::ColourGradient (colAccent.withAlpha (0.07f), centre.x, centre.y - 24.0f,
                                                 colAccent.withAlpha (0.0f),  centre.x, centre.y + 110.0f,
                                                 true));
        g.fillEllipse (centre.x - 110.0f, centre.y - 110.0f, 220.0f, 220.0f);

        g.setColour (colTextMuted);
        g.setFont (font (12.0f, true));
        g.drawText (letterSpaced (params[(size_t) i].name),
                    bounds.withY (bounds.getBottom() - 2).withHeight (18).expanded (20, 0),
                    juce::Justification::centred);
    }

    // Karakter düğmelerinin altında etiket.
    const auto first = characterButtons[0].getBounds();
    const auto last = characterButtons[1].getBounds();

    g.setColour (colTextMuted);
    g.setFont (font (12.0f, true));
    g.drawText (letterSpaced ("Character"),
                juce::Rectangle<int> (first.getX(), last.getBottom() + 10, last.getRight() - first.getX(), 18),
                juce::Justification::centred);
}

void PhlyLimitEditor::layoutContent()
{
    for (int i = 0; i < numKnobs; ++i)
        knobs[(size_t) i].setBounds (juce::Rectangle<int> (knobSize, knobSize)
                                         .withCentre ({ columnX[i], rowY[0] }));

    // Alt sıra: karakter düğmeleri (sol iki sütunun ortasında) + GR göstergesi.
    constexpr int buttonWidth = 104;
    constexpr int buttonHeight = 34;
    constexpr int gap = 10;
    const int startX = (columnX[0] + columnX[1]) / 2 - (2 * buttonWidth + gap) / 2;

    for (int c = 0; c < 2; ++c)
        characterButtons[(size_t) c].setBounds (startX + c * (buttonWidth + gap), rowY[1] - buttonHeight / 2,
                                                buttonWidth, buttonHeight);

    reductionMeter.setBounds (juce::Rectangle<int> (knobSize, knobSize + 18)
                                  .withCentre ({ columnX[2], rowY[1] + 8 }));
}
