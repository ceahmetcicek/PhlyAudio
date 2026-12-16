#include "DeEsserModule.h"

#include <cmath>

namespace phly::core
{
namespace
{
    float parseNumber (const juce::String& text, float start, float end)
    {
        return juce::jlimit (start, end, text.retainCharacters ("0123456789.-").getFloatValue());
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

    juce::String frequencyText (float v)
    {
        return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz"
                            : juce::String (juce::roundToInt (v)) + " Hz";
    }
}

//==============================================================================
const ModuleType& DeEsserModule::getStaticType()
{
    static const ModuleType type = []
    {
        ModuleType result;
        result.typeId      = "deesser";
        result.displayName = "DE-ESSER";
        result.cardColumns = 2;
        result.hasGainReductionMeter = true;

        const auto decibels = [] (const juce::String& id, const juce::String& name,
                                  float low, float high, float defaultValue, bool bipolar = false)
        {
            ParamDescriptor p;
            p.id           = id;
            p.name         = name;
            p.kind         = ParamKind::Knob;
            p.range        = { low, high, 0.1f };
            p.defaultValue = defaultValue;
            p.unitLabel    = "dB";
            p.bipolar      = bipolar;
            p.textFromValue = [bipolar] (float v)
            {
                const auto rounded = std::round (v * 10.0f) / 10.0f + 0.0f;
                return (bipolar && rounded >= 0.0f ? "+" : "") + juce::String (rounded, 1) + " dB";
            };
            p.valueFromText = [low, high] (const juce::String& t) { return parseNumber (t, low, high); };
            p.displayValueFromValue = [bipolar] (float v)
            {
                const auto rounded = std::round (v * 10.0f) / 10.0f + 0.0f;
                return (bipolar && rounded >= 0.0f ? "+" : "") + juce::String (rounded, 1);
            };
            p.displayUnitFromValue = [] (float) { return juce::String ("dB"); };
            return p;
        };

        const auto milliseconds = [] (const juce::String& id, const juce::String& name,
                                      float low, float high, float defaultValue, float skew)
        {
            ParamDescriptor p;
            p.id           = id;
            p.name         = name;
            p.kind         = ParamKind::Knob;
            p.range        = juce::NormalisableRange<float> (low, high, 0.01f, skew);
            p.defaultValue = defaultValue;
            p.unitLabel    = "ms";
            p.textFromValue = [] (float v)
            {
                return v < 10.0f ? juce::String (v, 2) + " ms"
                                 : juce::String (juce::roundToInt (v)) + " ms";
            };
            p.valueFromText = [low, high] (const juce::String& t) { return parseNumber (t, low, high); };
            p.displayValueFromValue = [] (float v)
            {
                return v < 10.0f ? juce::String (v, 2) : juce::String (juce::roundToInt (v));
            };
            p.displayUnitFromValue = [] (float) { return juce::String ("ms"); };
            return p;
        };

        ParamDescriptor frequencyParam;
        frequencyParam.id           = "frequency";
        frequencyParam.name         = "Frequency";
        frequencyParam.kind         = ParamKind::Knob;
        frequencyParam.range        = juce::NormalisableRange<float> (2000.0f, 12000.0f, 1.0f, 0.5f);
        frequencyParam.defaultValue = 6000.0f;
        frequencyParam.unitLabel    = "Hz";
        frequencyParam.textFromValue = [] (float v) { return frequencyText (v); };
        frequencyParam.valueFromText = [] (const juce::String& t)
        {
            return parseNumber (t, 2000.0f, 12000.0f);
        };
        frequencyParam.displayValueFromValue = [] (float v)
        {
            return v >= 1000.0f ? juce::String (v / 1000.0f, 1) : juce::String (juce::roundToInt (v));
        };
        frequencyParam.displayUnitFromValue = [] (float v)
        {
            return juce::String (v >= 1000.0f ? "kHz" : "Hz");
        };
        result.params.push_back (std::move (frequencyParam));

        result.params.push_back (decibels ("threshold", "Threshold", -60.0f, 0.0f, -30.0f));
        result.params.push_back (decibels ("range", "Range", 0.0f, 24.0f, 12.0f));
        result.params.push_back (milliseconds ("attack", "Attack", 0.1f, 20.0f, 1.0f, 0.4f));
        result.params.push_back (milliseconds ("release", "Release", 20.0f, 500.0f, 80.0f, 0.5f));
        result.params.push_back (decibels ("output", "Output", -12.0f, 12.0f, 0.0f, true));

        ParamDescriptor listenParam;
        listenParam.id           = "listen";
        listenParam.name         = "Listen";
        listenParam.kind         = ParamKind::Toggle;
        listenParam.defaultValue = 0.0f;
        result.params.push_back (std::move (listenParam));

        return result;
    }();

    return type;
}

//==============================================================================
DeEsserModule::DeEsserModule()
    : Module (getStaticType())
{
}

void DeEsserModule::prepare (double sampleRate, int /*maxBlockSize*/)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    outputSmoothed.reset (currentSampleRate, 0.02);
    outputSmoothed.setCurrentAndTargetValue (
        juce::Decibels::decibelsToGain (getParam (output)));

