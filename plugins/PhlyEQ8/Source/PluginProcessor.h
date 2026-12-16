#pragma once

#include <array>
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>

#include "Eq8Module.h"
#include "PresetManager.h"
#include "SpectrumTap.h"

//==============================================================================
/**
    PhlyEQ8 işlemcisi — v0.1.

    DSP çekirdeği ortak kütüphanededir: `phly::core::Eq8Module`. Bu sınıf
    plugin kabuğudur: APVTS parametreleri (modül tanımından üretilir) ve DAW
    yaşam döngüsü.

    Sinyal zinciri: 8 bant seri (her biri Low Cut / Low Shelf / Bell /
    Notch / High Shelf / High Cut; TPT durum-değişken filtre) + çıkış
    kazancı. Varsayılanda tüm bantlar kapalı: örnek-örnek passthrough.
*/
class PhlyEQ8Processor final : public juce::AudioProcessor
{
public:
    //==========================================================================
    PhlyEQ8Processor();
    ~PhlyEQ8Processor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlockExpected) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PhlyEQ8"; }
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

    /** EQ'ya giren / EQ'dan çıkan ses (mono) — ekran spektrumu (v0.2). */
    phly::core::SpectrumTap& getInputTap() noexcept  { return inputTap; }
    phly::core::SpectrumTap& getOutputTap() noexcept { return outputTap; }

    /** Son prepareToPlay'in örnekleme hızı (eğri hesabı; 0 = hazırlanmadı). */
    double getPreparedSampleRate() const noexcept { return preparedSampleRate.load(); }

private:
    //==========================================================================
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    /** APVTS'teki güncel değerleri modüle aktarır (blok başında bir kez). */
    void syncParamsToModule();

    juce::AudioProcessorValueTreeState parameters;
    std::unique_ptr<phly::core::PresetManager> presetManager;

    // Parametre değerlerine ses işleme iş parçacığından kilitsiz okuma için
    // işaretçiler (modül tanımındaki sırayla: 8 x {on,type,freq,gain,q} + output
    // + 8 eğim + 8 stereo modu).
    std::array<std::atomic<float>*, phly::core::Eq8Module::outputParam + 1 + 2 * phly::core::Eq8Module::numBands> paramValues {};

    // Ortak DSP çekirdeği (tek başına plugin + PhlyNest aynı çekirdeği kullanır).
    phly::core::Eq8Module eqModule;

    std::atomic<double> preparedSampleRate { 0.0 };

    phly::core::SpectrumTap inputTap, outputTap; // ses -> arayüz (kilitsiz)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyEQ8Processor)
};
