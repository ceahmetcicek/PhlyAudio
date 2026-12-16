#include "MotionInspector.h"

#include <cmath>
#include <utility>

#include "MotionState.h"
#include "PhlyTheme.h"
#include "PluginProcessor.h"

using namespace phly::ui;

//==============================================================================
namespace
{
    constexpr int inspectorWidth = 360;
    constexpr int knobSize = 72;
    constexpr int knobLabelHeight = 14;

    juce::String divisionName (phly::core::SyncDivision division)
    {
        return phlynest::motion::divisionToString (division);
    }

    void styleCaption (juce::Label& label, const juce::String& text)
    {
        label.setText (text, juce::dontSendNotification);
        label.setFont (font (9.5f, true));
        label.setColour (juce::Label::textColourId, colTextMuted);
        label.setJustificationType (juce::Justification::centredLeft);
    }
}

//==============================================================================
MotionInspector::MotionInspector (PhlyNestProcessor& processorToControl, int sourceIdToInspect)
    : processor (processorToControl), sourceId (sourceIdToInspect)
{
    setSize (inspectorWidth, sourceId >= 1 && sourceId <= phly::core::numLfos ? 236 : 262);

    titleLabel.setFont (font (15.0f, true));
    titleLabel.setColour (juce::Label::textColourId, colText);
    titleLabel.setJustificationType (juce::Justification::centredLeft);
    titleLabel.setText ("MOTION  /  " + phly::core::sourceName (sourceId), juce::dontSendNotification);
    addAndMakeVisible (titleLabel);

    closeButton.setTooltip ("Close settings");
    closeButton.onClick = [this]
    {
        if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
            box->dismiss();
    };
    addAndMakeVisible (closeButton);

    styleCaption (shapeCaption, "SHAPE");
    styleCaption (divisionCaption, "DIVISION");
    styleCaption (bandCaption, "BAND INPUT");

    hintLabel.setFont (font (10.0f));
    hintLabel.setColour (juce::Label::textColourId, colTextMuted.withAlpha (0.8f));
    hintLabel.setJustificationType (juce::Justification::centredLeft);
    hintLabel.setText ("Drag the chip onto a knob to route; settings are saved with the project.",
                       juce::dontSendNotification);
    addAndMakeVisible (hintLabel);

    for (auto* label : { &shapeCaption, &divisionCaption, &bandCaption })
        addAndMakeVisible (*label);

    if (sourceId >= 1 && sourceId <= phly::core::numLfos)
        buildLfoControls();
    else if (sourceId == phly::core::envelopeSourceId)
        buildEnvelopeControls();
    else
        jassertfalse;

    refreshFromState();
    startTimerHz (6);
}

MotionInspector::~MotionInspector()
{
    stopTimer();
    endGesture();
}

//==============================================================================
void MotionInspector::configureKnob (PhlyKnob& knob, const juce::String& label,
                                     double minValue, double maxValue, double skew,
                                     std::function<juce::String (float)> formatter,
                                     juce::String unit)
{
    knob.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                              juce::MathConstants<float>::pi * 2.75f, true);

    juce::NormalisableRange<double> range (minValue, maxValue);

    if (skew > 0.0)
    {
        range.skew = skew;
        range.symmetricSkew = false;
    }

    knob.setNormalisableRange (range);
    knob.setValueDisplay (std::move (formatter), std::move (unit));
    knob.setTooltip (label);
    knob.onDragStart = [this] { beginGesture(); };
    knob.onDragEnd = [this] { endGesture(); };
    knob.onValueChange = [this]
    {
        if (! updating)
            applyFromControls();
    };

    addAndMakeVisible (knob);
    addKnobLabel (knob, label);
}

void MotionInspector::addKnobLabel (PhlyKnob& knob, juce::String text)
{
    if (numKnobLabels < (int) knobLabels.size())
        knobLabels[(size_t) numKnobLabels++] = { &knob, std::move (text) };
}

