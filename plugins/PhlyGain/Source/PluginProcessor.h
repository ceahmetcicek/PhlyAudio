#pragma once

#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>

#include "GainModule.h"
#include "PresetManager.h"

//==============================================================================
/**
    PhlyGain işlemcisi.

    DSP çekirdeği ortak kütüphanededir: `phly::core::GainModule` (Aşama 7a).
    Bu sınıf plugin kabuğudur: APVTS parametreleri (modül tanımından üretilir),
    DAW yaşam döngüsü ve seviye göstergesi verisi.

    AudioProcessor bir plugin'in "kalbi"dir:
      - DAW sesi processBlock() üzerinden besler,
      - parametreler AudioProcessorValueTreeState (APVTS) ile yönetilir,
      - hazırlık ve temizlik prepareToPlay() / releaseResources() ile bildirilir.

    Sinyal zinciri (hepsi çarpma!):
      gain x (polarity ? -1 : +1) x (mute ? 0 : 1)
*/
class PhlyGainProcessor final : public juce::AudioProcessor
{
public:
    //==========================================================================
    PhlyGainProcessor();
    ~PhlyGainProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlockExpected) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PhlyGain"; }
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

    /** Seviye göstergesi için: son bloğun çıkış tepe değeri (mesaj thread'i okur). */
    float getOutputPeakLevel() const noexcept { return outputPeak.load (std::memory_order_relaxed); }

private:
    //==========================================================================
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    /** APVTS'teki güncel değerleri modüle aktarır (blok başında bir kez). */
    void syncParamsToModule();

    juce::AudioProcessorValueTreeState parameters;
    std::unique_ptr<phly::core::PresetManager> presetManager;

    // Parametre değerlerine ses işleme iş parçacığından kilitsiz okuma için işaretçiler.
    std::atomic<float>* gainDb      = nullptr;
    std::atomic<float>* invertParam = nullptr;
    std::atomic<float>* muteParam   = nullptr;

    // Ortak DSP çekirdeği (tek başına plugin + PhlyNest aynı çekirdeği kullanır).
    phly::core::GainModule gainModule;

    // Seviye göstergesi: son bloğun çıkış tepe değeri (UI tarafından okunur).
    std::atomic<float> outputPeak { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyGainProcessor)
};
