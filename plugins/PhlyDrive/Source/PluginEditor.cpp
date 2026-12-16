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

    // Knob -> parametre indeksi (karakter bir seçicidir, knob değil).
    constexpr int knobParams[4] { phly::core::DriveModule::drive, phly::core::DriveModule::tone,
                                  phly::core::DriveModule::mix, phly::core::DriveModule::output };

    /** Knob hücreleri: üst sıra drive/tone/mix, alt sırada output (sol). */
    juce::Point<int> knobCentre (int index)
    {
        return index < 3 ? juce::Point<int> { columnX[index], rowY[0] } : juce::Point<int> { columnX[0], rowY[1] };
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
PhlyDriveEditor::PhlyDriveEditor (PhlyDriveProcessor& processorToControl)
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
            phly::core::DriveModule::getStaticType(),
            "PhlyDrive");

        randomBar = bar.get();
        setRandomBar (std::move (bar), phly::ui::RandomBar::preferredWidth);
    }

    const auto& params = phly::core::DriveModule::getStaticType().params;

    for (int i = 0; i < numKnobs; ++i)
    {
        auto& knob = knobs[(size_t) i];
        const auto& descriptor = params[(size_t) knobParams[i]];

        knob.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                  juce::MathConstants<float>::pi * 2.75f,
                                  true);
        knob.setValueDisplay (descriptor.displayValueFromValue, descriptor.displayUnitFromValue);

        if (descriptor.bipolar)
            knob.setArcOrigin ((double) descriptor.defaultValue); // yay 0'dan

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

    // Karakter: üç radyo düğmesi, tek parametre (görünüm parametreden türer).
    const auto& choices = params[(size_t) phly::core::DriveModule::character].choices;
    const char* tooltips[3] { "Tube - warm, asymmetric (even harmonics)",
                              "Tape - soft, smooth (odd harmonics)",
                              "Hard - aggressive clipping" };

    for (int c = 0; c < 3; ++c)
    {
        auto& button = characterButtons[(size_t) c];
        button.setButtonText (choices[c].toUpperCase());
        button.setTooltip (tooltips[c]);
        button.onClick = [this, c] { characterAttachment.setValueAsCompleteGesture ((float) c); };
        contentLayer().addAndMakeVisible (button);
    }

    layoutContent();
    characterAttachment.sendInitialUpdate();
}

PhlyDriveEditor::~PhlyDriveEditor()
{
    for (auto& knob : knobs)
        knob.closeValueEntry();
}

void PhlyDriveEditor::applyCharacterToButtons (float value)
{
    const auto selected = juce::roundToInt (value);

    for (int c = 0; c < 3; ++c)
        characterButtons[(size_t) c].setToggleState (c == selected, juce::dontSendNotification);
}

//==============================================================================
void PhlyDriveEditor::paintContent (juce::Graphics& g)
{
    const auto& params = phly::core::DriveModule::getStaticType().params;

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

    // Karakter düğmelerinin altında etiket (knob etiketleriyle aynı hizada).
    const auto first = characterButtons[0].getBounds();
    const auto last = characterButtons[2].getBounds();

    g.setColour (colTextMuted);
    g.setFont (font (12.0f, true));
    g.drawText (letterSpaced ("Character"),
                juce::Rectangle<int> (first.getX(), knobs[3].getBottom() - 2, last.getRight() - first.getX(), 18),
                juce::Justification::centred);
}

void PhlyDriveEditor::layoutContent()
{
    for (int i = 0; i < numKnobs; ++i)
        knobs[(size_t) i].setBounds (juce::Rectangle<int> (knobSize, knobSize).withCentre (knobCentre (i)));

    // Karakter düğmeleri: alt sıranın sağ iki hücresi, dikey ortada.
    constexpr int buttonWidth = 96;
    constexpr int buttonHeight = 34;
    constexpr int gap = 10;
    constexpr int totalWidth = 3 * buttonWidth + 2 * gap;
    const int startX = (columnX[1] + columnX[2]) / 2 - totalWidth / 2;

    for (int c = 0; c < 3; ++c)
        characterButtons[(size_t) c].setBounds (startX + c * (buttonWidth + gap), rowY[1] - buttonHeight / 2,
                                                buttonWidth, buttonHeight);
}
