#include "WaveEngine.h"

#include <cmath>

#include "WaveTable.h"
#include "WaveVoice.h"

namespace phly::core
{
namespace
{
using Desc = phly::core::ParamDescriptor;

juce::String signedInteger (float value)
{
    const auto rounded = juce::roundToInt (value);
    return (rounded > 0 ? "+" : "") + juce::String (rounded);
}

juce::String signedDecimal (float value)
{
    return (value > 0.0f ? "+" : "") + juce::String (value, 2);
}

juce::String percentText (float value)
{
    return juce::String (value, 0);
}

juce::String percentUnit (float)
{
    return "%";
}

juce::String centsUnit (float)
{
    return "ct";
}

juce::String octaveUnit (float)
{
    return "oct";
}

juce::String cutoffText (float hz)
{
    return hz >= 1000.0f ? juce::String (hz / 1000.0f, 2) : juce::String (hz, 0);
}

juce::String cutoffUnit (float hz)
{
    return hz >= 1000.0f ? "kHz" : "Hz";
}

juce::String timeText (float milliseconds)
{
    return milliseconds >= 1000.0f ? juce::String (milliseconds / 1000.0f, 2)
                                   : juce::String (milliseconds, 0);
}

juce::String timeUnit (float milliseconds)
{
    return milliseconds >= 1000.0f ? "s" : "ms";
}

juce::String rateText (float hz)
{
    return juce::String (hz, hz < 10.0f ? 2 : 1);
}

/** Basit "5k" / "5 kHz" / "500" ayrıştırıcı (değer girişi balonu). */
float parseFrequency (const juce::String& text)
{
    auto trimmed = text.trim().toLowerCase();

    float multiplier = 1.0f;

    if (trimmed.endsWith ("khz"))
    {
        multiplier = 1000.0f;
        trimmed = trimmed.dropLastCharacters (3);
    }
    else if (trimmed.endsWith ("hz"))
    {
        trimmed = trimmed.dropLastCharacters (2);
    }
    else if (trimmed.endsWith ("k"))
    {
        multiplier = 1000.0f;
        trimmed = trimmed.dropLastCharacters (1);
    }

    return trimmed.getFloatValue() * multiplier;
}

Desc makeKnob (const char* id, const char* name,
               juce::NormalisableRange<float> range, float defaultValue,
               std::function<juce::String (float)> display,
               std::function<juce::String (float)> unit,
               bool bipolar = false)
{
    Desc descriptor;
    descriptor.id = id;
    descriptor.name = name;
    descriptor.kind = phly::core::ParamKind::Knob;
    descriptor.range = range;
    descriptor.defaultValue = defaultValue;
    descriptor.displayValueFromValue = std::move (display);
    descriptor.displayUnitFromValue = std::move (unit);
    descriptor.bipolar = bipolar;

    descriptor.textFromValue = [d = descriptor] (float value)
    {
        const auto text = d.displayValueFromValue != nullptr ? d.displayValueFromValue (value)
                                                             : juce::String (value, 2);
        const auto unitText = d.displayUnitFromValue != nullptr ? d.displayUnitFromValue (value)
                                                                : juce::String();
        return unitText.isEmpty() ? text : text + " " + unitText;
    };

    descriptor.valueFromText = [] (const juce::String& text) { return text.getFloatValue(); };

    return descriptor;
}

Desc makeFrequencyKnob (const char* id, const char* name,
                        float minimum, float maximum, float defaultValue, float skew)
{
    auto descriptor = makeKnob (id, name,
                                juce::NormalisableRange<float> (minimum, maximum, 0.0f, skew),
                                defaultValue, cutoffText, cutoffUnit);
    descriptor.valueFromText = [] (const juce::String& text) { return parseFrequency (text); };
    return descriptor;
}

Desc makeSelector (const char* id, const char* name, juce::StringArray choices)
{
    Desc descriptor;
    descriptor.id = id;
    descriptor.name = name;
    descriptor.kind = phly::core::ParamKind::Selector;
    descriptor.range = juce::NormalisableRange<float> (0.0f, (float) (choices.size() - 1), 1.0f);
    descriptor.defaultValue = 0.0f;
    descriptor.choices = choices;

    descriptor.textFromValue = [choices] (float value)
    {
        return choices[juce::jlimit (0, choices.size() - 1, juce::roundToInt (value))];
    };

    descriptor.valueFromText = [] (const juce::String& text) { return text.getFloatValue(); };
    descriptor.displayValueFromValue = descriptor.textFromValue;

    return descriptor;
}
} // namespace

//==============================================================================
juce::StringArray WaveEngine::getFilterModeChoices()
{
    return { "Low-pass 24", "High-pass 24", "Band-pass 12", "Notch" };
}

juce::StringArray WaveEngine::getLfoWaveChoices()
{
    return { "Sine", "Triangle", "Saw", "Square" };
}

const ModuleType& WaveEngine::getParamType()
{
    static const ModuleType type = []
    {
        ModuleType result;
        result.typeId = "wave";
        result.displayName = "WAVE";
        result.cardColumns = 1;

        result.params = {
            //--- Osilatörler ---------------------------------------------------
            makeKnob ("osc1Position", "Position",
                      juce::NormalisableRange<float> (0.0f, 100.0f, 0.0f), 0.0f,
                      percentText, percentUnit),
            makeKnob ("osc1Octave", "Octave",
                      juce::NormalisableRange<float> (-2.0f, 2.0f, 1.0f), 0.0f,
                      signedInteger, octaveUnit),
            makeKnob ("osc1Fine", "Fine",
                      juce::NormalisableRange<float> (-100.0f, 100.0f, 0.0f), 0.0f,
                      signedInteger, centsUnit, true),
            makeKnob ("osc1Level", "Level",
                      juce::NormalisableRange<float> (0.0f, 100.0f, 0.0f), 100.0f,
                      percentText, percentUnit),

            makeKnob ("osc2Position", "Position",
                      juce::NormalisableRange<float> (0.0f, 100.0f, 0.0f), 50.0f,
                      percentText, percentUnit),
            makeKnob ("osc2Octave", "Octave",
                      juce::NormalisableRange<float> (-2.0f, 2.0f, 1.0f), 0.0f,
                      signedInteger, octaveUnit),
            makeKnob ("osc2Fine", "Fine",
                      juce::NormalisableRange<float> (-100.0f, 100.0f, 0.0f), 0.0f,
                      signedInteger, centsUnit, true),
            makeKnob ("osc2Level", "Level",
                      juce::NormalisableRange<float> (0.0f, 100.0f, 0.0f), 0.0f,
                      percentText, percentUnit),

            makeKnob ("subLevel", "Sub",
                      juce::NormalisableRange<float> (0.0f, 100.0f, 0.0f), 0.0f,
                      percentText, percentUnit),
            makeKnob ("noiseLevel", "Noise",
                      juce::NormalisableRange<float> (0.0f, 100.0f, 0.0f), 0.0f,
                      percentText, percentUnit),

            //--- Filtre --------------------------------------------------------
            makeFrequencyKnob ("cutoff", "Cutoff", 20.0f, 20000.0f, 12000.0f, 0.25f),
            makeKnob ("resonance", "Reso",
                      juce::NormalisableRange<float> (0.0f, 100.0f, 0.0f), 10.0f,
                      percentText, percentUnit),
            makeSelector ("filterMode", "Mode", getFilterModeChoices()),
            makeKnob ("filterEnvAmount", "Env",
                      juce::NormalisableRange<float> (-100.0f, 100.0f, 0.0f), 0.0f,
                      signedInteger, percentUnit, true),
            makeKnob ("filterDrive", "Drive",
                      juce::NormalisableRange<float> (0.0f, 100.0f, 0.0f), 0.0f,
                      percentText, percentUnit),
            makeKnob ("filterKeyTrack", "Key",
                      juce::NormalisableRange<float> (0.0f, 100.0f, 0.0f), 0.0f,
                      percentText, percentUnit),
            makeKnob ("filterVelocity", "Vel",
                      juce::NormalisableRange<float> (0.0f, 100.0f, 0.0f), 0.0f,
                      percentText, percentUnit),

            //--- Filtre zarfı --------------------------------------------------
            makeKnob ("filterAttack", "Attack",
                      juce::NormalisableRange<float> (1.0f, 5000.0f, 0.0f, 0.3f), 5.0f,
                      timeText, timeUnit),
            makeKnob ("filterDecay", "Decay",
                      juce::NormalisableRange<float> (1.0f, 5000.0f, 0.0f, 0.3f), 400.0f,
                      timeText, timeUnit),
            makeKnob ("filterSustain", "Sustain",
                      juce::NormalisableRange<float> (0.0f, 100.0f, 0.0f), 50.0f,
                      percentText, percentUnit),
            makeKnob ("filterRelease", "Release",
                      juce::NormalisableRange<float> (1.0f, 8000.0f, 0.0f, 0.3f), 300.0f,
                      timeText, timeUnit),

            //--- Amp zarfı -----------------------------------------------------
            makeKnob ("ampAttack", "Attack",
                      juce::NormalisableRange<float> (1.0f, 5000.0f, 0.0f, 0.3f), 5.0f,
                      timeText, timeUnit),
            makeKnob ("ampDecay", "Decay",
                      juce::NormalisableRange<float> (1.0f, 5000.0f, 0.0f, 0.3f), 600.0f,
                      timeText, timeUnit),
            makeKnob ("ampSustain", "Sustain",
                      juce::NormalisableRange<float> (0.0f, 100.0f, 0.0f), 80.0f,
                      percentText, percentUnit),
            makeKnob ("ampRelease", "Release",
                      juce::NormalisableRange<float> (1.0f, 8000.0f, 0.0f, 0.3f), 500.0f,
                      timeText, timeUnit),

            //--- LFO -----------------------------------------------------------
            makeSelector ("lfoWave", "Wave", getLfoWaveChoices()),
            makeKnob ("lfoRate", "Rate",
                      juce::NormalisableRange<float> (0.05f, 20.0f, 0.0f, 0.35f), 4.0f,
                      rateText, [] (float) { return juce::String ("Hz"); }),
            makeKnob ("lfoToCutoff", "Cutoff",
                      juce::NormalisableRange<float> (-100.0f, 100.0f, 0.0f), 0.0f,
                      signedInteger, percentUnit, true),
            makeKnob ("lfoToPitch", "Pitch",
                      juce::NormalisableRange<float> (-100.0f, 100.0f, 0.0f), 0.0f,
                      signedInteger, percentUnit, true),
            makeKnob ("lfoToPosition", "Position",
                      juce::NormalisableRange<float> (-100.0f, 100.0f, 0.0f), 0.0f,
                      signedInteger, percentUnit, true),

            //--- Genel ---------------------------------------------------------
            makeKnob ("glide", "Glide",
                      juce::NormalisableRange<float> (0.0f, 2000.0f, 0.0f, 0.35f), 0.0f,
                      timeText, timeUnit),
            makeKnob ("unisonCount", "Unison",
                      juce::NormalisableRange<float> (1.0f, 4.0f, 1.0f), 1.0f,
                      [] (float v) { return juce::String (juce::roundToInt (v)); },
                      [] (float) { return juce::String ("v"); }),
            makeKnob ("unisonDetune", "Detune",
                      juce::NormalisableRange<float> (0.0f, 50.0f, 0.0f), 8.0f,
                      percentText, centsUnit),
            makeKnob ("stereoSpread", "Spread",
                      juce::NormalisableRange<float> (0.0f, 100.0f, 0.0f), 0.0f,
                      percentText, percentUnit),
            makeKnob ("output", "Out",
                      juce::NormalisableRange<float> (-24.0f, 12.0f, 0.0f), 0.0f,
                      signedDecimal, [] (float) { return juce::String ("dB"); }, true)
        };

        return result;
    }();

    return type;
}

juce::AudioProcessorValueTreeState::ParameterLayout WaveEngine::createParameterLayout()
{
    return phly::core::createParameterLayout (getParamType());
}

//==============================================================================
namespace
{
/** Tüm seslerin çaldığı ortak "sound" nesnesi (nota/kanal ayrımı yok). */
struct WaveSound final : public juce::SynthesiserSound
{
    bool appliesToNote (int) override { return true; }
    bool appliesToChannel (int) override { return true; }
};
} // namespace

//==============================================================================
WaveEngine::WaveEngine()
{
    const auto& type = getParamType();

    for (int i = 0; i < numParams; ++i)
        params[(size_t) i].store (type.params[(size_t) i].defaultValue);

    synth.addSound (new WaveSound());

    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new WaveVoice (*this, i));
}

