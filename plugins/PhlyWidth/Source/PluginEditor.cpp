#include "PluginEditor.h"

#include "PhlyTheme.h"
#include "PluginProcessor.h"

using namespace phly::ui;

//==============================================================================
namespace
{
    constexpr int editorWidth  = 440;  // referans tasarım ölçüsü
    constexpr int editorHeight = 360;
    constexpr int knobSize     = 236;
}

//==============================================================================
PhlyWidthEditor::PhlyWidthEditor (PhlyWidthProcessor& processorToControl)
    : PhlyEditorBase (processorToControl, editorWidth, editorHeight, JucePlugin_VersionString),
      processor (processorToControl),
      widthAttachment (processor.getParameters(), "width", widthSlider),
      monoAttachment (processor.getParameters(), "mono", monoButton),
      swapAttachment (processor.getParameters(), "swap", swapButton)
{
    setPresetManager (processorToControl.getPresetManager()); // marka satırında preset çubuğu

    // Fikir üreteci: marka satırının sağında (RND / VARY / miktar).
    {
        auto bar = std::make_unique<phly::ui::RandomBar> (
            processorToControl.getParameters(),
            phly::core::WidthModule::getStaticType(),
            "PhlyWidth");

        randomBar = bar.get();
        setRandomBar (std::move (bar), phly::ui::RandomBar::preferredWidth);
    }

    // Knob sağ tıkları: değer girişi + "Exclude from Random/Vary".
    widthSlider.onRightClick = [this]
    {
        return randomBar->showKnobMenu ("width", &widthSlider, [this] { widthSlider.showValueEntry(); });
    };

    widthSlider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                     juce::MathConstants<float>::pi * 2.75f,
                                     true);
    // Çift tık: parametrenin varsayılanına dön (%100) — SliderAttachment kurar.
    // Gösterim biçimi modül tanımından gelir (tek doğruluk kaynağı: phly_core).
    const auto& widthDescriptor = phly::core::WidthModule::getStaticType().params[phly::core::WidthModule::width];
    widthSlider.setValueDisplay (widthDescriptor.displayValueFromValue, widthDescriptor.displayUnitFromValue);
    widthSlider.setTooltip ("Width - 0% = mono, 100% = unchanged, 200% = wide (hold Shift for fine, right-click to type)");
    contentLayer().addAndMakeVisible (widthSlider);

    monoButton.setButtonText ("MONO");
    monoButton.setClickingTogglesState (true);
    monoButton.setTooltip ("Mono - folds the output to mono");
    contentLayer().addAndMakeVisible (monoButton);

    swapButton.setButtonText ("SWAP");
    swapButton.setClickingTogglesState (true);
    swapButton.setTooltip ("Swap - exchanges left and right channels");
    contentLayer().addAndMakeVisible (swapButton);

    layoutContent();
}

PhlyWidthEditor::~PhlyWidthEditor()
{
    // Açık bir değer girişi balonu varsa editörün LookAndFeel'inden ayır
    // (balon kendini asenkron kapatır; sarkan işaretçi kalmasın).
    widthSlider.closeValueEntry();
}

//==============================================================================
void PhlyWidthEditor::paintContent (juce::Graphics& g)
{
    // Knob'un arkasına sıcak parıltı ("lamba ışığı" hissi)
    const auto knobCentre = widthSlider.getBounds().toFloat().getCentre();
    g.setGradientFill (juce::ColourGradient (colAccent.withAlpha (0.10f), knobCentre.x, knobCentre.y - 40.0f,
                                             colAccent.withAlpha (0.0f),  knobCentre.x, knobCentre.y + 190.0f,
                                             true));
    g.fillEllipse (knobCentre.x - 210.0f, knobCentre.y - 210.0f, 420.0f, 420.0f);

    // Knob altı: parametre adı
    g.setColour (colTextMuted);
    g.setFont (font (12.0f, true));
    g.drawText ("W I D T H", 0, 284, editorWidth, 18, juce::Justification::centred);
}

//==============================================================================
void PhlyWidthEditor::layoutContent()
{
    widthSlider.setBounds (juce::Rectangle<int> (knobSize, knobSize)
                               .withCentre ({ editorWidth / 2, 158 }));

    // Alt şerit: [ MONO ]  [ SWAP ]
    constexpr int rowY    = 314;
    constexpr int toggleH = 26;
    constexpr int monoW   = 64;
    constexpr int swapW   = 64;
    constexpr int gap     = 12;

    constexpr int totalW = monoW + gap + swapW;
    constexpr int startX = (editorWidth - totalW) / 2;

    monoButton.setBounds (startX, rowY, monoW, toggleH);
    swapButton.setBounds (startX + monoW + gap, rowY, swapW, toggleH);
}
