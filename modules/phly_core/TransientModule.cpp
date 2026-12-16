#include "TransientModule.h"

#include <cmath>

namespace phly::core
{
namespace
{
    float parseNumber (const juce::String& text, float start, float end)
    {
        return juce::jlimit (start, end, text.retainCharacters ("0123456789.-").getFloatValue());
    }

    juce::String signedPercent (float v)
    {
        const auto rounded = juce::roundToInt (v);
        return (rounded >= 0 ? "+" : "") + juce::String (rounded);
    }

    float timeCoefficient (float milliseconds, double sampleRate) noexcept
    {
        const auto samples = juce::jmax (1.0, (double) milliseconds * 0.001 * sampleRate);
        return (float) std::exp (-1.0 / samples);
    }

    float gainToDb (float gain) noexcept
    {
        return gain > 1.0e-6f ? 20.0f * std::log10 (gain) : -120.0f;
    }
}

//==============================================================================
const ModuleType& TransientModule::getStaticType()
{
    static const ModuleType type = []
    {
        ModuleType result;
        result.typeId      = "transient";
        result.displayName = "TRANSIENT";
        result.cardColumns = 2;

        const auto percent = [] (const juce::String& id, const juce::String& name)
        {
            ParamDescriptor p;
            p.id           = id;
            p.name         = name;
            p.kind         = ParamKind::Knob;
            p.range        = { -100.0f, 100.0f, 1.0f };
            p.defaultValue = 0.0f;
            p.unitLabel    = "%";
            p.bipolar      = true;
            p.textFromValue = [] (float v) { return signedPercent (v) + " %"; };
            p.valueFromText = [] (const juce::String& t) { return parseNumber (t, -100.0f, 100.0f); };
            p.displayValueFromValue = [] (float v) { return signedPercent (v); };
            p.displayUnitFromValue = [] (float) { return juce::String ("%"); };
            return p;
        };

        result.params.push_back (percent ("attack", "Attack"));
        result.params.push_back (percent ("sustain", "Sustain"));

        ParamDescriptor sensitivity;
        sensitivity.id           = "sensitivity";
        sensitivity.name         = "Sensitivity";
        sensitivity.kind         = ParamKind::Knob;
        sensitivity.range        = { -80.0f, 0.0f, 0.1f };
        sensitivity.defaultValue = -60.0f;
        sensitivity.unitLabel    = "dB";
        sensitivity.textFromValue = [] (float v)
        {
            return juce::String (juce::roundToInt (v)) + " dB";
        };
        sensitivity.valueFromText = [] (const juce::String& t)
        {
            return parseNumber (t, -80.0f, 0.0f);
        };
        sensitivity.displayValueFromValue = [] (float v)
        {
            return juce::String (juce::roundToInt (v));
        };
        sensitivity.displayUnitFromValue = [] (float) { return juce::String ("dB"); };
        result.params.push_back (std::move (sensitivity));

        ParamDescriptor output;
        output.id           = "output";
        output.name         = "Output";
        output.kind         = ParamKind::Knob;
        output.range        = { -12.0f, 12.0f, 0.1f };
        output.defaultValue = 0.0f;
        output.unitLabel    = "dB";
        output.bipolar      = true;
        output.textFromValue = [] (float v)
        {
            const auto rounded = std::round (v * 10.0f) / 10.0f + 0.0f;
            return (rounded >= 0.0f ? "+" : "") + juce::String (rounded, 1) + " dB";
        };
        output.valueFromText = [] (const juce::String& t)
        {
            return parseNumber (t, -12.0f, 12.0f);
        };
        output.displayValueFromValue = [] (float v)
        {
            const auto rounded = std::round (v * 10.0f) / 10.0f + 0.0f;
            return (rounded >= 0.0f ? "+" : "") + juce::String (rounded, 1);
        };
        output.displayUnitFromValue = [] (float) { return juce::String ("dB"); };
        result.params.push_back (std::move (output));

        return result;
    }();

    return type;
}

//==============================================================================
TransientModule::TransientModule()
    : Module (getStaticType())
{
}

void TransientModule::prepare (double sampleRate, int /*maxBlockSize*/)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    outputSmoothed.reset (currentSampleRate, 0.02);
    outputSmoothed.setCurrentAndTargetValue (
        juce::Decibels::decibelsToGain (getParam (output)));

