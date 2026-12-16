#include "PluginEditor.h"

#include "PhlyTheme.h"
#include "PluginProcessor.h"

using namespace phly::ui;

//==============================================================================
namespace
{
    constexpr int editorWidth  = 700;
    constexpr int editorHeight = 450;

    constexpr int knobSize = 132;
    constexpr int columns = 3;
    constexpr int rowY[2] = { 145, 295 };
    constexpr int gridX[columns] = { 145, 350, 555 };

    // Parametre sırası modül tanımıyla birebir aynı olmalı (kontrat testi).
    constexpr int knobParams[6]
    {
        phly::core::ConvolveModule::mix,      phly::core::ConvolveModule::predelay,
        phly::core::ConvolveModule::lowCut,   phly::core::ConvolveModule::highCut,
        phly::core::ConvolveModule::width,    phly::core::ConvolveModule::output
    };

    /** Üç sütunlu ızgara; alt şerit IR dosyası içindir. */
    juce::Point<int> knobCentre (int index)
    {
        return { gridX[index % columns], rowY[index / columns] };
    }

    /** Harf aralıklı etiket: "Threshold" -> "T H R E S H O L D". */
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
PhlyConvolveEditor::PhlyConvolveEditor (PhlyConvolveProcessor& processorToControl)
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
            phly::core::ConvolveModule::getStaticType(),
            "PhlyConvolve");

        randomBar = bar.get();
        setRandomBar (std::move (bar), phly::ui::RandomBar::preferredWidth);
    }

    const auto& params = phly::core::ConvolveModule::getStaticType().params;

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

    const auto standalone = processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone;

    loadButton.setButtonText ("LOAD IR");
    loadButton.setTooltip ("Load a custom impulse response (WAV/AIFF/FLAC)");
    loadButton.onClick = [this] { chooseIrFile(); };
    loadButton.setVisible (standalone);
    contentLayer().addAndMakeVisible (loadButton);

    clearButton.setButtonText ("CLEAR");
    clearButton.setTooltip ("Return to the built-in Studio Room IR");
    clearButton.onClick = [this] { processor.clearCustomIr(); updateIrLabel(); };
    clearButton.setVisible (standalone);
    contentLayer().addAndMakeVisible (clearButton);

    irLabel.setColour (juce::Label::textColourId, colTextMuted);
    irLabel.setFont (font (11.0f, true));
    irLabel.setVisible (standalone);
    contentLayer().addAndMakeVisible (irLabel);
    updateIrLabel();

    layoutContent();

}

PhlyConvolveEditor::~PhlyConvolveEditor()
{
    for (auto& knob : knobs)
        knob.closeValueEntry();

    fileChooser.reset();

}

//==============================================================================
void PhlyConvolveEditor::paintContent (juce::Graphics& g)
{
    const auto& params = phly::core::ConvolveModule::getStaticType().params;

    for (int i = 0; i < numKnobs; ++i)
    {
        const auto bounds = knobs[(size_t) i].getBounds();
        const auto centre = bounds.toFloat().getCentre();

        // "Lamba ışığı": knob ardında sıcak parıltı (marka dili).
        g.setGradientFill (juce::ColourGradient (colAccent.withAlpha (0.07f), centre.x, centre.y - 22.0f,
                                                 colAccent.withAlpha (0.0f),  centre.x, centre.y + 100.0f,
                                                 true));
        g.fillEllipse (centre.x - 100.0f, centre.y - 100.0f, 200.0f, 200.0f);

        // Knob altı: parametre adı.
        g.setColour (colTextMuted);
        g.setFont (font (12.0f, true));
        g.drawText (letterSpaced (params[(size_t) knobParams[i]].name),
                    bounds.withY (bounds.getBottom() - 2).withHeight (18).expanded (16, 0),
                    juce::Justification::centred);
    }

}

void PhlyConvolveEditor::layoutContent()
{
    for (int i = 0; i < numKnobs; ++i)
        knobs[(size_t) i].setBounds (juce::Rectangle<int> (knobSize, knobSize).withCentre (knobCentre (i)));

    loadButton.setBounds (350, 400, 100, 26);
    clearButton.setBounds (462, 400, 90, 26);
    irLabel.setBounds (62, 400, 280, 26);

}
