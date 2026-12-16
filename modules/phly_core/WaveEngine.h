#pragma once

#include <array>
#include <atomic>

#include <juce_audio_processors/juce_audio_processors.h>

#include "PhlyModule.h"
#include "SpectrumTap.h"

namespace phly::core
{
class WaveVoice;

//==============================================================================
/**
    PhlyWave'in ses motoru — 8 sesli wavetable sentez çekirdeği (v0.1).

    Sinyal yolu (ses başına):
      OSC 1 (wavetable) + OSC 2 (wavetable) + SUB + NOISE
        -> drive -> 24 dB LP/HP veya 12 dB BP/Notch filtre
        -> AMP zarfı -> pan -> motor toplamı (soft limit)

    İlkeler (PhlySynth ile aynı marka kuralları):
      - Parametreler atomiktir; geçişler sesin İÇİNDE yumuşatılır (tık yok).
      - Motor plugin kabuğundan bağımsızdır: başsız test edilebilir.
      - Çıkışta şeffaf soft limit vardır: |x| <= 1.
      - Parametre tanımları `getParamType()` içinde tek doğruluk kaynağıdır;
        APVTS düzeni, arayüz etiketleri ve testler buradan beslenir.
*/
class WaveEngine
{
public:
    static constexpr int numVoices = 8;
    static constexpr int maxUnisonLayers = 4;

    /** Parametre indeksleri — tanım sırasıyla birebir aynıdır. */
    enum ParamIndex
    {
        osc1Position = 0, osc1Octave, osc1Fine, osc1Level,
        osc2Position, osc2Octave, osc2Fine, osc2Level,
        subLevel, noiseLevel,

        cutoff, resonance, filterMode, filterEnvAmount, filterDrive,
        filterKeyTrack, filterVelocity,

        filterAttack, filterDecay, filterSustain, filterRelease,
        ampAttack, ampDecay, ampSustain, ampRelease,

        lfoWave, lfoRate, lfoToCutoff, lfoToPitch, lfoToPosition,

        glide, unisonCount, unisonDetune, stereoSpread, output,

        numParams
    };

    //==========================================================================
    static const ModuleType& getParamType();
    static juce::StringArray getFilterModeChoices();
    static juce::StringArray getLfoWaveChoices();

    /** Tek başına plugin'in APVTS düzenini üretir. */
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    //==========================================================================
    WaveEngine();

    void prepare (double sampleRate, int maximumBlockSize);

    void reset();

    /** MIDI'yi işleyip çıkış tamponunu ÜRETİR (önce temizler, sonra ekler). */
    void render (juce::AudioBuffer<float>& output, const juce::MidiBuffer& midi, int numSamples);

    //==========================================================================
    /** Kilitsiz parametre yazma/okuma (UI <-> ses iş parçacığı). */
    void setParam (int index, float value) noexcept;
    float getParam (int index) const noexcept;

    /** Arayüz osiloskobu için son çıkış örnekleri. */
    SpectrumTap& getScopeTap() noexcept { return scopeTap; }

    /** Aktif ses sayısı (arayüz göstergesi; yarış zararsızdır). */
    int getActiveVoiceCount() const noexcept;

private:
    juce::Synthesiser synth;

    std::array<std::atomic<float>, (size_t) numParams> params;
    SpectrumTap scopeTap;

    juce::SmoothedValue<float> outputGain { 1.0f };
    double sampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveEngine)
};
} // namespace phly::core
