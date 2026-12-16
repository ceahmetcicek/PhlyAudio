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
    constexpr int rowY[2]  = { 150, 320 };
    constexpr int meterTimerHz = 30;

    // Üst sıra: eşik + zamanlama. Alt sıra: kapanma + çıkış.
    constexpr int knobParams[7]
    {
        phly::core::GateModule::threshold, phly::core::GateModule::range,
        phly::core::GateModule::attack,    phly::core::GateModule::hold,
        phly::core::GateModule::release,   phly::core::GateModule::sidechain,
        phly::core::GateModule::output
    };

    /** Dört sütunlu ızgara; son hücre (alt sağ) kazanç azaltımı göstergesine ayrılır. */
    juce::Point<int> knobCentre (int index)
    {
        constexpr int gridX[4] = { 95, 265, 435, 605 };
        return { gridX[index % 4], rowY[index / 4] };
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
PhlyGateEditor::PhlyGateEditor (PhlyGateProcessor& processorToControl)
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
            phly::core::GateModule::getStaticType(),
            "PhlyGate");

        randomBar = bar.get();
        setRandomBar (std::move (bar), phly::ui::RandomBar::preferredWidth);
    }

    const auto& params = phly::core::GateModule::getStaticType().params;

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

    contentLayer().addAndMakeVisible (reductionMeter);

    layoutContent();
    startUiTimer (meterTimerHz);
}

PhlyGateEditor::~PhlyGateEditor()
{
    for (auto& knob : knobs)
        knob.closeValueEntry();
}

//==============================================================================
void PhlyGateEditor::timerTick()
{
    reductionMeter.update (processor.getGainReductionDb(), 1.0f / (float) meterTimerHz);
}

//==============================================================================
void PhlyGateEditor::paintContent (juce::Graphics& g)
{
    const auto& params = phly::core::GateModule::getStaticType().params;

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

void PhlyGateEditor::layoutContent()
{
    for (int i = 0; i < numKnobs; ++i)
        knobs[(size_t) i].setBounds (juce::Rectangle<int> (knobSize, knobSize).withCentre (knobCentre (i)));

    // Son hücre: GR göstergesi (knob'larla aynı hizada, etiket satırı dahil).
    reductionMeter.setBounds (juce::Rectangle<int> (knobSize, knobSize + 18)
                                  .withCentre (knobCentre (numKnobs).translated (0, 8)));
}