    reset();
}

void DeEsserModule::reset()
{
    lowState1.fill (0.0f);
    lowState2.fill (0.0f);
    currentReductionDb = 0.0f;
    publishedReductionDb.store (0.0f, std::memory_order_relaxed);
    outputSmoothed.setCurrentAndTargetValue (
        juce::Decibels::decibelsToGain (getParam (output)));
}

float DeEsserModule::getGainReductionDb() const noexcept
{
    return publishedReductionDb.load (std::memory_order_relaxed);
}

//==============================================================================
void DeEsserModule::process (juce::AudioBuffer<float>& buffer)
{
    const auto numSamples  = buffer.getNumSamples();
    const auto numChannels = juce::jmin (2, buffer.getNumChannels());

    if (numSamples <= 0 || numChannels <= 0)
        return;

    outputSmoothed.setTargetValue (juce::Decibels::decibelsToGain (getParam (output)));

    const auto thresholdDb = getParam (threshold);
    const auto rangeDb     = getParam (range);
    const auto attackCoeff = timeCoefficient (getParam (attack), currentSampleRate);
    const auto releaseCoeff = timeCoefficient (getParam (release), currentSampleRate);
    const auto listenOn    = getParam (listen) >= 0.5f;

    // İki kutuplu alçak geçiren; HP = giriş - LP (tamamlayıcı).
    const auto cutoff = juce::jlimit (20.0f, (float) (currentSampleRate * 0.45),
                                      getParam (frequency));
    const auto lpCoeff = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi
                                                  * (double) cutoff / currentSampleRate));

    auto* const* channels = buffer.getArrayOfWritePointers();
    float worstReduction = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        std::array<float, 2> highBand { 0.0f, 0.0f };
        float detector = 0.0f;

        for (int channel = 0; channel < numChannels; ++channel)
        {
            const auto input = channels[channel][i];

            auto& low1 = lowState1[(size_t) channel];
            auto& low2 = lowState2[(size_t) channel];

            low1 += lpCoeff * (input - low1);
            low2 += lpCoeff * (low1 - low2);

            highBand[(size_t) channel] = input - low2;
            detector = juce::jmax (detector, std::abs (highBand[(size_t) channel]));
        }

        const auto detectorDb = gainToDb (detector);
        const auto targetReduction = juce::jlimit (0.0f, rangeDb, detectorDb - thresholdDb);

        const auto coeff = targetReduction > currentReductionDb ? attackCoeff : releaseCoeff;
        currentReductionDb += (targetReduction - currentReductionDb) * (1.0f - coeff);

        worstReduction = juce::jmax (worstReduction, currentReductionDb);

        const auto bandGain = juce::Decibels::decibelsToGain (-currentReductionDb);
        const auto outputGain = outputSmoothed.getNextValue();

        for (int channel = 0; channel < numChannels; ++channel)
        {
            const auto low = lowState2[(size_t) channel];
            const auto high = highBand[(size_t) channel] * bandGain;

            const auto sample = listenOn ? high : low + high;
            channels[channel][i] = sample * outputGain;
        }
    }

    publishedReductionDb.store (worstReduction, std::memory_order_relaxed);
}
} // namespace phly::core
