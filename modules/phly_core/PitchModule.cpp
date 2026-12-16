#include "PitchModule.h"

#include <cmath>

#include "FractionalDelay.h"

namespace phly::core
{
namespace
{
    float parseNumber (const juce::String& text, float start, float end)
    {
        return juce::jlimit (start, end, text.retainCharacters ("0123456789.-").getFloatValue());
    }

    juce::String signedInteger (float v)
    {
        const auto rounded = juce::roundToInt (v);
        return (rounded >= 0 ? "+" : "") + juce::String (rounded);
    }

    juce::String frequencyText (float v)
    {
        return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz"
                            : juce::String (juce::roundToInt (v)) + " Hz";
    }
}

//==============================================================================
const ModuleType& PitchModule::getStaticType()
{
    static const ModuleType type = []
    {
        ModuleType result;
        result.typeId      = "pitch";
        result.displayName = "PITCH";
        result.cardColumns = 3;

        ParamDescriptor semitoneParam;
        semitoneParam.id           = "semitones";
        semitoneParam.name         = "Semitones";
        semitoneParam.kind         = ParamKind::Knob;
        semitoneParam.range        = { -24.0f, 24.0f, 1.0f };
        semitoneParam.defaultValue = 0.0f;
        semitoneParam.unitLabel    = "st";
        semitoneParam.bipolar      = true;
        semitoneParam.textFromValue = [] (float v) { return signedInteger (v) + " st"; };
        semitoneParam.valueFromText = [] (const juce::String& t)
        {
            return parseNumber (t, -24.0f, 24.0f);
        };
        semitoneParam.displayValueFromValue = [] (float v) { return signedInteger (v); };
        semitoneParam.displayUnitFromValue = [] (float) { return juce::String ("st"); };
        result.params.push_back (std::move (semitoneParam));

        ParamDescriptor centParam;
        centParam.id           = "cents";
        centParam.name         = "Cents";
        centParam.kind         = ParamKind::Knob;
        centParam.range        = { -100.0f, 100.0f, 1.0f };
        centParam.defaultValue = 0.0f;
        centParam.unitLabel    = "ct";
        centParam.bipolar      = true;
        centParam.textFromValue = [] (float v) { return signedInteger (v) + " ct"; };
        centParam.valueFromText = [] (const juce::String& t)
        {
            return parseNumber (t, -100.0f, 100.0f);
        };
        centParam.displayValueFromValue = [] (float v) { return signedInteger (v); };
        centParam.displayUnitFromValue = [] (float) { return juce::String ("ct"); };
        result.params.push_back (std::move (centParam));

        ParamDescriptor windowParam;
        windowParam.id           = "window";
        windowParam.name         = "Window";
        windowParam.kind         = ParamKind::Knob;
        windowParam.range        = juce::NormalisableRange<float> (10.0f, 100.0f, 0.1f, 0.7f);
        windowParam.defaultValue = 50.0f;
        windowParam.unitLabel    = "ms";
        windowParam.textFromValue = [] (float v)
        {
            return juce::String (std::round (v * 10.0f) / 10.0f + 0.0f, 1) + " ms";
        };
        windowParam.valueFromText = [] (const juce::String& t)
        {
            return parseNumber (t, 10.0f, 100.0f);
        };
        windowParam.displayValueFromValue = [] (float v)
        {
            return juce::String (std::round (v * 10.0f) / 10.0f + 0.0f, 1);
        };
        windowParam.displayUnitFromValue = [] (float) { return juce::String ("ms"); };
        result.params.push_back (std::move (windowParam));

        ParamDescriptor toneParam;
        toneParam.id           = "tone";
        toneParam.name         = "Tone";
        toneParam.kind         = ParamKind::Knob;
        toneParam.range        = juce::NormalisableRange<float> (500.0f, 20000.0f, 1.0f, 0.25f);
        toneParam.defaultValue = 20000.0f;
        toneParam.unitLabel    = "Hz";
        toneParam.textFromValue = [] (float v) { return frequencyText (v); };
        toneParam.valueFromText = [] (const juce::String& t)
        {
            return parseNumber (t, 500.0f, 20000.0f);
        };
        toneParam.displayValueFromValue = [] (float v)
        {
            return v >= 1000.0f ? juce::String (v / 1000.0f, 1) : juce::String (juce::roundToInt (v));
        };
        toneParam.displayUnitFromValue = [] (float v)
        {
            return juce::String (v >= 1000.0f ? "kHz" : "Hz");
        };
        result.params.push_back (std::move (toneParam));

        ParamDescriptor mixParam;
        mixParam.id           = "mix";
        mixParam.name         = "Mix";
        mixParam.kind         = ParamKind::Knob;
        mixParam.range        = { 0.0f, 100.0f, 1.0f };
        mixParam.defaultValue = 100.0f;
        mixParam.unitLabel    = "%";
        mixParam.textFromValue = [] (float v)
        {
            return juce::String (juce::roundToInt (v)) + " %";
        };
        mixParam.valueFromText = [] (const juce::String& t)
        {
            return parseNumber (t, 0.0f, 100.0f);
        };
        mixParam.displayValueFromValue = [] (float v)
        {
            return juce::String (juce::roundToInt (v));
        };
        mixParam.displayUnitFromValue = [] (float) { return juce::String ("%"); };
        result.params.push_back (std::move (mixParam));

        ParamDescriptor outputParam;
        outputParam.id           = "output";
        outputParam.name         = "Output";
        outputParam.kind         = ParamKind::Knob;
        outputParam.range        = { -12.0f, 12.0f, 0.1f };
        outputParam.defaultValue = 0.0f;
        outputParam.unitLabel    = "dB";
        outputParam.bipolar      = true;
        outputParam.textFromValue = [] (float v)
        {
            const auto rounded = std::round (v * 10.0f) / 10.0f + 0.0f;
            return (rounded >= 0.0f ? "+" : "") + juce::String (rounded, 1) + " dB";
        };
        outputParam.valueFromText = [] (const juce::String& t)
        {
            return parseNumber (t, -12.0f, 12.0f);
        };
        outputParam.displayValueFromValue = [] (float v)
        {
            const auto rounded = std::round (v * 10.0f) / 10.0f + 0.0f;
            return (rounded >= 0.0f ? "+" : "") + juce::String (rounded, 1);
        };
        outputParam.displayUnitFromValue = [] (float) { return juce::String ("dB"); };
        result.params.push_back (std::move (outputParam));

        return result;
    }();

    return type;
}

//==============================================================================
PitchModule::PitchModule()
    : Module (getStaticType())
{
}

void PitchModule::prepare (double sampleRate, int /*maxBlockSize*/)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    const auto lineLength = (int) (2.0 * (double) maxWindowMs * 0.001 * currentSampleRate) + 8;

