#pragma once

#include <array>
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>

#include "LimiterModule.h"
#include "PresetManager.h"

//==============================================================================
/**
    PhlyLimit işlemcisi — v0.1.

    DSP çekirdeği ortak kütüphanededir: `phly::core::LimiterModule`. Bu sınıf
    plugin kabuğudur: APVTS parametreleri (modül tanımından üretilir) ve DAW
    yaşam döngüsü.

    Sinyal zinciri: giriş kazancı -> kanallar bağlı tepe limiter (attack 0,
    üstel release) -> güvenlik kırpıcısı (Clean/Warm) -> tavan.
    Gecikme (lookahead) yoktur: PhlyNest'te bantlar arası faz bozulmasın.
*/
class PhlyLimitProcessor final : public juce::AudioProcessor
{
public:
    //==========================================================================
    PhlyLimitProcessor();
    ~PhlyLimitProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlockExpected) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PhlyLimit"; }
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

    /** Kazanç azaltımı göstergesi (dB, pozitif) — arayüz kilitsiz okur. */
    float getGainReductionDb() const noexcept { return limiterModule.getGainReductionDb(); }

private:
    //==========================================================================
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    /** APVTS'teki güncel değerleri modüle aktarır (blok başında bir kez). */
    void syncParamsToModule();

    juce::AudioProcessorValueTreeState parameters;
    std::unique_ptr<phly::core::PresetManager> presetManager;

    // Parametre değerlerine ses işleme iş parçacığından kilitsiz okuma için
    // işaretçiler (LimiterModule::ParamIndex sırasıyla).
    std::array<std::atomic<float>*, 4> paramValues {};

    // Ortak DSP çekirdeği (tek başına plugin + PhlyNest aynı çekirdeği kullanır).
    phly::core::LimiterModule limiterModule;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyLimitProcessor)
};