void WaveEngine::prepare (double newSampleRate, int maximumBlockSize)
{
    juce::ignoreUnused (maximumBlockSize);

    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;

    // Wavetable tablolarını MESAJ iş parçacığında kur (ses iş parçacığında
    // ilk nota anında kurulum yapılmasın).
    wave_dsp::WavetableBank::getInstance();

    synth.setCurrentPlaybackSampleRate (sampleRate);

    outputGain.reset (sampleRate, 0.02);
    outputGain.setCurrentAndTargetValue (
        juce::Decibels::decibelsToGain (getParam (WaveEngine::output)));
}

void WaveEngine::reset()
{
    synth.allNotesOff (0, false);
    outputGain.setCurrentAndTargetValue (
        juce::Decibels::decibelsToGain (getParam (WaveEngine::output)));
}

void WaveEngine::render (juce::AudioBuffer<float>& output, const juce::MidiBuffer& midi, int numSamples)
{
    output.clear();

    if (numSamples <= 0 || output.getNumChannels() <= 0)
        return;

    synth.renderNextBlock (output, midi, 0, numSamples);

    outputGain.setTargetValue (juce::Decibels::decibelsToGain (getParam (WaveEngine::output)));

    if (output.getNumChannels() >= 2)
    {
        auto* left = output.getWritePointer (0);
        auto* right = output.getWritePointer (1);

        for (int i = 0; i < numSamples; ++i)
        {
            const auto gain = outputGain.getNextValue();
            left[i] = std::tanh (left[i] * gain);
            right[i] = std::tanh (right[i] * gain);
        }
    }
    else
    {
        auto* data = output.getWritePointer (0);

        for (int i = 0; i < numSamples; ++i)
            data[i] = std::tanh (data[i] * outputGain.getNextValue());
    }

    scopeTap.push (output);
}

void WaveEngine::setParam (int index, float value) noexcept
{
    if (index < 0 || index >= numParams)
        return;

    const auto& range = getParamType().params[(size_t) index].range;
    params[(size_t) index].store (range.snapToLegalValue (value), std::memory_order_relaxed);
}

float WaveEngine::getParam (int index) const noexcept
{
    if (index < 0 || index >= numParams)
        return 0.0f;

    return params[(size_t) index].load (std::memory_order_relaxed);
}

int WaveEngine::getActiveVoiceCount() const noexcept
{
    int count = 0;

    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (synth.getVoice (i)->isVoiceActive())
            ++count;

    return count;
}
} // namespace phly::core
