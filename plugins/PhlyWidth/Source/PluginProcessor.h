#pragma once

#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>

#include "PresetManager.h"
#include "WidthModule.h"

//==============================================================================
/**
    PhlyWidth işlemcisi — v0.1.

    DSP çekirdeği ortak kütüphanededir: `phly::core::WidthModule` (Aşama 7a).
    Bu sınıf plugin kabuğudur: APVTS parametreleri (modül tanımından üretilir)
    ve DAW yaşam döngüsü.

    Sinyal zinciri (mid/side):
      mid  = (L + R) / 2
      side = (L - R) / 2 x width
      L'   = mid + side,  R' = mid - side

    - width: %0 (mono) ... %200 (geniş); varsayılan %100 = değişmez
    - mono:  çıkışı mono'ya katlar (width'i 0'a sürer)
    - swap:  sol/sağ kanalları yer değiştirir (20 ms harman: tıksız geçiş)

    Tüm geçişler 20 ms yumuşatıcıdan geçer: tık oluşmaz.
*/
class PhlyWidthProcessor final : public juce::AudioProcessor
{
public:
    //==========================================================================
    PhlyWidthProcessor();
    ~PhlyWidthProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlockExpected) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PhlyWidth"; }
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
    std::atomic<float>* widthParam = nullptr;
    std::atomic<float>* monoParam  = nullptr;
    std::atomic<float>* swapParam  = nullptr;

    // Ortak DSP çekirdeği (tek başına plugin + PhlyNest aynı çekirdeği kullanır).
    phly::core::WidthModule widthModule;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyWidthProcessor)
};
