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

    // Üst sıra: hareket (rate, depth, spread). Alt sıra: harman (mix, output).
    constexpr int knobParams[5]
    {
        phly::core::ChorusModule::rate,   phly::core::ChorusModule::depth,
        phly::core::ChorusModule::spread, phly::core::ChorusModule::mix,
        phly::core::ChorusModule::output
    };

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
PhlyChorusEditor::PhlyChorusEditor (PhlyChorusProcessor& processorToControl)
    : PhlyEditorBase (processorToControl, editorWidth, editorHeight, JucePlugin_VersionString),
      processor (processorToControl),
      voicesAttachment (*processorToControl.getParameters().getParameter ("voices"),
                        [this] (float value) { applyVoicesToButtons (value); })
{
    setPresetManager (processorToControl.getPresetManager()); // marka satırında preset çubuğu

    // Fikir üreteci: marka satırının sağında (RND / VARY / miktar).
    // Çubuğun sahibi taban sınıftır; dışlama listesi ve miktar ürün adıyla
    // saklanır.
    {
        auto bar = std::make_unique<phly::ui::RandomBar> (
            processorToControl.getParameters(),
            phly::core::ChorusModule::getStaticType(),
            "PhlyChorus");

        randomBar = bar.get();
        setRandomBar (std::move (bar), phly::ui::RandomBar::preferredWidth);
    }

    const auto& params = phly::core::ChorusModule::getStaticType().params;

    for (int i = 0; i < numKnobs; ++i)
    {
        auto& knob = knobs[(size_t) i];
        const auto& descriptor = params[(size_t) knobParams[i]];

        knob.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                  juce::MathConstants<float>::pi * 2.75f,
                                  true);
        knob.setValueDisplay (descriptor.displayValueFromValue, descriptor.displayUnitFromValue);

        if (descriptor.bipolar)
            knob.setArcOrigin ((double) descriptor.defaultValue);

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

    // Ses sayısı: üç radyo düğmesi, tek parametre.
    const auto& choices = params[(size_t) phly::core::ChorusModule::voices].choices;
    const char* tooltips[3] { "2 voices - classic chorus",
                              "3 voices - richer, still focused",
                              "4 voices - full ensemble" };

    for (int v = 0; v < 3; ++v)
    {
        auto& button = voiceButtons[(size_t) v];
        button.setButtonText (choices[v]);
        button.setTooltip (tooltips[v]);
        button.onClick = [this, v] { voicesAttachment.setValueAsCompleteGesture ((float) v); };
        contentLayer().addAndMakeVisible (button);
    }

    layoutContent();
    voicesAttachment.sendInitialUpdate();
}

PhlyChorusEditor::~PhlyChorusEditor()
{
    for (auto& knob : knobs)
        knob.closeValueEntry();
}

void PhlyChorusEditor::applyVoicesToButtons (float value)
{
    const auto selected = juce::roundToInt (value);

    for (int v = 0; v < 3; ++v)
        voiceButtons[(size_t) v].setToggleState (v == selected, juce::dontSendNotification);
}

//==============================================================================
void PhlyChorusEditor::paintContent (juce::Graphics& g)
{
    const auto& params = phly::core::ChorusModule::getStaticType().params;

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

    // Ses sayısı düğmelerinin altında etiket (knob etiketleriyle aynı hizada).
    const auto first = voiceButtons[0].getBounds();
    const auto last = voiceButtons[2].getBounds();

    g.setColour (colTextMuted);
    g.setFont (font (12.0f, true));
    g.drawText (letterSpaced ("Voices"),
                juce::Rectangle<int> (first.getX(), knobs[4].getBottom() - 2,
                                      last.getRight() - first.getX(), 18),
                juce::Justification::centred);
}

void PhlyChorusEditor::layoutContent()
{
    for (int i = 0; i < numKnobs; ++i)
        knobs[(size_t) i].setBounds (juce::Rectangle<int> (knobSize, knobSize).withCentre (knobCentre (i)));

    // Ses sayısı düğmeleri: alt sıranın üçüncü hücresi.
    constexpr int buttonWidth = 44;
    constexpr int buttonHeight = 34;
    constexpr int gap = 8;
    constexpr int totalWidth = 3 * buttonWidth + 2 * gap;
    const int startX = columnX[2] - totalWidth / 2;

    for (int v = 0; v < 3; ++v)
        voiceButtons[(size_t) v].setBounds (startX + v * (buttonWidth + gap),
                                            rowY[1] - buttonHeight / 2,
                                            buttonWidth, buttonHeight);
}
