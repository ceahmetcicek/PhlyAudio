#include "PluginEditor.h"

#include <cmath>

#include "PhlyTheme.h"
#include "PluginProcessor.h"

using namespace phly::ui;

//==============================================================================
namespace
{
    constexpr int editorWidth  = 440;  // referans tasarım ölçüsü
    constexpr int editorHeight = 360;
    constexpr int knobSize     = 236;

    // Seviye göstergesi: dB ölçeği ve hareket davranışı
    constexpr float meterMinDb           = -60.0f;
    constexpr float meterMaxDb           = 6.0f;
    constexpr float meterReleaseDbPerSec = 24.0f; // çubuk düşüş hızı
    constexpr float meterHoldDbPerSec    = 12.0f; // tepe tutucu düşüş hızı
    constexpr int   meterTimerHz         = 30;

    /** "Ø" (polarity) sembolü: kod noktasından üretilir, kaynak kodlamaya bağımlı değildir. */
    juce::String polaritySymbol()
    {
        return juce::String::charToString (static_cast<juce::juce_wchar> (0x00D8));
    }
}

//==============================================================================
PhlyGainEditor::PhlyGainEditor (PhlyGainProcessor& processorToControl)
    : PhlyEditorBase (processorToControl, editorWidth, editorHeight, JucePlugin_VersionString),
      processor (processorToControl),
      gainAttachment (processor.getParameters(), "gain", gainSlider),
      invertAttachment (processor.getParameters(), "invert", invertButton),
      muteAttachment (processor.getParameters(), "mute", muteButton)
{
    setPresetManager (processorToControl.getPresetManager()); // marka satırında preset çubuğu

    // Fikir üreteci: marka satırının sağında (RND / VARY / miktar).
    {
        auto bar = std::make_unique<phly::ui::RandomBar> (
            processorToControl.getParameters(),
            phly::core::GainModule::getStaticType(),
            "PhlyGain");

        randomBar = bar.get();
        setRandomBar (std::move (bar), phly::ui::RandomBar::preferredWidth);
    }

    // Knob sağ tıkları: değer girişi + "Exclude from Random/Vary".
    gainSlider.onRightClick = [this]
    {
        return randomBar->showKnobMenu ("gain", &gainSlider, [this] { gainSlider.showValueEntry(); });
    };

    gainSlider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                    juce::MathConstants<float>::pi * 2.75f,
                                    true);
    // Gösterim biçimi modül tanımından gelir (tek doğruluk kaynağı: phly_core).
    const auto& gainDescriptor = phly::core::GainModule::getStaticType().params[phly::core::GainModule::gain];
    gainSlider.setDoubleClickReturnValue (true, 0.0); // çift tık: 0 dB'ye dön
    gainSlider.setValueDisplay (gainDescriptor.displayValueFromValue, gainDescriptor.displayUnitFromValue);
    gainSlider.setTooltip ("Gain - drag to adjust (hold Shift for fine), right-click to type");
    contentLayer().addAndMakeVisible (gainSlider);

    invertButton.setButtonText (polaritySymbol());   // Ø
    invertButton.setClickingTogglesState (true);
    invertButton.setTooltip ("Polarity Invert - flips the signal polarity");
    contentLayer().addAndMakeVisible (invertButton);

    muteButton.setButtonText ("MUTE");
    muteButton.setClickingTogglesState (true);
    muteButton.setTooltip ("Mute - silences the output");
    contentLayer().addAndMakeVisible (muteButton);

    layoutContent();
    startUiTimer (meterTimerHz);
}

PhlyGainEditor::~PhlyGainEditor()
{
    // Açık bir değer girişi balonu varsa editörün LookAndFeel'inden ayır
    // (balon kendini asenkron kapatır; sarkan işaretçi kalmasın).
    gainSlider.closeValueEntry();
}

//==============================================================================
void PhlyGainEditor::timerTick()
{
    const auto peakDb = juce::Decibels::gainToDecibels (processor.getOutputPeakLevel(), meterMinDb);
    const auto dt     = 1.0f / static_cast<float> (meterTimerHz);

    // Anında yükselir; kontrollü düşer (dB alanında, müzikal his).
    displayDb = juce::jmax (peakDb, displayDb - meterReleaseDbPerSec * dt);
    holdDb    = juce::jmax (displayDb, holdDb - meterHoldDbPerSec * dt);

    // Gereksiz boyamayı önle: sadece anlamlı değişimde yeniden çiz.
    if (std::abs (displayDb - lastPaintedDb) > 0.1f
        || std::abs (holdDb - lastPaintedHoldDb) > 0.1f)
    {
        lastPaintedDb     = displayDb;
        lastPaintedHoldDb = holdDb;
        contentLayer().repaint (meterBounds.expanded (3));
    }
}