    for (auto& line : lines)
        line.assign ((size_t) lineLength, 0.0f);

    windowSamples.reset (currentSampleRate, 0.05);
    toneCoefficient.reset (currentSampleRate, 0.02);
    mixAmount.reset (currentSampleRate, 0.02);
    outputGain.reset (currentSampleRate, 0.02);

    windowSamples.setCurrentAndTargetValue (
        getParam (window) * 0.001f * (float) currentSampleRate);

    const auto cutoff = juce::jlimit (20.0f, (float) (currentSampleRate * 0.45),
                                      getParam (tone));
    toneCoefficient.setCurrentAndTargetValue (
        (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi
                                 * (double) cutoff / currentSampleRate)));

    mixAmount.setCurrentAndTargetValue (getParam (mix) * 0.01f);
    outputGain.setCurrentAndTargetValue (
        juce::Decibels::decibelsToGain (getParam (output)));

    reset();
}

void PitchModule::reset()
{
    for (auto& line : lines)
        std::fill (line.begin(), line.end(), 0.0f);

    writeIndex = 0;
    phase = 0.0;
    toneState.fill (0.0f);

    windowSamples.setCurrentAndTargetValue (
        getParam (window) * 0.001f * (float) currentSampleRate);
    mixAmount.setCurrentAndTargetValue (getParam (mix) * 0.01f);
    outputGain.setCurrentAndTargetValue (
        juce::Decibels::decibelsToGain (getParam (output)));
}

