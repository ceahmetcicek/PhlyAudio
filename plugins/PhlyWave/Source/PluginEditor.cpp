#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

#include "PhlyTheme.h"
#include "PluginProcessor.h"
#include "WaveEngine.h"

using namespace phly::ui;

//==============================================================================
namespace
{
    constexpr int editorWidth  = 1180;  // referans tasarım ölçüsü
    constexpr int editorHeight = 720;

    const juce::Rectangle<int> osc1Panel      { 20,  52, 276, 228 };
    const juce::Rectangle<int> osc2Panel      { 306, 52, 276, 228 };
    const juce::Rectangle<int> filterPanel    { 592, 52, 300, 228 };
    const juce::Rectangle<int> lfoPanel       { 902, 52, 258, 228 };
    const juce::Rectangle<int> filterEnvPanel { 20, 288, 276, 228 };
    const juce::Rectangle<int> ampEnvPanel    { 306, 288, 276, 228 };
    const juce::Rectangle<int> voicePanel     { 592, 288, 300, 228 };
    const juce::Rectangle<int> mixPanel       { 902, 288, 258, 228 };

    const juce::Rectangle<int> scopeBounds    { 20, 524, 1140, 96 };
    const juce::Rectangle<int> keyboardBounds { 20, 628, 1140, 76 };

    constexpr int smallKnob = 68;
    constexpr int bigKnob   = 96;

    /** Parametre tanımı (aralık, varsayılan, metin biçimi) tek kaynaktan. */
    const phly::core::ParamDescriptor* descriptorFor (const juce::String& id)
    {
        for (const auto& descriptor : phly::core::WaveEngine::getParamType().params)
            if (descriptor.id == id)
                return &descriptor;

        return nullptr;
    }

    /** Panel içinde eşit aralıklı hücre (knob'lar için). */
    juce::Rectangle<int> cell (juce::Rectangle<int> panel, int columns, int rows,
                               int column, int row, int knobSize)
    {
        const int innerWidth = panel.getWidth() - 24;
        const int stepX = innerWidth / juce::jmax (1, columns);
        const int x = panel.getX() + 12 + stepX * column + (stepX - knobSize) / 2;

        const int top = panel.getY() + 26;
        const int available = panel.getHeight() - 32;
        const int stepY = available / juce::jmax (1, rows);
        const int y = top + stepY * row + (stepY - knobSize) / 2;

        return { x, y, knobSize, knobSize };
    }

    juce::Rectangle<int> centred (juce::Rectangle<int> panel, int y, int size)
    {
        return { panel.getCentreX() - size / 2, y, size, size };
    }
}

//==============================================================================
// ScopeDisplay
//==============================================================================
PhlyWaveEditor::ScopeDisplay::ScopeDisplay (phly::core::SpectrumTap& tapToRead)
    : tap (tapToRead),
      scratch (static_cast<size_t> (phly::core::SpectrumTap::capacity), 0.0f),
      history (static_cast<size_t> (historySize), 0.0f)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

void PhlyWaveEditor::ScopeDisplay::timerCallback()
{
    const int numRead = tap.pull (scratch.data(), static_cast<int> (scratch.size()));

    if (numRead <= 0)
        return;

    if (numRead >= historySize)
    {
        std::copy (scratch.end() - historySize, scratch.end(), history.begin());
    }
    else
    {
        std::rotate (history.begin(), history.begin() + numRead, history.end());
        std::copy (scratch.begin(), scratch.begin() + numRead, history.end() - numRead);
    }

    repaint();
}

