#include "WaveVoice.h"

#include <cmath>

#include "WaveEngine.h"

namespace phly::core
{
namespace
{
constexpr float smoothingSeconds = 0.02f;

float msToSeconds (float milliseconds) noexcept
{
    return juce::jmax (1.0f, milliseconds) * 0.001f;
}

float percentToFraction (float value) noexcept
{
    return juce::jlimit (0.0f, 1.0f, value * 0.01f);
}
} // namespace

//==============================================================================
WaveVoice::WaveVoice (WaveEngine& engineToUse, int voiceIndexToUse)
    : engine (engineToUse),
      voiceIndex (voiceIndexToUse)
{
    ampEnvelope.setSampleRate (sampleRate);
    filterEnvelope.setSampleRate (sampleRate);

    for (auto& layer : layers)
    {
        layer.osc1.setSampleRate (sampleRate);
        layer.osc2.setSampleRate (sampleRate);
    }
}

//==============================================================================
bool WaveVoice::canPlaySound (juce::SynthesiserSound*)
{
    return true;
}

void WaveVoice::setCurrentPlaybackSampleRate (double newRate)
{
    juce::SynthesiserVoice::setCurrentPlaybackSampleRate (newRate);

    sampleRate = newRate > 0.0 ? newRate : 44100.0;

    ampEnvelope.setSampleRate (sampleRate);
    filterEnvelope.setSampleRate (sampleRate);

    for (auto& layer : layers)
    {
        layer.osc1.setSampleRate (sampleRate);
        layer.osc2.setSampleRate (sampleRate);
        layer.gain.reset (sampleRate, smoothingSeconds);
        layer.detuneCents.reset (sampleRate, smoothingSeconds);
        layer.pan.reset (sampleRate, smoothingSeconds);
    }
}

//==============================================================================
void WaveVoice::startNote (int midiNoteNumber, float velocity,
                           juce::SynthesiserSound*, int currentPitchWheelPosition)
{
    currentMidiNote = midiNoteNumber;
    noteVelocity = juce::jlimit (0.0f, 1.0f, velocity);
    pitchBendSemitones = (float) (currentPitchWheelPosition - 8192) / 8192.0f * 2.0f;

    baseFrequency = (float) juce::MidiMessage::getMidiNoteInHertz (midiNoteNumber);

    // Glide açıkken önceki notadan kayarak gel; kapalıyken doğrudan akort.
    if (! active || engine.getParam (WaveEngine::glide) < 1.0f)
        currentFrequency = baseFrequency;

    active = true;

    ampEnvelope.reset();
    ampEnvelope.noteOn();
    filterEnvelope.reset();
    filterEnvelope.noteOn();

    filterStage1 = {};
    filterLp = {};
    filterHp = {};
    filterStage1R = {};
    filterLpR = {};
    filterHpR = {};
    coefficientCountdown = 0;

    lfoPhase = 0.0f;

    const auto cutoff = juce::jlimit (20.0f, 20000.0f, engine.getParam (WaveEngine::cutoff));
    logCutoff = std::log2 (cutoff);

    const auto mode = juce::jlimit (0, 3, juce::roundToInt (engine.getParam (WaveEngine::filterMode)));

    for (int i = 0; i < 4; ++i)
        modeWeights[(size_t) i] = i == mode ? 1.0f : 0.0f;

    const auto layerCount = juce::jlimit (1, 4, juce::roundToInt (engine.getParam (WaveEngine::unisonCount)));
    const auto detune = engine.getParam (WaveEngine::unisonDetune);
    const auto spread = percentToFraction (engine.getParam (WaveEngine::stereoSpread));

    for (int i = 0; i < 4; ++i)
    {
        auto& layer = layers[(size_t) i];
        const auto offset = layerCount <= 1
                                ? 0.0f
                                : ((float) i / (float) (layerCount - 1) * 2.0f - 1.0f);

        layer.osc1.reset (0.13 * (double) i);
        layer.osc2.reset (0.37 + 0.11 * (double) i);
        layer.subPhase = 0.0f;
        layer.noiseState = 0x9e3779b9u + (std::uint32_t) (i + 1) * 2654435761u;

        layer.gain.setCurrentAndTargetValue (i < layerCount ? 1.0f : 0.0f);
        layer.detuneCents.setCurrentAndTargetValue (offset * detune);
        layer.pan.setCurrentAndTargetValue (offset * 0.9f * spread);
    }
}

void WaveVoice::stopNote (float, bool allowTailOff)
{
    if (allowTailOff)
    {
        ampEnvelope.noteOff();
        filterEnvelope.noteOff();
        return;
    }

    active = false;
    ampEnvelope.reset();
    filterEnvelope.reset();
    clearCurrentNote();
}

void WaveVoice::pitchWheelMoved (int newPitchWheelValue)
{
    pitchBendSemitones = (float) (newPitchWheelValue - 8192) / 8192.0f * 2.0f;
}

//==============================================================================
float WaveVoice::lfoValueFor (int wave, float phase) noexcept
{
    switch (wave)
    {
        case 1: // Triangle
            return 1.0f - 4.0f * std::abs (phase - 0.5f);

        case 2: // Saw
            return 2.0f * phase - 1.0f;

        case 3: // Square
            return phase < 0.5f ? 1.0f : -1.0f;

        case 0: // Sine
        default:
            return std::sin (juce::MathConstants<float>::twoPi * phase);
    }
}

float WaveVoice::nextNoise (std::uint32_t& state) noexcept
{
    state = state * 1664525u + 1013904223u;
    return (float) (std::int32_t) state * (1.0f / 2147483648.0f);
}

//==============================================================================
void WaveVoice::renderNextBlock (juce::AudioBuffer<float>& outputBuffer,
                                 int startSample, int numSamples)
{
    if (! active || numSamples <= 0)
        return;

    //--- Parametreler: blok başında bir kez -------------------------------
    const auto sr = (float) sampleRate;

    const auto ampAttack   = engine.getParam (WaveEngine::ampAttack);
    const auto ampDecay    = engine.getParam (WaveEngine::ampDecay);
    const auto ampSustain  = engine.getParam (WaveEngine::ampSustain);
    const auto ampRelease  = engine.getParam (WaveEngine::ampRelease);

    const auto filterAttack  = engine.getParam (WaveEngine::filterAttack);
    const auto filterDecay   = engine.getParam (WaveEngine::filterDecay);
    const auto filterSustain = engine.getParam (WaveEngine::filterSustain);
    const auto filterRelease = engine.getParam (WaveEngine::filterRelease);

    AnalogEnvelope::Parameters ampParams;
    ampParams.attack  = msToSeconds (ampAttack);
    ampParams.decay   = msToSeconds (ampDecay);
    ampParams.sustain = percentToFraction (ampSustain);
    ampParams.release = msToSeconds (ampRelease);
    ampEnvelope.setParameters (ampParams);

    AnalogEnvelope::Parameters filterParams;
    filterParams.attack  = msToSeconds (filterAttack);
    filterParams.decay   = msToSeconds (filterDecay);
    filterParams.sustain = percentToFraction (filterSustain);
    filterParams.release = msToSeconds (filterRelease);
    filterEnvelope.setParameters (filterParams);

    const auto glideMs = engine.getParam (WaveEngine::glide);
    const auto glideCoefficient = glideMs < 1.0f
                                      ? 1.0f
                                      : 1.0f - std::exp (-1.0f / (glideMs * 0.001f * sr));

    const auto cutoffParam = juce::jlimit (20.0f, 20000.0f, engine.getParam (WaveEngine::cutoff));
    const auto envAmount = percentToFraction (std::abs (engine.getParam (WaveEngine::filterEnvAmount)))
                           * (engine.getParam (WaveEngine::filterEnvAmount) < 0.0f ? -1.0f : 1.0f);
    const auto resonance = percentToFraction (engine.getParam (WaveEngine::resonance));
    const auto resonanceK = filter_dsp::resonanceToK (resonance);
    const auto drive = percentToFraction (engine.getParam (WaveEngine::filterDrive));
    const auto keyTrack = percentToFraction (engine.getParam (WaveEngine::filterKeyTrack));
    const auto velocityToCutoff = percentToFraction (engine.getParam (WaveEngine::filterVelocity));

    const auto lfoWave = juce::jlimit (0, 3, juce::roundToInt (engine.getParam (WaveEngine::lfoWave)));
    const auto lfoRate = engine.getParam (WaveEngine::lfoRate);
    const auto lfoCutoffAmount = percentToFraction (std::abs (engine.getParam (WaveEngine::lfoToCutoff)))
                                 * (engine.getParam (WaveEngine::lfoToCutoff) < 0.0f ? -1.0f : 1.0f);
    const auto lfoPitchAmount = percentToFraction (std::abs (engine.getParam (WaveEngine::lfoToPitch)))
                                * (engine.getParam (WaveEngine::lfoToPitch) < 0.0f ? -1.0f : 1.0f);
    const auto lfoPositionAmount = percentToFraction (std::abs (engine.getParam (WaveEngine::lfoToPosition)))
                                   * (engine.getParam (WaveEngine::lfoToPosition) < 0.0f ? -1.0f : 1.0f);

    const auto osc1Position = percentToFraction (engine.getParam (WaveEngine::osc1Position));
    const auto osc2Position = percentToFraction (engine.getParam (WaveEngine::osc2Position));
    const auto osc1Level = percentToFraction (engine.getParam (WaveEngine::osc1Level));
    const auto osc2Level = percentToFraction (engine.getParam (WaveEngine::osc2Level));
    const auto subLevel = percentToFraction (engine.getParam (WaveEngine::subLevel));
    const auto noiseLevel = percentToFraction (engine.getParam (WaveEngine::noiseLevel));

    const auto osc1Octave = engine.getParam (WaveEngine::osc1Octave);
    const auto osc2Octave = engine.getParam (WaveEngine::osc2Octave);
    const auto osc1Fine = engine.getParam (WaveEngine::osc1Fine);
    const auto osc2Fine = engine.getParam (WaveEngine::osc2Fine);

    const auto lfoIncrement = lfoRate / sr;
    const auto cutoffSmoothingCoefficient = 1.0f - std::exp (-1.0f / (0.02f * sr));

    const auto layerCount = juce::jlimit (1, 4, juce::roundToInt (engine.getParam (WaveEngine::unisonCount)));
    const auto detune = engine.getParam (WaveEngine::unisonDetune);
    const auto spread = percentToFraction (engine.getParam (WaveEngine::stereoSpread));

    const auto filterTarget = juce::jlimit (0, 3, juce::roundToInt (engine.getParam (WaveEngine::filterMode)));
    const auto modeSmoothing = 1.0f - std::exp (-1.0f / (0.02f * sr));

    // Ses kartı toleransı: her ses çok hafif akort sapması taşır (analog his).
    const auto voiceDetune = ((float) (voiceIndex % 4) - 1.5f) * 0.6f;
    const auto voicePan = ((float) (voiceIndex % 2 == 0 ? 1 : -1)) * 0.35f * spread;

    // Unison katman hedefleri (blok başına yumuşak güncelleme).
    for (int i = 0; i < 4; ++i)
    {
        auto& layer = layers[(size_t) i];
        const auto offset = layerCount <= 1
                                ? 0.0f
                                : ((float) i / (float) (layerCount - 1) * 2.0f - 1.0f);

        layer.gain.setTargetValue (i < layerCount ? 1.0f : 0.0f);
        layer.detuneCents.setTargetValue (offset * detune);
        layer.pan.setTargetValue (offset * 0.9f * spread);
    }


    auto* outL = outputBuffer.getWritePointer (0, startSample);
    auto* outR = outputBuffer.getNumChannels() > 1
                     ? outputBuffer.getWritePointer (1, startSample)
                     : nullptr;

    //--- Örnek döngüsü -----------------------------------------------------
    for (int sample = 0; sample < numSamples; ++sample)
    {
        const auto lfo = lfoValueFor (lfoWave, lfoPhase);
        lfoPhase += lfoIncrement;

        if (lfoPhase >= 1.0f)
            lfoPhase -= 1.0f;

        const auto bend = std::exp2 ((pitchBendSemitones + lfo * lfoPitchAmount * 12.0f) / 12.0f);
        currentFrequency += (baseFrequency * bend - currentFrequency) * glideCoefficient;

        const auto filterEnvValue = filterEnvelope.getNextSample();
        const auto ampValue = ampEnvelope.getNextSample();

        const auto keyOctaves = keyTrack * ((float) currentMidiNote - 60.0f) / 12.0f;
        const auto velocityOctaves = velocityToCutoff * (noteVelocity - 0.5f) * 3.0f;
        const auto targetLogCutoff = std::log2 (cutoffParam)
                                     + filterEnvValue * envAmount * 4.0f
                                     + lfo * lfoCutoffAmount * 4.0f
                                     + keyOctaves
                                     + velocityOctaves;

        logCutoff += (targetLogCutoff - logCutoff) * cutoffSmoothingCoefficient;

        if (--coefficientCountdown <= 0)
        {
            filterCoeffs = filter_dsp::makeCoefficients (std::exp2 (logCutoff), resonanceK, sampleRate);
            coefficientCountdown = 16;
        }

        float left = 0.0f;
        float right = 0.0f;

        for (auto& layer : layers)
        {
            const auto layerGain = layer.gain.getNextValue();

            if (layerGain <= 0.0001f)
                continue;

            const auto layerPan = juce::jlimit (-1.0f, 1.0f, layer.pan.getNextValue() + voicePan);
            const auto detuneRatio = std::exp2 ((layer.detuneCents.getNextValue() + voiceDetune) / 1200.0f);
            const auto frequency = currentFrequency * detuneRatio;

            layer.osc1.setPosition (juce::jlimit (0.0f, 1.0f, osc1Position + lfo * lfoPositionAmount * 0.5f));
            layer.osc2.setPosition (juce::jlimit (0.0f, 1.0f, osc2Position + lfo * lfoPositionAmount * 0.5f));

            layer.osc1.setFrequency (frequency * std::exp2 (osc1Octave + osc1Fine / 1200.0f));
            layer.osc2.setFrequency (frequency * std::exp2 (osc2Octave + osc2Fine / 1200.0f));

            auto value = layer.osc1.getNextSample() * osc1Level;
            value += layer.osc2.getNextSample() * osc2Level;

            // SUB: bir oktav aşağıda sinüs.
            layer.subPhase += (float) (frequency * 0.5) / sr;

            if (layer.subPhase >= 1.0f)
                layer.subPhase -= 1.0f;

            value += std::sin (juce::MathConstants<float>::twoPi * layer.subPhase) * subLevel;
            value += nextNoise (layer.noiseState) * noiseLevel;

            const auto panL = 1.0f - juce::jmax (0.0f, layerPan);
            const auto panR = 1.0f + juce::jmin (0.0f, layerPan);

            left += value * layerGain * panL;
            right += value * layerGain * panR;
        }

        // Drive (0'da tamamen şeffaf).
        if (drive > 0.0001f)
        {
            const auto gain = 1.0f + drive * 12.0f;
            left += drive * (std::tanh (left * gain) - left);
            right += drive * (std::tanh (right * gain) - right);
        }

        // Mod geçişi tık yapmaz: ağırlıklar örnek başına hedefe yaklaşır.
        for (int m = 0; m < 4; ++m)
        {
            const auto target = m == filterTarget ? 1.0f : 0.0f;
            modeWeights[(size_t) m] += (target - modeWeights[(size_t) m]) * modeSmoothing;
        }

        // 24 dB LP/HP iki kademe; BP/Notch ilk kademeden. Sol ve sağ
        // kanalların filtre hafızası AYRIDIR (paylaşılırsa kanallar birbirine
        // karışır ve stereo görüntü bozulur).
        const auto stage1L = filter_dsp::process (left, filterStage1, filterCoeffs);
        const auto lp24L = filter_dsp::process (stage1L.lp, filterLp, filterCoeffs);
        const auto hp24L = filter_dsp::process (stage1L.hp, filterHp, filterCoeffs);

        const auto stage1R2 = filter_dsp::process (right, filterStage1R, filterCoeffs);
        const auto lp24R = filter_dsp::process (stage1R2.lp, filterLpR, filterCoeffs);
        const auto hp24R = filter_dsp::process (stage1R2.hp, filterHpR, filterCoeffs);

        const auto filteredL = (modeWeights[0] * lp24L.lp
                                + modeWeights[1] * hp24L.hp
                                + modeWeights[2] * stage1L.bp
                                + modeWeights[3] * stage1L.notch) * ampValue;

        const auto filteredR = (modeWeights[0] * lp24R.lp
                                + modeWeights[1] * hp24R.hp
                                + modeWeights[2] * stage1R2.bp
                                + modeWeights[3] * stage1R2.notch) * ampValue;

        if (outR != nullptr)
        {
            outL[sample] += filteredL;
            outR[sample] += filteredR;
        }
        else
        {
            outL[sample] += 0.5f * (filteredL + filteredR);
        }

        if (! ampEnvelope.isActive())
        {
            active = false;
            clearCurrentNote();
            break;
        }
    }
}
} // namespace phly::core