//==============================================================================
void PitchModule::process (juce::AudioBuffer<float>& buffer)
{
    const auto numSamples  = buffer.getNumSamples();
    const auto numChannels = juce::jmin (2, buffer.getNumChannels());

    if (numSamples <= 0 || numChannels <= 0 || lines[0].empty())
        return;

    const auto semitoneAmount = getParam (semitones);
    const auto centAmount     = getParam (cents) * 0.01f;
    const auto shift          = semitoneAmount + centAmount;
    const auto active         = std::abs (shift) > 0.001f;
    const auto ratio          = std::pow (2.0, (double) shift / 12.0);

    windowSamples.setTargetValue (
        juce::jmax (4.0f, getParam (window) * 0.001f * (float) currentSampleRate));

    const auto cutoff = juce::jlimit (20.0f, (float) (currentSampleRate * 0.45),
                                      getParam (tone));
    toneCoefficient.setTargetValue (
        (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi
                                 * (double) cutoff / currentSampleRate)));

    mixAmount.setTargetValue (getParam (mix) * 0.01f);
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (getParam (output)));

    const auto lineLength = (int) lines[0].size();
    auto* const* channels = buffer.getArrayOfWritePointers();

    for (int i = 0; i < numSamples; ++i)
    {
        const auto window = juce::jmax (4.0f, windowSamples.getNextValue());
        const auto toneCoeff = toneCoefficient.getNextValue();
        const auto mix = mixAmount.getNextValue();
        const auto outGain = outputGain.getNextValue();

        std::array<float, 2> input { 0.0f, 0.0f };
        std::array<float, 2> wet { 0.0f, 0.0f };

        for (int channel = 0; channel < numChannels; ++channel)
        {
            input[(size_t) channel] = channels[channel][i];
            lines[(size_t) channel][(size_t) writeIndex] = input[(size_t) channel];
        }

        if (active)
        {
            // Perde yukarı: okuma kafası yazmadan hızlıdır -> gecikme azalır.
            phase -= (ratio - 1.0) / (double) window;
            phase -= std::floor (phase);

            const auto p1 = (float) phase;
            auto p2 = p1 + 0.5f;

            if (p2 >= 1.0f)
                p2 -= 1.0f;

            const auto delay1 = 2.0f + p1 * window;
            const auto delay2 = 2.0f + p2 * window;
            const auto gain1 = 1.0f - std::abs (2.0f * p1 - 1.0f);
            const auto gain2 = 1.0f - gain1;

            for (int channel = 0; channel < numChannels; ++channel)
            {
                const auto& line = lines[(size_t) channel];
                const auto a = fractional_delay::read (line, writeIndex, delay1);
                const auto b = fractional_delay::read (line, writeIndex, delay2);
                auto filtered = a * gain1 + b * gain2;

                auto& state = toneState[(size_t) channel];
                state += toneCoeff * (filtered - state);
                wet[(size_t) channel] = state;
            }
        }
        else
        {
            for (int channel = 0; channel < numChannels; ++channel)
            {
                auto& state = toneState[(size_t) channel];
                state += toneCoeff * (input[(size_t) channel] - state);
                wet[(size_t) channel] = input[(size_t) channel];
            }
        }

        for (int channel = 0; channel < numChannels; ++channel)
        {
            const auto mixed = input[(size_t) channel] * (1.0f - mix)
                               + wet[(size_t) channel] * mix;
            channels[channel][i] = mixed * outGain;
        }

        if (++writeIndex >= lineLength)
            writeIndex = 0;
    }
}
} // namespace phly::core
