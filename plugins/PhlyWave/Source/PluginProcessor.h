#pragma once

#include <array>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "PresetManager.h"
#include "WaveEngine.h"

//==============================================================================
/**
    PhlyWave işlemcisi — v0.1.

    Kabuk yalnızca DAW yaşam döngüsünü yönetir: MIDI girişi, APVTS
    parametreleri, presetler. Sesin tamamı ortak çekirdekte üretilir
    (`phly::core::WaveEngine`).

    - Giriş yok, stereo (veya mono) çıkış var; `IS_SYNTH`.
    - Ekran klavyesi durumu işlemcide yaşar; editör kapanıp açılsa da
      çalınan notalar kaybolmaz.
*/
class PhlyWaveProcessor final : public juce::AudioProcessor
{
public:
    //==========================================================================
    PhlyWaveProcessor();
    ~PhlyWaveProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlockExpected) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PhlyWave"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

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

    /** Ekran klavyesi (editör + işlemci aynı durumu paylaşır). */
    juce::MidiKeyboardState& getKeyboardState() noexcept { return keyboardState; }

    /** Arayüz osiloskobu için motorun çıkış örnekleri. */
    phly::core::SpectrumTap& getScopeTap() noexcept { return waveEngine.getScopeTap(); }

    /** Preset sistemi (fabrika + kullanıcı presetleri; ilk istekte kurulur). */
    phly::core::PresetManager& getPresetManager();

private:
    //==========================================================================
    /** APVTS'teki güncel değerleri motora aktarır (blok başında bir kez). */
    void syncParamsToEngine();

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState parameters;
    std::unique_ptr<phly::core::PresetManager> presetManager;

    // Parametre değerlerine ses iş parçacığından kilitsiz okuma için işaretçiler.
    std::array<std::atomic<float>*, (size_t) phly::core::WaveEngine::numParams> rawParams {};

    phly::core::WaveEngine waveEngine;
    juce::MidiKeyboardState keyboardState;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyWaveProcessor)
};