    reset();
}

void TransientModule::reset()
{
    fastEnvelope = 0.0f;
    slowEnvelope = 0.0f;
    activeAmount = 0.0f;
    outputSmoothed.setCurrentAndTargetValue (
        juce::Decibels::decibelsToGain (getParam (output)));
}

//==============================================================================
void TransientModule::process (juce::AudioBuffer<float>& buffer)
{
    const auto numSamples  = buffer.getNumSamples();
    const auto numChannels = juce::jmin (2, buffer.getNumChannels());

    if (numSamples <= 0 || numChannels <= 0)
        return;

    outputSmoothed.setTargetValue (juce::Decibels::decibelsToGain (getParam (output)));

    const auto attackAmount  = getParam (attack);
    const auto sustainAmount = getParam (sustain);
    const auto sensitivityDb = getParam (sensitivity);

    const auto fastRelease = timeCoefficient (30.0f, currentSampleRate);
    const auto slowAttack  = timeCoefficient (12.0f, currentSampleRate);
    const auto slowRelease = timeCoefficient (220.0f, currentSampleRate);
    const auto activeCoeff = timeCoefficient (10.0f, currentSampleRate);

    auto* const* channels = buffer.getArrayOfWritePointers();

    for (int i = 0; i < numSamples; ++i)
    {
        // --- Algılayıcı: stereo bağlı tepe -------------------------------
        float detector = 0.0f;

        for (int channel = 0; channel < numChannels; ++channel)
            detector = juce::jmax (detector, std::abs (channels[channel][i]));

        // Hızlı zarf anında yükselir, 30 ms'de düşer; yavaş zarf 12/220 ms.
        fastEnvelope = detector > fastEnvelope
                           ? detector
                           : fastEnvelope * fastRelease + detector * (1.0f - fastRelease);

        const auto slowCoeff = detector > slowEnvelope ? slowAttack : slowRelease;
        slowEnvelope = slowEnvelope * slowCoeff + detector * (1.0f - slowCoeff);

        const auto attackDrive = fastEnvelope > 1.0e-6f
                                     ? juce::jlimit (0.0f, 1.0f,
                                                     (fastEnvelope - slowEnvelope) / fastEnvelope)
                                     : 0.0f;
        const auto sustainDrive = slowEnvelope > 1.0e-6f
                                      ? juce::jlimit (0.0f, 1.0f,
                                                      (slowEnvelope - fastEnvelope) / slowEnvelope)
                                      : 0.0f;

        // Tam ölçek ±12 dB: 100% -> 12 dB.
        const auto attackDb  = attackAmount * 0.12f * attackDrive;
        const auto sustainDb = sustainAmount * 0.12f * sustainDrive;

        const auto shapedGain = juce::Decibels::decibelsToGain (attackDb + sustainDb);

        // Hassasiyet: eşiğin altında yumuşakça nötrleş.
        const auto slowDb = gainToDb (slowEnvelope);
        const auto targetActive = juce::jlimit (0.0f, 1.0f,
                                                (slowDb - (sensitivityDb - 6.0f)) / 12.0f);
        activeAmount = activeAmount * activeCoeff + targetActive * (1.0f - activeCoeff);

        const auto gain = 1.0f + (shapedGain - 1.0f) * activeAmount;
        const auto outputGain = outputSmoothed.getNextValue();

        for (int channel = 0; channel < numChannels; ++channel)
            channels[channel][i] *= gain * outputGain;
    }
}
} // namespace phly::core