void MotionInspector::buildLfoControls()
{
    shapeBox.addItem ("Sine", 1);
    shapeBox.addItem ("Triangle", 2);
    shapeBox.addItem ("Saw Up", 3);
    shapeBox.addItem ("Saw Down", 4);
    shapeBox.addItem ("Square", 5);
    shapeBox.addItem ("Sample & Hold", 6);
    shapeBox.setColour (juce::ComboBox::backgroundColourId, colControlFill);
    shapeBox.setColour (juce::ComboBox::textColourId, colText);
    shapeBox.setColour (juce::ComboBox::outlineColourId, colControlBorder);
    shapeBox.onChange = [this]
    {
        if (! updating)
            applyFromControls();
    };
    addAndMakeVisible (shapeBox);

    syncButton.setClickingTogglesState (true);
    syncButton.setTooltip ("Tempo-sync the LFO rate");
    syncButton.onClick = [this]
    {
        if (! updating)
            applyFromControls();
    };
    addAndMakeVisible (syncButton);

    // Enum sırası MOTION ağacında kalıcıdır; ID = enum + 1.
    for (int i = 0; i <= (int) phly::core::SyncDivision::sixteenthTriplet; ++i)
        divisionBox.addItem (divisionName ((phly::core::SyncDivision) i), i + 1);

    divisionBox.setColour (juce::ComboBox::backgroundColourId, colControlFill);
    divisionBox.setColour (juce::ComboBox::textColourId, colText);
    divisionBox.setColour (juce::ComboBox::outlineColourId, colControlBorder);
    divisionBox.onChange = [this]
    {
        if (! updating)
            applyFromControls();
    };
    addAndMakeVisible (divisionBox);

    configureKnob (rateKnob, "RATE", 0.01, 20.0, 0.32,
                   [] (float v) { return juce::String (v, v < 10.0f ? 2 : 1); },
                   "Hz");
    rateKnob.setDoubleClickReturnValue (true, 0.5);

    configureKnob (phaseKnob, "PHASE", 0.0, 1.0, 0.0,
                   [] (float v) { return juce::String (juce::roundToInt (v * 360.0f)); },
                   juce::String::charToString ((juce::juce_wchar) 0x00b0));
    phaseKnob.setDoubleClickReturnValue (true, 0.0);

    configureKnob (fadeKnob, "FADE IN", 0.0, 5.0, 0.0,
                   [] (float v) { return juce::String (v, v < 0.1f ? 2 : 1); },
                   "s");
    fadeKnob.setDoubleClickReturnValue (true, 0.0);

    bipolarButton.setClickingTogglesState (true);
    bipolarButton.setTooltip ("Bipolar (-1..+1) or unipolar (0..1) output");
    bipolarButton.onClick = [this]
    {
        if (! updating)
            applyFromControls();
    };
    addAndMakeVisible (bipolarButton);
}

void MotionInspector::buildEnvelopeControls()
{
    bandCaption.setText ("BAND INPUT", juce::dontSendNotification);
    addAndMakeVisible (bandBox);

    bandBox.setColour (juce::ComboBox::backgroundColourId, colControlFill);
    bandBox.setColour (juce::ComboBox::textColourId, colText);
    bandBox.setColour (juce::ComboBox::outlineColourId, colControlBorder);
    bandBox.onChange = [this]
    {
        if (! updating)
            applyFromControls();
    };

    configureKnob (attackKnob, "ATTACK", 0.1, 200.0, 0.32,
                   [] (float v) { return juce::String (v, v < 10.0f ? 2 : 1); },
                   "ms");
    attackKnob.setDoubleClickReturnValue (true, 10.0);

    configureKnob (releaseKnob, "RELEASE", 1.0, 2000.0, 0.32,
                   [] (float v) { return juce::String (v, 0); },
                   "ms");
    releaseKnob.setDoubleClickReturnValue (true, 200.0);

    configureKnob (sensitivityKnob, "SENSITIVITY", -24.0, 24.0, 0.0,
                   [] (float v)
                   {
                       return (v > 0.0f ? "+" : "") + juce::String (v, 1);
                   },
                   "dB");
    sensitivityKnob.setDoubleClickReturnValue (true, 0.0);

    configureKnob (gainKnob, "GAIN", 0.0, 4.0, 0.0,
                   [] (float v) { return juce::String (v, 2); },
                   "x");
    gainKnob.setDoubleClickReturnValue (true, 1.0);
}

//==============================================================================
phly::core::ModulationState MotionInspector::readState() const
{
    return processor.getMotionState();
}

void MotionInspector::writeState (const phly::core::ModulationState& state)
{
    processor.setMotionState (state);
    lastMotionVersion = processor.getMotionVersion();
}

