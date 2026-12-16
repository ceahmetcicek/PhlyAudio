#include "PluginEditor.h"

#include "PhlyTheme.h"
#include "PluginProcessor.h"

using namespace phly::ui;

//==============================================================================
namespace
{
    constexpr int editorWidth  = 700;  // referans tasarım ölçüsü (4 x 2 ızgara)
    constexpr int editorHeight = 450;

    constexpr int knobSize = 132;
    constexpr int columnX[4] = { 95, 297, 499, 640 };
    constexpr int rowY[2]    = { 150, 320 };

    // Üst sıra: hareket + rezonans. Alt sıra: harman + stereo.
    constexpr int knobParams[7]
    {
        phly::core::PhaserModule::rate,   phly::core::PhaserModule::depth,
        phly::core::PhaserModule::centre, phly::core::PhaserModule::feedback,
        phly::core::PhaserModule::mix,    phly::core::PhaserModule::output,
        phly::core::PhaserModule::spread
    };

    /** Dört sütunlu ızgara; son hücre (alt sağ) kademe seçicisine ayrılır. */
    juce::Point<int> knobCentre (int index)
    {
        constexpr int gridX[4] = { 95, 265, 435, 605 };
        return { gridX[index % 4], rowY[index / 4] };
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
PhlyPhaserEditor::PhlyPhaserEditor (PhlyPhaserProcessor& processorToControl)
    : PhlyEditorBase (processorToControl, editorWidth, editorHeight, JucePlugin_VersionString),
      processor (processorToControl),
      stagesAttachment (*processorToControl.getParameters().getParameter ("stages"),
                        [this] (float value) { applyStagesToButtons (value); })
{
    setPresetManager (processorToControl.getPresetManager()); // marka satırında preset çubuğu

    // Fikir üreteci: marka satırının sağında (RND / VARY / miktar).
    // Çubuğun sahibi taban sınıftır; dışlama listesi ve miktar ürün adıyla
    // saklanır.
    {
        auto bar = std::make_unique<phly::ui::RandomBar> (
            processorToControl.getParameters(),
            phly::core::PhaserModule::getStaticType(),
            "PhlyPhaser");

        randomBar = bar.get();
        setRandomBar (std::move (bar), phly::ui::RandomBar::preferredWidth);
    }

    const auto& params = phly::core::PhaserModule::getStaticType().params;

    for (int i = 0; i < numKnobs; ++i)
    {
        auto& knob = knobs[(size_t) i];
        const auto& descriptor = params[(size_t) knobParams[i]];

        knob.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                  juce::MathConstants<float>::pi * 2.75f,
                                  true);
        knob.setValueDisplay (descriptor.displayValueFromValue, descriptor.displayUnitFromValue);

        if (descriptor.bipolar)
            // Çift yönlü parametrede yay SIFIRDAN başlar (varsayılandan
            // değil): kullanıcı artı/eksi yönünü yaydan okur.
            knob.setArcOrigin (descriptor.range.start < 0.0f && descriptor.range.end > 0.0f
                                   ? 0.0 : (double) descriptor.defaultValue);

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

    // Kademe sayısı: üç radyo düğmesi, tek parametre.
    const auto& choices = params[(size_t) phly::core::PhaserModule::stages].choices;
    const char* tooltips[3] { "4 stages - 2 notches, gentle",
                              "8 stages - classic phaser",
                              "12 stages - deep, syrupy" };

    for (int v = 0; v < 3; ++v)
    {
        auto& button = stageButtons[(size_t) v];
        button.setButtonText (choices[v]);
        button.setTooltip (tooltips[v]);
        button.onClick = [this, v] { stagesAttachment.setValueAsCompleteGesture ((float) v); };
        contentLayer().addAndMakeVisible (button);
    }

    layoutContent();
    stagesAttachment.sendInitialUpdate();
}

PhlyPhaserEditor::~PhlyPhaserEditor()
{
    for (auto& knob : knobs)
        knob.closeValueEntry();
}

void PhlyPhaserEditor::applyStagesToButtons (float value)
{
    const auto selected = juce::roundToInt (value);

    for (int v = 0; v < 3; ++v)
        stageButtons[(size_t) v].setToggleState (v == selected, juce::dontSendNotification);
}

//==============================================================================
void PhlyPhaserEditor::paintContent (juce::Graphics& g)
{
    const auto& params = phly::core::PhaserModule::getStaticType().params;

    for (int i = 0; i < numKnobs; ++i)
    {
        const auto bounds = knobs[(size_t) i].getBounds();
        const auto centre = bounds.toFloat().getCentre();

        g.setGradientFill (juce::ColourGradient (colAccent.withAlpha (0.07f), centre.x, centre.y - 22.0f,
                                                 colAccent.withAlpha (0.0f),  centre.x, centre.y + 100.0f,
                                                 true));
        g.fillEllipse (centre.x - 100.0f, centre.y - 100.0f, 200.0f, 200.0f);

        g.setColour (colTextMuted);
        g.setFont (font (12.0f, true));
        g.drawText (letterSpaced (params[(size_t) knobParams[i]].name),
                    bounds.withY (bounds.getBottom() - 2).withHeight (18).expanded (16, 0),
                    juce::Justification::centred);
    }

    // Kademe düğmelerinin altında etiket (knob etiketleriyle aynı hizada).
    const auto first = stageButtons[0].getBounds();
    const auto last = stageButtons[2].getBounds();

    g.setColour (colTextMuted);
    g.setFont (font (12.0f, true));
    g.drawText (letterSpaced ("Stages"),
                juce::Rectangle<int> (first.getX(), knobs[4].getBottom() - 2,
                                      last.getRight() - first.getX(), 18),
                juce::Justification::centred);
}

void PhlyPhaserEditor::layoutContent()
{
    for (int i = 0; i < numKnobs; ++i)
        knobs[(size_t) i].setBounds (juce::Rectangle<int> (knobSize, knobSize).withCentre (knobCentre (i)));

    // Kademe düğmeleri: alt sıranın dördüncü hücresi.
    constexpr int buttonWidth = 44;
    constexpr int buttonHeight = 34;
    constexpr int gap = 8;
    constexpr int totalWidth = 3 * buttonWidth + 2 * gap;
    constexpr int cellCentreX = 605;

    for (int v = 0; v < 3; ++v)
        stageButtons[(size_t) v].setBounds (cellCentreX - totalWidth / 2 + v * (buttonWidth + gap),
                                            rowY[1] - buttonHeight / 2,
                                            buttonWidth, buttonHeight);
}