void PhlyWaveEditor::ScopeDisplay::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    // Islak cam ekran: Carbon zemin hafifçe koyulaştırılmış.
    g.setColour (juce::Colour (0xff14161b));
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);

    const auto plot = bounds.reduced (14.0f, 8.0f);
    const auto centreY = plot.getCentreY();

    g.setColour (juce::Colours::white.withAlpha (0.045f));

    for (int i = 1; i < 8; ++i)
    {
        const auto x = plot.getX() + plot.getWidth() * static_cast<float> (i) / 8.0f;
        g.drawLine (x, plot.getY(), x, plot.getBottom(), 1.0f);
    }

    g.drawLine (plot.getX(), centreY, plot.getRight(), centreY, 1.0f);

    // Kararlı görüntü için yükselen sıfır geçişinden başla.
    int startIndex = 0;

    for (int i = 1; i < historySize / 3; ++i)
    {
        if (history[static_cast<size_t> (i - 1)] <= 0.0f && history[static_cast<size_t> (i)] > 0.0f)
        {
            startIndex = i;
            break;
        }
    }

    const int count = historySize - startIndex;

    if (count < 2)
        return;

    const int stride = juce::jmax (1, count / 1400);
    const auto amplitudeScale = plot.getHeight() * 0.44f;

    juce::Path path;

    for (int i = 0; i < count; i += stride)
    {
        const auto x = plot.getX() + plot.getWidth() * static_cast<float> (i)
                                             / static_cast<float> (count - 1);
        const auto y = centreY - juce::jlimit (-1.0f, 1.0f, history[static_cast<size_t> (startIndex + i)])
                                      * amplitudeScale;

        if (i == 0)
            path.startNewSubPath (x, y);
        else
            path.lineTo (x, y);
    }

    g.setColour (colAccent.withAlpha (0.14f));
    g.strokePath (path, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (colAccent);
    g.strokePath (path, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

//==============================================================================
PhlyWaveEditor::PhlyWaveEditor (PhlyWaveProcessor& processorToControl)
    : PhlyEditorBase (processorToControl, editorWidth, editorHeight, JucePlugin_VersionString),
      processor (processorToControl),
      scope (processorToControl.getScopeTap()),
      keyboard (processorToControl.getKeyboardState(), juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setPresetManager (processorToControl.getPresetManager()); // marka satırında preset çubuğu

    // Fikir üreteci: marka satırının sağında (RND / VARY / miktar).
    {
        auto bar = std::make_unique<phly::ui::RandomBar> (
            processorToControl.getParameters(),
            phly::core::WaveEngine::getParamType(),
            "PhlyWave");

        randomBar = bar.get();
        setRandomBar (std::move (bar), phly::ui::RandomBar::preferredWidth);
    }

    contentLayer().addAndMakeVisible (scope);

    keyboard.setAvailableRange (36, 96); // C2 ... C7 (5 oktav)
    keyboard.setKeyWidth (30.0f);
    keyboard.setOctaveForMiddleC (4);
    keyboard.setKeyPressBaseOctave (4);
    keyboard.setScrollButtonsVisible (false);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffd9d5cc));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff14161a));
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0x33000000));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, colAccent.withAlpha (0.18f));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, colAccent.withAlpha (0.55f));
    keyboard.setColour (juce::MidiKeyboardComponent::textLabelColourId, juce::Colour (0x66000000));
    keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::black.withAlpha (0.4f));
    keyboard.setColour (juce::KeyboardComponentBase::upDownButtonBackgroundColourId, colControlFill);
    contentLayer().addAndMakeVisible (keyboard);

    layoutContent();
}

PhlyWaveEditor::~PhlyWaveEditor()
{
    // Açık bir değer girişi balonu varsa editörün LookAndFeel'inden ayır
    // (balon kendini asenkron kapatır; sarkan işaretçi kalmasın).
    for (auto& knob : knobs)
        knob->closeValueEntry();
}

