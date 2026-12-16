#pragma once

#include <array>
#include <cstdint>

#include <juce_audio_basics/juce_audio_basics.h>

#include "AnalogEnvelope.h"
#include "PhlyFilterDsp.h"
#include "WaveTable.h"

namespace phly::core
{
class WaveEngine;

//==============================================================================
/**
    PhlyWave'in tek sesi (nota).

    Sinyal yolu (ses başına):
      OSC 1 (wavetable) + OSC 2 (wavetable) + SUB (sinüs) + NOISE
        -> drive -> 24 dB TPT filtre (LP/HP) veya 12 dB BP/Notch
        -> AMP zarfı -> pan

    Unison, sesin İÇİNDE 1–4 osilatör katmanı olarak çalışır; polifoni
    (8 nota) korunur. Wavetable `position` parametresi 20 ms yumuşatılır;
    kareler arası geçiş tık yapmaz.
*/
class WaveVoice final : public juce::SynthesiserVoice
{
public:
    WaveVoice (WaveEngine& engineToUse, int voiceIndex);

    //==========================================================================
    bool canPlaySound (juce::SynthesiserSound*) override;

    void setCurrentPlaybackSampleRate (double newRate) override;

    void startNote (int midiNoteNumber, float velocity,
                    juce::SynthesiserSound*, int currentPitchWheelPosition) override;

    void stopNote (float velocity, bool allowTailOff) override;

    void pitchWheelMoved (int newPitchWheelValue) override;

    void controllerMoved (int, int) override {}
    void aftertouchChanged (int) override {}
    void channelPressureChanged (int) override {}

    void renderNextBlock (juce::AudioBuffer<float>& outputBuffer,
                          int startSample, int numSamples) override;

    bool isVoiceActive() const override { return active; }

private:
    //==========================================================================
    struct Layer
    {
        wave_dsp::WavetableOscillator osc1, osc2;

        juce::SmoothedValue<float> gain { 0.0f };
        juce::SmoothedValue<float> detuneCents { 0.0f };
        juce::SmoothedValue<float> pan { 0.0f };

        float subPhase = 0.0f;
        std::uint32_t noiseState = 0x9e3779b9u;
    };

    static float lfoValueFor (int wave, float phase) noexcept;
    static float nextNoise (std::uint32_t& state) noexcept;

    //==========================================================================
    WaveEngine& engine;
    const int voiceIndex;

    double sampleRate = 44100.0;

    bool active = false;
    int currentMidiNote = 60;
    float noteVelocity = 1.0f;
    float baseFrequency = 440.0f;
    float currentFrequency = 440.0f;
    float pitchBendSemitones = 0.0f;
    float lfoPhase = 0.0f;

    float logCutoff = 10.0f;
    int coefficientCountdown = 0;
    float cutoffSmoothing = 0.0f;
    filter_dsp::Coefficients filterCoeffs {};
    filter_dsp::Channel filterStage1, filterLp, filterHp;
    filter_dsp::Channel filterStage1R, filterLpR, filterHpR;
    std::array<float, 4> modeWeights { 1.0f, 0.0f, 0.0f, 0.0f };

    AnalogEnvelope ampEnvelope, filterEnvelope;
    std::array<Layer, 4> layers;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveVoice)
};
} // namespace phly::core
