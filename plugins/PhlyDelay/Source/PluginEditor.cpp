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

    // Knob -> parametre indeksi (ping-pong bir toggle'dır, knob değil).
    constexpr int knobParams[5] { phly::core::DelayModule::time, phly::core::DelayModule::feedback,
                                  phly::core::DelayModule::mix, phly::core::DelayModule::lowCut,
                                  phly::core::DelayModule::highCut };

    /** Üst sıra: time / feedback / mix; alt sıra: low cut / high cut
        (ping-pong düğmesi altıncı hücrededir). */
    juce::Point<int> knobCentre (int index)
    {
        return { columnX[index % 3], rowY[index / 3] };
    }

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
PhlyDelayEditor::PhlyDelayEditor (PhlyDelayProcessor& processorToControl)
    : PhlyEditorBase (processorToControl, editorWidth, editorHeight, JucePlugin_VersionString),
      processor (processorToControl)
{
    setPresetManager (processorToControl.getPresetManager()); // marka satırında preset çubuğu

    // Fikir üreteci: marka satırının sağında (RND / VARY / miktar).
    // Çubuğun sahibi taban sınıftır; dışlama listesi ve miktar ürün adıyla
    // saklanır.
    {
        auto bar = std::make_unique<phly::ui::RandomBar> (
            processorToControl.getParameters(),
            phly::core::DelayModule::getStaticType(),
            "PhlyDelay");

        randomBar = bar.get();
        setRandomBar (std::move (bar), phly::ui::RandomBar::preferredWidth);
    }

    const auto& params = phly::core::DelayModule::getStaticType().params;

    for (int i = 0; i < numKnobs; ++i)
    {
        auto& knob = knobs[(size_t) i];
        const auto& descriptor = params[(size_t) knobParams[i]];

        knob.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                  juce::MathConstants<float>::pi * 2.75f,
                                  true);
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

    pingPongButton.setClickingTogglesState (true);
    pingPongButton.setTooltip ("Ping Pong - repeats bounce between left and right");
    contentLayer().addAndMakeVisible (pingPongButton);

    pingPongAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.getParameters(), "pingpong", pingPongButton);

    layoutContent();
}

PhlyDelayEditor::~PhlyDelayEditor()
{
    for (auto& knob : knobs)
        knob.closeValueEntry();
}

//==============================================================================
void PhlyDelayEditor::paintContent (juce::Graphics& g)
{
    const auto& params = phly::core::DelayModule::getStaticType().params;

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
        g.drawText (letterSpaced (params[(size_t) knobParams[i]].name),
                    bounds.withY (bounds.getBottom() - 2).withHeight (18).expanded (20, 0),
                    juce::Justification::centred);
    }
}

void PhlyDelayEditor::layoutContent()
{
    for (int i = 0; i < numKnobs; ++i)
        knobs[(size_t) i].setBounds (juce::Rectangle<int> (knobSize, knobSize).withCentre (knobCentre (i)));

    // Ping-pong: alt sıranın üçüncü hücresi (knob'larla aynı dikey merkez).
    constexpr int buttonWidth = 128;
    constexpr int buttonHeight = 34;
    pingPongButton.setBounds (juce::Rectangle<int> (buttonWidth, buttonHeight)
                                  .withCentre ({ columnX[2], rowY[1] }));
}