//==============================================================================
PhlyKnob* PhlyWaveEditor::addKnob (const juce::String& paramId, juce::Rectangle<int> bounds)
{
    const auto* descriptor = descriptorFor (paramId);

    auto knob = std::make_unique<PhlyKnob>();

    knob->setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                               juce::MathConstants<float>::pi * 2.75f,
                               true);

    if (descriptor != nullptr)
    {
        knob->setValueDisplay (descriptor->displayValueFromValue, descriptor->displayUnitFromValue);
        knob->setDoubleClickReturnValue (true, (double) descriptor->defaultValue);
        knob->setTooltip (descriptor->name
                          + juce::String (" - drag to adjust (hold Shift for fine), right-click to type"));

        if (descriptor->bipolar)
            knob->setArcOrigin (0.0);

        knobLabels.push_back ({ bounds, descriptor->name });
    }

    auto* raw = knob.get();

    // Sağ tık: değer girişi + "Exclude from Random/Vary".
    knob->onRightClick = [this, paramId, raw]
    {
        if (randomBar == nullptr)
            return false;

        return randomBar->showKnobMenu (paramId, raw, [raw] { raw->showValueEntry(); });
    };

    knob->setBounds (bounds);
    contentLayer().addAndMakeVisible (*knob);

    knobAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.getParameters(), paramId, *knob));

    knobs.push_back (std::move (knob));
    return raw;
}

void PhlyWaveEditor::addChoice (const juce::String& paramId, juce::Rectangle<int> bounds,
                                const juce::StringArray& choices)
{
    auto box = std::make_unique<juce::ComboBox>();

    box->addItemList (choices, 1);
    box->setJustificationType (juce::Justification::centred);
    box->setColour (juce::ComboBox::backgroundColourId, colControlFill);
    box->setColour (juce::ComboBox::textColourId, colText);
    box->setColour (juce::ComboBox::outlineColourId, colControlBorder);
    box->setColour (juce::ComboBox::arrowColourId, colTextMuted);
    box->setBounds (bounds);

    contentLayer().addAndMakeVisible (*box);

    choiceAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.getParameters(), paramId, *box));

    choiceBoxes.push_back (std::move (box));
}

//==============================================================================
void PhlyWaveEditor::paintPanel (juce::Graphics& g, juce::Rectangle<int> bounds,
                                 const juce::String& title) const
{
    const auto area = bounds.toFloat();

    g.setColour (juce::Colour (0xff191b20));
    g.fillRoundedRectangle (area, 8.0f);

    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawRoundedRectangle (area.reduced (0.5f), 8.0f, 1.0f);

    g.setColour (colTextMuted);
    g.setFont (font (10.5f, true));
    g.drawText (title, bounds.getX() + 10, bounds.getY() + 6, bounds.getWidth() - 20, 14,
                juce::Justification::centredLeft);

    // Knob altı etiketler: hangi knob'un ne olduğu panel içinde okunur.
    g.setFont (font (9.5f));
    g.setColour (colTextMuted.withAlpha (0.85f));

    for (const auto& [knobBounds, label] : knobLabels)
        if (bounds.contains (knobBounds.getCentre()))
            g.drawText (label,
                        knobBounds.getX() - 14, knobBounds.getBottom() + 1,
                        knobBounds.getWidth() + 28, 12,
                        juce::Justification::centred);
}

void PhlyWaveEditor::paintContent (juce::Graphics& g)
{
    paintPanel (g, osc1Panel, "OSC 1  ·  WAVETABLE");
    paintPanel (g, osc2Panel, "OSC 2  ·  WAVETABLE");
    paintPanel (g, filterPanel, "FILTER");
    paintPanel (g, filterEnvPanel, "FILTER ENV");
    paintPanel (g, ampEnvPanel, "AMP ENV");
    paintPanel (g, lfoPanel, "LFO");
    paintPanel (g, voicePanel, "VOICE");
    paintPanel (g, mixPanel, "MIX / OUT");
}