void MotionInspector::applyFromControls()
{
    auto state = readState();

    if (sourceId >= 1 && sourceId <= phly::core::numLfos)
    {
        auto& lfo = state.lfos[(size_t) (sourceId - 1)];

        const int shapeId = juce::jlimit (1, 6, shapeBox.getSelectedId());
        lfo.shape = (phly::core::LfoShape) (shapeId - 1);
        lfo.sync = syncButton.getToggleState();
        const int divisionId = juce::jlimit (1, (int) phly::core::SyncDivision::sixteenthTriplet + 1,
                                             divisionBox.getSelectedId());
        lfo.division = (phly::core::SyncDivision) (divisionId - 1);
        lfo.rateHz = (float) rateKnob.getValue();
        lfo.phase = (float) phaseKnob.getValue();
        lfo.fadeInSeconds = (float) fadeKnob.getValue();
        lfo.bipolar = bipolarButton.getToggleState();
    }
    else if (sourceId == phly::core::envelopeSourceId)
    {
        auto& envelope = state.envelope;

        const int bandId = bandBox.getSelectedId();

        if (bandId == 1)
            envelope.bandUid = 0;
        else if (bandId >= 2 && bandId <= processor.getNumBands() + 1)
            envelope.bandUid = processor.getBandUid (bandId - 2);
        // bandId == 1000: hedef bant silinmiş; eski uid'yi koru (route gibi
        // undo ile geri gelebilir).

        envelope.attackMs = (float) attackKnob.getValue();
        envelope.releaseMs = (float) releaseKnob.getValue();
        envelope.sensitivityDb = (float) sensitivityKnob.getValue();
        envelope.gain = (float) gainKnob.getValue();
    }

    writeState (state);
}

void MotionInspector::refreshFromState()
{
    const juce::ScopedValueSetter<bool> guard (updating, true);
    const auto state = readState();

    if (sourceId >= 1 && sourceId <= phly::core::numLfos)
    {
        const auto& lfo = state.lfos[(size_t) (sourceId - 1)];

        shapeBox.setSelectedId ((int) lfo.shape + 1, juce::dontSendNotification);

        const int divisionId = juce::jlimit (1, (int) phly::core::SyncDivision::sixteenthTriplet + 1,
                                             (int) lfo.division + 1);
        divisionBox.setSelectedId (divisionId, juce::dontSendNotification);
        syncButton.setToggleState (lfo.sync, juce::dontSendNotification);
        rateKnob.setValue ((double) lfo.rateHz, juce::dontSendNotification);
        phaseKnob.setValue ((double) lfo.phase, juce::dontSendNotification);
        fadeKnob.setValue ((double) lfo.fadeInSeconds, juce::dontSendNotification);
        bipolarButton.setToggleState (lfo.bipolar, juce::dontSendNotification);

        rateKnob.setEnabled (! lfo.sync);
        rateKnob.setAlpha (lfo.sync ? 0.4f : 1.0f);
        divisionBox.setEnabled (lfo.sync);
        divisionBox.setAlpha (lfo.sync ? 1.0f : 0.4f);
    }
    else if (sourceId == phly::core::envelopeSourceId)
    {
        const auto& envelope = state.envelope;

        bandBox.clear (juce::dontSendNotification);
        bandBox.addItem ("GLOBAL (rack input)", 1);

        bool foundBand = false;
        int selectedId = 1;

        for (int b = 0; b < processor.getNumBands(); ++b)
        {
            const int id = b + 2;
            bandBox.addItem ("BAND " + juce::String (b + 1), id);

            if (processor.getBandUid (b) == envelope.bandUid)
            {
                foundBand = true;
                selectedId = id;
            }
        }

        if (envelope.bandUid != 0 && ! foundBand)
        {
            bandBox.addItem ("BAND (missing)", 1000);
            selectedId = 1000;
        }

        bandBox.setSelectedId (selectedId, juce::dontSendNotification);
        attackKnob.setValue ((double) envelope.attackMs, juce::dontSendNotification);
        releaseKnob.setValue ((double) envelope.releaseMs, juce::dontSendNotification);
        sensitivityKnob.setValue ((double) envelope.sensitivityDb, juce::dontSendNotification);
        gainKnob.setValue ((double) envelope.gain, juce::dontSendNotification);
    }

    lastMotionVersion = processor.getMotionVersion();
    resized();
    repaint();
}

void MotionInspector::beginGesture()
{
    if (gestureActive)
        return;

    processor.beginEditGesture();
    gestureActive = true;
}

