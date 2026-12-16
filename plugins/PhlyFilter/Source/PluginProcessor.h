#pragma once

#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>

#include "FilterModule.h"
#include "PresetManager.h"

//==============================================================================
/**
    PhlyFilter işlemcisi — v0.1.

    DSP çekirdeği ortak kütüphanededir: `phly::core::FilterModule` (Aşama 7a).
    Bu sınıf plugin kabuğudur: APVTS parametreleri (modül tanımından üretilir)
    ve DAW yaşam döngüsü.

    Sinyal zinciri: TPT durum-değişken filtre (12 dB/oct) — mono veya stereo.

    - cutoff:    20 Hz ... 20 kHz (log ölçek); varsayılan 20 kHz = tam açık
    - resonance: %0 ... %100; Q 0.707 (Butterworth) ... 10 (üstel harita)
    - mode:      LP / HP — geçiş, LP ve HP çıkışları harmanlanarak yapılır

    Tüm geçişler (cutoff, resonance, mod) 20 ms yumuşatıcıdan geçer: tık yok.
*/
class PhlyFilterProcessor final : public juce::AudioProcessor
{
public:
    //==========================================================================
    PhlyFilterProcessor();
    ~PhlyFilterProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlockExpected) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PhlyFilter"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //==========================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    /** Arayüz katmanının parametrelere bağlanabilmesi için (Attachment'lar). */
    juce::AudioProcessorValueTreeState& getParameters() noexcept { return parameters; }

    /** Preset sistemi (fabrika + kullanıcı presetleri; ilk istekte kurulur). */
    phly::core::PresetManager& getPresetManager();

private:
    //==========================================================================
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    /** APVTS'teki güncel değerleri modüle aktarır (blok başında bir kez). */
    void syncParamsToModule();

    juce::AudioProcessorValueTreeState parameters;
    std::unique_ptr<phly::core::PresetManager> presetManager;

    // Parametre değerlerine ses işleme iş parçacığından kilitsiz okuma için işaretçiler.
    std::atomic<float>* cutoffParam    = nullptr;
    std::atomic<float>* resonanceParam = nullptr;
    std::atomic<float>* modeParam      = nullptr;

    // Ortak DSP çekirdeği (tek başına plugin + PhlyNest aynı çekirdeği kullanır).
    phly::core::FilterModule filterModule;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyFilterProcessor)
};
