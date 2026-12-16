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
    constexpr int columns = 4;
    constexpr int rowY[2] = { 150, 320 };
    constexpr int gridX[columns] = { 95, 265, 435, 605 };
    constexpr int meterTimerHz = 30;

    // Parametre sırası modül tanımıyla birebir aynı olmalı (kontrat testi).
    // Listen bir Toggle'dır; knob değil, düğme olarak çizilir.
    constexpr int knobParams[6]
    {
        phly::core::DeEsserModule::frequency, phly::core::DeEsserModule::threshold,
        phly::core::DeEsserModule::range,     phly::core::DeEsserModule::attack,
        phly::core::DeEsserModule::release,   phly::core::DeEsserModule::output
    };

    /** Dört sütunlu ızgara; alt sıranın son iki hücresi Listen ve GR göstergesine ayrılır. */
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
PhlyDeEsserEditor::PhlyDeEsserEditor (PhlyDeEsserProcessor& processorToControl)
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
            phly::core::DeEsserModule::getStaticType(),
            "PhlyDeEsser");

        randomBar = bar.get();
        setRandomBar (std::move (bar), phly::ui::RandomBar::preferredWidth);
    }

    const auto& params = phly::core::DeEsserModule::getStaticType().params;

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

    listenButton.setClickingTogglesState (true);
    listenButton.setTooltip ("Listen - solo the high band being reduced");
    contentLayer().addAndMakeVisible (listenButton);

    listenAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.getParameters(), "listen", listenButton);

    contentLayer().addAndMakeVisible (reductionMeter);

    layoutContent();
    startUiTimer (meterTimerHz);
}

PhlyDeEsserEditor::~PhlyDeEsserEditor()
{
    for (auto& knob : knobs)
        knob.closeValueEntry();

}

//==============================================================================
void PhlyDeEsserEditor::timerTick()
{
    reductionMeter.update (processor.getGainReductionDb(), 1.0f / (float) meterTimerHz);
}

//==============================================================================
void PhlyDeEsserEditor::paintContent (juce::Graphics& g)
{
    const auto& params = phly::core::DeEsserModule::getStaticType().params;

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

void PhlyDeEsserEditor::layoutContent()
{
    for (int i = 0; i < numKnobs; ++i)
        knobs[(size_t) i].setBounds (juce::Rectangle<int> (knobSize, knobSize).withCentre (knobCentre (i)));

    // Yedinci hücre (alt sıra, üçüncü sütun): Listen düğmesi.
    constexpr int buttonWidth = 128;
    constexpr int buttonHeight = 34;
    listenButton.setBounds (juce::Rectangle<int> (buttonWidth, buttonHeight)
                                .withCentre (knobCentre (numKnobs)));

    // Sekizinci hücre (alt sağ): GR göstergesi.
    reductionMeter.setBounds (juce::Rectangle<int> (knobSize, knobSize + 18)
                                  .withCentre (knobCentre (numKnobs + 1).translated (0, 8)));

}
