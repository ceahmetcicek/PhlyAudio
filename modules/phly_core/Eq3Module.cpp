#include "Eq3Module.h"

#include <cmath>

namespace phly::core
{
namespace
{
    constexpr phly::eq_dsp::Shape shapes[3] { phly::eq_dsp::Shape::lowShelf,
                                              phly::eq_dsp::Shape::bell,
                                              phly::eq_dsp::Shape::highShelf };

    juce::NormalisableRange<float> logRange (float start, float end)
    {
        juce::NormalisableRange<float> range { start, end };
        range.setSkewForCentre (std::sqrt (start * end)); // knob ortası = geometrik orta
        return range;
    }

    /** "+3.5" / "-6.0" / "+0.0" (yuvarla, −0'ı +0 yap). */
    juce::String formatGainDisplay (float value)
    {
        const auto rounded = std::round (value * 10.0f) / 10.0f + 0.0f;
        return (rounded >= 0.0f ? "+" : "") + juce::String (rounded, 1);
    }

    /** "120" / "1.26" — birim ayrı (Hz/kHz). */
    juce::String formatFrequencyValue (float hz)
    {
        return hz < 999.5f ? juce::String (juce::roundToInt (hz)) : juce::String (hz / 1000.0f, 2);
    }

    juce::String formatFrequencyUnit (float hz)
    {
        return hz < 999.5f ? juce::String ("Hz") : juce::String ("kHz");
    }

    juce::String formatFrequencyText (float hz)
    {
        return formatFrequencyValue (hz) + " " + formatFrequencyUnit (hz);
    }

    /** "5k", "5.00 kHz", "480 Hz", "480" kabul edilir. */
    float parseFrequency (const juce::String& text, float start, float end)
    {
        const auto trimmed = text.trim();
        const auto multiplier = trimmed.containsIgnoreCase ("k") ? 1000.0f : 1.0f;
        return juce::jlimit (start, end, trimmed.getFloatValue() * multiplier);
    }

    ParamDescriptor makeGainParam (const juce::String& id, const juce::String& name)
    {
        ParamDescriptor param;
        param.id           = id;
        param.name         = name;
        param.kind         = ParamKind::Knob;
        param.range        = { -12.0f, 12.0f, 0.1f };
        param.defaultValue = 0.0f;
        param.unitLabel    = "dB";
        param.bipolar      = true; // yay 0 dB'den çizilir
        param.textFromValue = [] (float value) { return formatGainDisplay (value) + " dB"; };
        param.valueFromText = [] (const juce::String& text)
        {
            return juce::jlimit (-12.0f, 12.0f, text.retainCharacters ("0123456789.-").getFloatValue());
        };
        param.displayValueFromValue = [] (float value) { return formatGainDisplay (value); };
        param.displayUnitFromValue  = [] (float) { return juce::String ("dB"); };
        return param;
    }

