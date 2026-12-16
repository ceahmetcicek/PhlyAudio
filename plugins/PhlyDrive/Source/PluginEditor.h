#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "RandomBar.h"

class PhlyDriveProcessor;

//==============================================================================
/**
    PhlyDrive'ın görsel arayüzü (v0.1).

    İskelet: phly::ui::PhlyEditorBase (ölçekleme, film greni, marka başlığı,
    preset çubuğu). İçerik — 3 x 2 ızgara:

        [ DRIVE  ] [ TONE ] [ MIX ]
        [ OUTPUT ] [ TUBE | TAPE | HARD ]

    Karakter tek bir "choice" parametresidir; üç radyo düğmesi (PhlyFilter'ın
    LP/HP düğmeleri gibi: seçili olan yanar — her düğme bir seçenektir).
*/
class PhlyDriveEditor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyDriveEditor (PhlyDriveProcessor& processorToControl);
    ~PhlyDriveEditor() override;

private:
    void paintContent (juce::Graphics& g) override;
    void layoutContent() override;

    /** Karakter değerinden düğme işaretleri (otomasyon/preset yüklemede de doğru). */
    void applyCharacterToButtons (float value);

    static constexpr int numKnobs = 4; // drive, tone, mix, output

    PhlyDriveProcessor& processor;

    std::array<PhlyKnob, numKnobs> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, numKnobs> attachments;

    std::array<juce::TextButton, 3> characterButtons;
    juce::ParameterAttachment characterAttachment;

    /** Fikir üreteci çubuğu (sahibi taban sınıf; burada yalnızca
        knob sağ tık menüsü için işaretçi tutulur). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyDriveEditor)
};