void MotionInspector::endGesture()
{
    if (! gestureActive)
        return;

    processor.endEditGesture();
    gestureActive = false;
}

void MotionInspector::timerCallback()
{
    // Undo/preset gibi dış değişiklikler açık inspector'ı tazeler. Kendi
    // sürükleme jestimiz sürerken knob değerlerine dokunma.
    if (! gestureActive && processor.getMotionVersion() != lastMotionVersion)
        refreshFromState();
}

//==============================================================================
void MotionInspector::paint (juce::Graphics& g)
{
    // CallOutBox zemini çizer; içerik yalnızca ayırıcı ve etiketleri ekler.
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.fillRect (getLocalBounds().reduced (12, 0).getX(),
                titleLabel.getBottom() + 2,
                getWidth() - 24, 1);

    g.setColour (colTextMuted);
    g.setFont (font (9.5f, true));

    for (int i = 0; i < numKnobLabels; ++i)
    {
        const auto& entry = knobLabels[(size_t) i];

        if (entry.knob == nullptr)
            continue;

        g.drawText (entry.text,
                    juce::Rectangle<int> (entry.knob->getX() - 12,
                                          entry.knob->getBottom() + 1,
                                          entry.knob->getWidth() + 24,
                                          knobLabelHeight),
                    juce::Justification::centred);
    }
}

void MotionInspector::resized()
{
    auto area = getLocalBounds().reduced (12, 8);

    auto title = area.removeFromTop (24);
    closeButton.setBounds (title.removeFromRight (24).reduced (2));
    titleLabel.setBounds (title);
    area.removeFromTop (5);

    if (sourceId >= 1 && sourceId <= phly::core::numLfos)
    {
        auto shapeRow = area.removeFromTop (26);
        shapeCaption.setBounds (shapeRow.removeFromLeft (52));
        shapeBox.setBounds (shapeRow.removeFromLeft (150));

        area.removeFromTop (4);

        auto syncRow = area.removeFromTop (26);
        syncButton.setBounds (syncRow.removeFromLeft (70).reduced (0, 1));
        syncRow.removeFromLeft (10);
        divisionCaption.setBounds (syncRow.removeFromLeft (60));
        divisionBox.setBounds (syncRow.removeFromLeft (90));

        area.removeFromTop (7);

        auto knobRow = area.removeFromTop (knobSize + knobLabelHeight + 2);
        const int cellWidth = knobRow.getWidth() / 3;

        for (auto* knob : { &rateKnob, &phaseKnob, &fadeKnob })
        {
            const auto cell = knobRow.removeFromLeft (cellWidth);
            const auto knobArea = cell.withTrimmedBottom (knobLabelHeight);
            const int size = juce::jmin (knobSize, knobArea.getWidth(), knobArea.getHeight());
            knob->setBounds (juce::Rectangle<int> (size, size).withCentre (knobArea.getCentre()));
        }

        bipolarButton.setBounds (area.removeFromTop (24).withSizeKeepingCentre (110, 22));
    }
    else if (sourceId == phly::core::envelopeSourceId)
    {
        auto bandRow = area.removeFromTop (26);
        bandCaption.setBounds (bandRow.removeFromLeft (80));
        bandBox.setBounds (bandRow.removeFromLeft (160));

        area.removeFromTop (7);

        auto knobRows = area.removeFromTop (2 * (knobSize + knobLabelHeight + 2));
        auto firstRow = knobRows.removeFromTop (knobRows.getHeight() / 2);
        auto secondRow = knobRows;

        auto layoutKnob = [] (PhlyKnob& knob, juce::Rectangle<int> cell)
        {
            const auto knobArea = cell.withTrimmedBottom (knobLabelHeight);
            const int size = juce::jmin (knobSize, knobArea.getWidth(), knobArea.getHeight());
            knob.setBounds (juce::Rectangle<int> (size, size).withCentre (knobArea.getCentre()));
        };

        const int cellWidth = firstRow.getWidth() / 2;
        layoutKnob (attackKnob, firstRow.removeFromLeft (cellWidth));
        layoutKnob (releaseKnob, firstRow);
        layoutKnob (sensitivityKnob, secondRow.removeFromLeft (cellWidth));
        layoutKnob (gainKnob, secondRow);
    }

    hintLabel.setBounds (getLocalBounds().removeFromBottom (24).reduced (12, 2));
}