    ParamDescriptor makeFrequencyParam (const juce::String& id, const juce::String& name,
                                        float start, float end, float defaultHz)
    {
        ParamDescriptor param;
        param.id           = id;
        param.name         = name;
        param.kind         = ParamKind::Knob;
        param.range        = logRange (start, end);
        param.defaultValue = defaultHz;
        param.unitLabel    = "Hz";
        param.textFromValue = [] (float value) { return formatFrequencyText (value); };
        param.valueFromText = [start, end] (const juce::String& text) { return parseFrequency (text, start, end); };
        param.displayValueFromValue = [] (float value) { return formatFrequencyValue (value); };
        param.displayUnitFromValue  = [] (float value) { return formatFrequencyUnit (value); };
        return param;
    }
}

//==============================================================================
const ModuleType& Eq3Module::getStaticType()
{
    static const ModuleType type = []
    {
        ModuleType result;
        result.typeId      = "eq3";
        result.displayName = "EQ3";
        result.cardColumns = 3; // üst sıra kazançlar, alt sıra frekanslar

        // Sıra kart ızgarasını belirler: önce üç kazanç, sonra üç frekans.
        result.params.push_back (makeGainParam ("low", "Low"));
        result.params.push_back (makeGainParam ("mid", "Mid"));
        result.params.push_back (makeGainParam ("high", "High"));
        result.params.push_back (makeFrequencyParam ("lowfreq", "Low Freq", 30.0f, 500.0f, 120.0f));
        result.params.push_back (makeFrequencyParam ("midfreq", "Mid Freq", 200.0f, 8000.0f, 1000.0f));
        result.params.push_back (makeFrequencyParam ("highfreq", "High Freq", 2000.0f, 16000.0f, 8000.0f));

        return result;
    }();

    return type;
}

//==============================================================================
Eq3Module::Eq3Module()
    : Module (getStaticType())
{
}

void Eq3Module::prepare (double sampleRate, int)
{
    currentSampleRate = sampleRate;

    for (int b = 0; b < numBands; ++b)
    {
        gainSmoothers[(size_t) b].reset (sampleRate, 0.02);
        gainSmoothers[(size_t) b].setCurrentAndTargetValue (getParam (lowGain + b));

        frequencySmoothers[(size_t) b].reset (sampleRate, 0.02);
        frequencySmoothers[(size_t) b].setCurrentAndTargetValue (getParam (lowFreq + b));
    }

    for (auto& channel : states)
        channel.fill ({});

    updateCoefficients();
}

void Eq3Module::reset()
{
    for (int b = 0; b < numBands; ++b)
    {
        gainSmoothers[(size_t) b].setCurrentAndTargetValue (gainSmoothers[(size_t) b].getTargetValue());
        frequencySmoothers[(size_t) b].setCurrentAndTargetValue (frequencySmoothers[(size_t) b].getTargetValue());
    }

    for (auto& channel : states)
        channel.fill ({});

    updateCoefficients();
}

void Eq3Module::updateCoefficients()
{
    for (int b = 0; b < numBands; ++b)
        coefficients[(size_t) b] = phly::eq_dsp::makeCoefficients (shapes[b],
                                                                   frequencySmoothers[(size_t) b].getCurrentValue(),
                                                                   gainSmoothers[(size_t) b].getCurrentValue(),
                                                                   b == 1 ? midQ : shelfQ,
                                                                   currentSampleRate);
}

void Eq3Module::process (juce::AudioBuffer<float>& buffer)
{
    const auto numSamples  = buffer.getNumSamples();
    const auto numChannels = juce::jmin (buffer.getNumChannels(), 2);

    if (numSamples <= 0 || numChannels <= 0)
        return;

    bool smoothing = false;

    for (int b = 0; b < numBands; ++b)
    {
        gainSmoothers[(size_t) b].setTargetValue (getParam (lowGain + b));
        frequencySmoothers[(size_t) b].setTargetValue (getParam (lowFreq + b));
        smoothing = smoothing || gainSmoothers[(size_t) b].isSmoothing()
                              || frequencySmoothers[(size_t) b].isSmoothing();
    }

    // Rampa yokken katsayılar blok başına bir kez; rampa sürerken 16 örnekte bir.
    const int interval = smoothing ? coefficientInterval : numSamples;

    for (int start = 0; start < numSamples; start += interval)
    {
        const int length = juce::jmin (interval, numSamples - start);

        if (smoothing)
        {
            for (int b = 0; b < numBands; ++b)
            {
                gainSmoothers[(size_t) b].skip (length);
                frequencySmoothers[(size_t) b].skip (length);
            }

            updateCoefficients();
        }

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* data = buffer.getWritePointer (ch, start);
            auto& channelStates = states[(size_t) ch];

            for (int i = 0; i < length; ++i)
            {
                auto sample = data[i];

                for (int b = 0; b < numBands; ++b)
                    sample = phly::eq_dsp::process (sample, channelStates[(size_t) b], coefficients[(size_t) b]);

                data[i] = sample;
            }
        }
    }

    for (auto& channel : states)
        for (auto& state : channel)
            phly::eq_dsp::snapToZero (state);
}
} // namespace phly::core
