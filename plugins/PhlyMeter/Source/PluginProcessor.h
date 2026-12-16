#pragma once

#include <array>
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>

#include "MeterModule.h"
#include "PresetManager.h"

//==============================================================================
/**
    PhlyMeter işlemcisi — v0.1.

    DSP çekirdeği ortak kütüphanededir: `phly::core::MeterModule`. Bu sınıf
    plugin kabuğudur: APVTS parametreleri (modül tanımından üretilir) ve DAW
    yaşam döngüsü.

    Ses yolu değişmez (tam passthrough). K-weightli 400 ms bloklar
    100 ms adımla LUFS I/S/M, örnek tepe ve korrelasyon üretir.
*/
class PhlyMeterProcessor final : public juce::AudioProcessor
{
public:
    //==========================================================================
    PhlyMeterProcessor();
    ~PhlyMeterProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlockExpected) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PhlyMeter"; }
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


    /** Son ölçümler (atomik; arayüz kilitsiz okur). */
    phly::core::MeterModule::Readings getReadings() const noexcept { return meterModule.getReadings(); }
    void resetMetering() noexcept { meterModule.resetMetering(); }

private:
    //==========================================================================
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    /** APVTS'teki güncel değerleri modüle aktarır (blok başında bir kez). */
    void syncParamsToModule();

    juce::AudioProcessorValueTreeState parameters;
    std::unique_ptr<phly::core::PresetManager> presetManager;

    // Parametre değerlerine ses işleme iş parçacığından kilitsiz okuma için
    // işaretçiler (modül ParamIndex sırasıyla).
    std::array<std::atomic<float>*, 1> paramValues {};

    // Ortak DSP çekirdeği (tek başına plugin + PhlyNest aynı çekirdeği kullanır).
    phly::core::MeterModule meterModule;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyMeterProcessor)
};
