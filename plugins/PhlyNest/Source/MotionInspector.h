#pragma once

#include <array>
#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Modulation.h"
#include "PhlyKnob.h"

class PhlyNestProcessor;

//==============================================================================
/**
    MotionInspector — PhlyMotion kaynak ayarları (A5).

    MOTION şeridindeki bir LFO/ENV çipinin ikinci tıklamasında (ya da çift
    tıklamada) açılan CallOutBox içeriği. Ayarlar MOTION ağacına yazılır;
    `setMotionState` motoru ve undo geçmişini tek adımda güncelller.

    LFO: shape, free/sync, rate veya division, phase, fade-in, bipolar.
    ENV: bant girişi, attack, release, sensitivity, gain.

    Sürekli knob sürüklemeleri `beginEditGesture`/`endEditGesture` ile tek
    geri alma adımında birleşir. Inspector kapanırken açık jest güvenle
    kapatılır.
*/
class MotionInspector final : public juce::Component,
                              private juce::Timer
{
public:
    MotionInspector (PhlyNestProcessor& processorToControl, int sourceIdToInspect);
    ~MotionInspector() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void buildLfoControls();
    void buildEnvelopeControls();
    void refreshFromState();
    void applyFromControls();

    void beginGesture();
    void endGesture();
    void timerCallback() override;

    phly::core::ModulationState readState() const;
    void writeState (const phly::core::ModulationState& state);

    void configureKnob (PhlyKnob& knob, const juce::String& label,
                        double minValue, double maxValue, double skew,
                        std::function<juce::String (float)> formatter,
                        juce::String unit);
    void addKnobLabel (PhlyKnob& knob, juce::String text);

    PhlyNestProcessor& processor;
    const int sourceId;

    juce::Label titleLabel;
    juce::Label shapeCaption;
    juce::Label divisionCaption;
    juce::Label bandCaption;
    juce::Label hintLabel;
    juce::TextButton closeButton { juce::String::charToString ((juce::juce_wchar) 0x00d7) };

    // LFO
    juce::ComboBox shapeBox;
    juce::TextButton syncButton { "SYNC" };
    juce::ComboBox divisionBox;
    PhlyKnob rateKnob;
    PhlyKnob phaseKnob;
    PhlyKnob fadeKnob;
    juce::TextButton bipolarButton { "BIPOLAR" };

    // Envelope
    juce::ComboBox bandBox;
    PhlyKnob attackKnob;
    PhlyKnob releaseKnob;
    PhlyKnob sensitivityKnob;
    PhlyKnob gainKnob;

    struct KnobLabel
    {
        PhlyKnob* knob = nullptr;
        juce::String text;
    };

    std::array<KnobLabel, 7> knobLabels {};
    int numKnobLabels = 0;

    bool updating = false;
    bool gestureActive = false;
    int lastMotionVersion = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MotionInspector)
};
