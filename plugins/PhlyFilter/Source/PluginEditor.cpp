#include "PluginEditor.h"

#include "PhlyTheme.h"
#include "PluginProcessor.h"

using namespace phly::ui;

//==============================================================================
namespace
{
    constexpr int editorWidth   = 440;  // referans tasarım ölçüsü
    constexpr int editorHeight  = 360;

    constexpr int knobSize      = 200;  // iki knob yan yana
    constexpr int knobCentreY   = 158;  // diğer modüllerle aynı dikey merkez
}

//==============================================================================
PhlyFilterEditor::PhlyFilterEditor (PhlyFilterProcessor& processorToControl)
    : PhlyEditorBase (processorToControl, editorWidth, editorHeight, JucePlugin_VersionString),
      processor (processorToControl),
      cutoffAttachment (processor.getParameters(), "cutoff", cutoffSlider),
      resonanceAttachment (processor.getParameters(), "resonance", resonanceSlider),
      modeAttachment (*processor.getParameters().getParameter ("mode"),
                      [this] (float value) { applyModeToButtons (value); })
{
    setPresetManager (processorToControl.getPresetManager()); // marka satırında preset çubuğu

    // Fikir üreteci: marka satırının sağında (RND / VARY / miktar).
    {
        auto bar = std::make_unique<phly::ui::RandomBar> (
            processorToControl.getParameters(),
            phly::core::FilterModule::getStaticType(),
            "PhlyFilter");

        randomBar = bar.get();
        setRandomBar (std::move (bar), phly::ui::RandomBar::preferredWidth);
    }

    // Knob sağ tıkları: değer girişi + "Exclude from Random/Vary".
    cutoffSlider.onRightClick = [this]
    {
        return randomBar->showKnobMenu ("cutoff", &cutoffSlider, [this] { cutoffSlider.showValueEntry(); });
    };
    resonanceSlider.onRightClick = [this]
    {
        return randomBar->showKnobMenu ("resonance", &resonanceSlider, [this] { resonanceSlider.showValueEntry(); });
    };

    cutoffSlider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                      juce::MathConstants<float>::pi * 2.75f,
                                      true);
    // Çift tık: parametrenin varsayılanına dön (20 kHz) — SliderAttachment kurar.
    // Gösterim biçimleri modül tanımından gelir (tek doğruluk kaynağı: phly_core).
    const auto& cutoffDescriptor = phly::core::FilterModule::getStaticType().params[phly::core::FilterModule::cutoff];
    cutoffSlider.setValueDisplay (cutoffDescriptor.displayValueFromValue, cutoffDescriptor.displayUnitFromValue);
    cutoffSlider.setTooltip ("Cutoff - corner frequency (hold Shift for fine, right-click to type)");
    contentLayer().addAndMakeVisible (cutoffSlider);

    resonanceSlider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                         juce::MathConstants<float>::pi * 2.75f,
                                         true);
    const auto& resonanceDescriptor = phly::core::FilterModule::getStaticType().params[phly::core::FilterModule::resonance];
    resonanceSlider.setValueDisplay (resonanceDescriptor.displayValueFromValue, resonanceDescriptor.displayUnitFromValue);
    resonanceSlider.setTooltip ("Resonance - emphasis at the corner frequency");
    contentLayer().addAndMakeVisible (resonanceSlider);

    // Mod: tek "choice" parametresi, iki düğme. onClick yalnızca parametreyi
    // işaret eder; düğmelerin görünümü her zaman parametreden geri beslenir
    // (otomasyon ve preset yüklemede de doğru kalır).
    lowPassButton.setButtonText ("LP");
    lowPassButton.setTooltip ("Mode - low-pass (cuts above the corner frequency)");
    lowPassButton.onClick = [this] { modeAttachment.setValueAsCompleteGesture (0.0f); };
    contentLayer().addAndMakeVisible (lowPassButton);

    highPassButton.setButtonText ("HP");
    highPassButton.setTooltip ("Mode - high-pass (cuts below the corner frequency)");
    highPassButton.onClick = [this] { modeAttachment.setValueAsCompleteGesture (1.0f); };
    contentLayer().addAndMakeVisible (highPassButton);

    layoutContent();

    modeAttachment.sendInitialUpdate(); // düğme işaretlerini mevcut modla eşitle
}

PhlyFilterEditor::~PhlyFilterEditor()
{
    // Açık bir değer girişi balonu varsa editörün LookAndFeel'inden ayır
    // (balon kendini asenkron kapatır; sarkan işaretçi kalmasın).
    cutoffSlider.closeValueEntry();
    resonanceSlider.closeValueEntry();
}

//==============================================================================
void PhlyFilterEditor::paintContent (juce::Graphics& g)
{
    // Her knob'un arkasına sıcak parıltı ("lamba ışığı" hissi)
    const auto drawKnobGlow = [&g] (const juce::Rectangle<int>& knobBounds)
    {
        const auto centre = knobBounds.toFloat().getCentre();
        g.setGradientFill (juce::ColourGradient (colAccent.withAlpha (0.08f), centre.x, centre.y - 30.0f,
                                                 colAccent.withAlpha (0.0f),  centre.x, centre.y + 150.0f,
                                                 true));
        g.fillEllipse (centre.x - 150.0f, centre.y - 150.0f, 300.0f, 300.0f);
    };

    drawKnobGlow (cutoffSlider.getBounds());
    drawKnobGlow (resonanceSlider.getBounds());

    // Knob altları: parametre adları
    g.setColour (colTextMuted);
    g.setFont (font (12.0f, true));
    g.drawText ("C U T O F F",       cutoffSlider.getBounds().withY (284).withHeight (18), juce::Justification::centred);
    g.drawText ("R E S O N A N C E", resonanceSlider.getBounds().withY (284).withHeight (18), juce::Justification::centred);
}

//==============================================================================
void PhlyFilterEditor::layoutContent()
{
    // İki knob yan yana: [ CUTOFF ]  [ RESONANCE ]
    cutoffSlider.setBounds (juce::Rectangle<int> (knobSize, knobSize)
                                .withCentre ({ 112, knobCentreY }));
    resonanceSlider.setBounds (juce::Rectangle<int> (knobSize, knobSize)
                                   .withCentre ({ 328, knobCentreY }));

    // Alt şerit: [ LP ]  [ HP ]
    constexpr int rowY    = 314;
    constexpr int toggleH = 26;
    constexpr int toggleW = 56;
    constexpr int gap     = 8;

    constexpr int totalW = toggleW + gap + toggleW;
    constexpr int startX = (editorWidth - totalW) / 2;

    lowPassButton.setBounds (startX, rowY, toggleW, toggleH);
    highPassButton.setBounds (startX + toggleW + gap, rowY, toggleW, toggleH);
}

//==============================================================================
void PhlyFilterEditor::applyModeToButtons (float modeValue)
{
    const auto highPass = modeValue >= 0.5f;
    lowPassButton .setToggleState (! highPass, juce::dontSendNotification);
    highPassButton.setToggleState (highPass,  juce::dontSendNotification);
}