//==============================================================================
void PhlyWaveEditor::layoutContent()
{
    //--- OSC 1 / OSC 2 -----------------------------------------------------
    for (const auto& panel : { osc1Panel, osc2Panel })
    {
        const bool first = panel.getX() == osc1Panel.getX();
        const auto prefix = first ? "osc1" : "osc2";

        addKnob (prefix + juce::String ("Position"),
                 centred (panel, panel.getY() + 26, bigKnob));

        const auto rowY = panel.getY() + 140;

        addKnob (prefix + juce::String ("Octave"), { panel.getX() + 12, rowY, smallKnob, smallKnob });
        addKnob (prefix + juce::String ("Fine"),   { panel.getX() + 104, rowY, smallKnob, smallKnob });
        addKnob (prefix + juce::String ("Level"),  { panel.getX() + 196, rowY, smallKnob, smallKnob });
    }

    //--- FILTER ------------------------------------------------------------
    {
        const auto filterKnobX = [] (int column) { return filterPanel.getX() + 24 + column * 92; };

        addKnob ("cutoff",          { filterKnobX (0), 82, smallKnob, smallKnob });
        addKnob ("resonance",       { filterKnobX (1), 82, smallKnob, smallKnob });
        addKnob ("filterEnvAmount", { filterKnobX (2), 82, smallKnob, smallKnob });
        addKnob ("filterDrive",     { filterKnobX (0), 168, smallKnob, smallKnob });
        addKnob ("filterKeyTrack",  { filterKnobX (1), 168, smallKnob, smallKnob });
        addKnob ("filterVelocity",  { filterKnobX (2), 168, smallKnob, smallKnob });

        addChoice ("filterMode", { filterPanel.getX() + 24, filterPanel.getBottom() - 28, 252, 22 },
                   phly::core::WaveEngine::getFilterModeChoices());
    }

    //--- FILTER ENV / AMP ENV ----------------------------------------------
    {
        const juce::StringArray envelopeParams { "Attack", "Decay", "Sustain", "Release" };

        for (int i = 0; i < envelopeParams.size(); ++i)
        {
            const auto target = cell (filterEnvPanel, 2, 2, i % 2, i / 2, smallKnob);
            addKnob ("filter" + envelopeParams[i], target);

            const auto ampTarget = cell (ampEnvPanel, 2, 2, i % 2, i / 2, smallKnob);
            addKnob ("amp" + envelopeParams[i], ampTarget);
        }
    }

    //--- LFO ---------------------------------------------------------------
    {
        addChoice ("lfoWave", { lfoPanel.getX() + 12, lfoPanel.getY() + 26, lfoPanel.getWidth() - 24, 22 },
                   phly::core::WaveEngine::getLfoWaveChoices());

        const auto lfoKnobX = [] (int column) { return lfoPanel.getX() + 55 + column * 80; };

        addKnob ("lfoRate",       { lfoKnobX (0), 116, smallKnob, smallKnob });
        addKnob ("lfoToCutoff",   { lfoKnobX (1), 116, smallKnob, smallKnob });
        addKnob ("lfoToPitch",    { lfoKnobX (0), 196, smallKnob, smallKnob });
        addKnob ("lfoToPosition", { lfoKnobX (1), 196, smallKnob, smallKnob });
    }

    //--- VOICE -------------------------------------------------------------
    addKnob ("glide",        cell (voicePanel, 2, 2, 0, 0, smallKnob));
    addKnob ("unisonCount",  cell (voicePanel, 2, 2, 1, 0, smallKnob));
    addKnob ("unisonDetune", cell (voicePanel, 2, 2, 0, 1, smallKnob));
    addKnob ("stereoSpread", cell (voicePanel, 2, 2, 1, 1, smallKnob));

    //--- MIX / OUT ---------------------------------------------------------
    addKnob ("subLevel",   { mixPanel.getX() + 24, mixPanel.getY() + 40, smallKnob, smallKnob });
    addKnob ("noiseLevel", { mixPanel.getX() + 166, mixPanel.getY() + 40, smallKnob, smallKnob });
    addKnob ("output", centred (mixPanel, mixPanel.getY() + 116, bigKnob));

    scope.setBounds (scopeBounds);
    keyboard.setBounds (keyboardBounds);
}