//==============================================================================
void PhlyGainEditor::paintContent (juce::Graphics& g)
{
    // Knob'un arkasına sıcak parıltı ("lamba ışığı" hissi)
    const auto knobCentre = gainSlider.getBounds().toFloat().getCentre();
    g.setGradientFill (juce::ColourGradient (colAccent.withAlpha (0.10f), knobCentre.x, knobCentre.y - 40.0f,
                                             colAccent.withAlpha (0.0f),  knobCentre.x, knobCentre.y + 190.0f,
                                             true));
    g.fillEllipse (knobCentre.x - 210.0f, knobCentre.y - 210.0f, 420.0f, 420.0f);

    // Knob altı: parametre adı
    g.setColour (colTextMuted);
    g.setFont (font (12.0f, true));
    g.drawText ("G A I N", 0, 284, editorWidth, 18, juce::Justification::centred);

    // Seviye göstergesi (alt şerit)
    drawMeter (g);
}

//==============================================================================
void PhlyGainEditor::layoutContent()
{
    gainSlider.setBounds (juce::Rectangle<int> (knobSize, knobSize)
                              .withCentre ({ editorWidth / 2, 158 }));

    // Alt şerit: [ Ø ]  [ MUTE ]  [ seviye göstergesi ]
    constexpr int rowY     = 314;
    constexpr int toggleH  = 26;
    constexpr int invertW  = 46;
    constexpr int muteW    = 58;
    constexpr int gapSmall = 8;
    constexpr int gapLarge = 16;
    constexpr int meterW   = 230;
    constexpr int meterH   = 12;

    constexpr int totalW = invertW + gapSmall + muteW + gapLarge + meterW;
    constexpr int startX = (editorWidth - totalW) / 2;

    invertButton.setBounds (startX, rowY, invertW, toggleH);
    muteButton.setBounds (startX + invertW + gapSmall, rowY, muteW, toggleH);

    meterBounds = juce::Rectangle<int> (startX + invertW + gapSmall + muteW + gapLarge,
                                        rowY + (toggleH - meterH) / 2,
                                        meterW, meterH);
}

//==============================================================================
void PhlyGainEditor::drawMeter (juce::Graphics& g)
{
    // İz (boş gösterge)
    g.setColour (colTrack);
    g.fillRoundedRectangle (meterBounds.toFloat(), 3.0f);

    const auto dbToNorm = [] (float db)
    {
        return juce::jlimit (0.0f, 1.0f, juce::jmap (db, meterMinDb, meterMaxDb, 0.0f, 1.0f));
    };

    // Dolgu: Ember gradyanı
    const auto levelNorm = dbToNorm (displayDb);

    if (levelNorm > 0.0f)
    {
        const auto fill = meterBounds.toFloat().withWidth (meterBounds.getWidth() * levelNorm);

        g.setGradientFill (juce::ColourGradient (colAccent,
                                                 static_cast<float> (meterBounds.getX()), 0.0f,
                                                 colAccentBright,
                                                 static_cast<float> (meterBounds.getRight()), 0.0f,
                                                 false));
        g.fillRoundedRectangle (fill, 3.0f);
    }

    // Tepe tutucu (hold): ince beyaz çizgi
    const auto holdNorm = dbToNorm (holdDb);

    if (holdNorm > levelNorm + 0.01f)
    {
        const auto x = juce::jlimit (static_cast<float> (meterBounds.getX()),
                                     static_cast<float> (meterBounds.getRight()) - 2.0f,
                                     static_cast<float> (meterBounds.getX())
                                         + meterBounds.getWidth() * holdNorm - 1.0f);

        g.setColour (juce::Colours::white.withAlpha (0.75f));
        g.fillRect (x, static_cast<float> (meterBounds.getY()) + 1.0f,
                    2.0f, static_cast<float> (meterBounds.getHeight()) - 2.0f);
    }
}
