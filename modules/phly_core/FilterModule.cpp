#include "FilterModule.h"

namespace phly::core
{
//==============================================================================
const ModuleType& FilterModule::getStaticType()
{
    static const ModuleType type = []
    {
        ModuleType result;
        result.typeId      = "filter";
        result.displayName = "FILTER";

        // Cutoff: 20 Hz ... 20 kHz, log ölçek (knob ortası ~632 Hz).
        // Varsayılan 20 kHz: plugin takıldığında sesi değiştirmez ("tam açık").
        ParamDescriptor cutoffParam;
        cutoffParam.id   = "cutoff";
        cutoffParam.name = "Cutoff";
        cutoffParam.kind = ParamKind::Knob;
        cutoffParam.range = []
        {
            juce::NormalisableRange<float> range { 20.0f, 20000.0f };
            range.setSkewForCentre (632.45553f); // sqrt(20 x 20000)
            return range;
        }();
        cutoffParam.defaultValue = 20000.0f;
        cutoffParam.textFromValue = [] (float value)
        {
            const auto hz = juce::roundToInt (value);
            return hz < 1000 ? juce::String (hz) + " Hz"
                             : juce::String (value / 1000.0f, 2) + " kHz";
        };
        cutoffParam.valueFromText = [] (const juce::String& text)
        {
            // "5k", "5.00 kHz", "480 Hz" gibi girişleri kabul et.
            const auto trimmed    = text.trim();
            const auto multiplier = trimmed.containsIgnoreCase ("k") ? 1000.0f : 1.0f;
            return juce::jlimit (20.0f, 20000.0f, trimmed.getFloatValue() * multiplier);
        };
        cutoffParam.displayValueFromValue = [] (float value)
        {
            const auto hz = juce::roundToInt (value);
            return hz < 1000 ? juce::String (hz)
                             : juce::String (value / 1000.0f, 2);
        };
        cutoffParam.displayUnitFromValue = [] (float value)
        {
            return juce::roundToInt (value) < 1000 ? juce::String ("Hz") : juce::String ("kHz");
        };
        result.params.push_back (std::move (cutoffParam));

        // Resonance: %0 ... %100 (DSP'de Q = 0.707 ... 10 üstel haritası).
        ParamDescriptor resonanceParam;
        resonanceParam.id           = "resonance";
        resonanceParam.name         = "Resonance";
        resonanceParam.kind         = ParamKind::Knob;
        resonanceParam.range        = { 0.0f, 100.0f, 1.0f };
        resonanceParam.defaultValue = 0.0f;
        resonanceParam.textFromValue = [] (float value)
        {
            return juce::String (juce::roundToInt (value)) + "%";
        };
        resonanceParam.valueFromText = [] (const juce::String& text)
        {
            return juce::jlimit (0.0f, 100.0f, text.getFloatValue());
        };
        resonanceParam.displayValueFromValue = [] (float value)
        {
            return juce::String (juce::roundToInt (value));
        };
        resonanceParam.displayUnitFromValue = [] (float) { return juce::String ("%"); };
        result.params.push_back (std::move (resonanceParam));

        // Mode: LP / HP (geçiş, çıkışlar harmanlanarak tıksız yapılır).
        ParamDescriptor modeParam;
        modeParam.id           = "mode";
        modeParam.name         = "Mode";
        modeParam.kind         = ParamKind::Selector;
        modeParam.range        = { 0.0f, 1.0f, 1.0f };
        modeParam.defaultValue = 0.0f;
        modeParam.choices      = { "Low-pass", "High-pass" };
        result.params.push_back (std::move (modeParam));

        return result;
    }();

    return type;
}

//==============================================================================
FilterModule::FilterModule()
    : Module (getStaticType())
{
}

void FilterModule::prepare (double sampleRate, int)
{
    currentSampleRate = sampleRate;

    // 20 ms yumuşatma rampaları (marka standardı).
    cutoffSmoother.reset (sampleRate, 0.02);
    kSmoother.reset (sampleRate, 0.02);
    modeSmoother.reset (sampleRate, 0.02);

    cutoffSmoother.setCurrentAndTargetValue (getParam (cutoff));
    kSmoother.setCurrentAndTargetValue (phly::filter_dsp::resonanceToK (getParam (resonance) * 0.01f));
    modeSmoother.setCurrentAndTargetValue (getParam (mode) > 0.5f ? 1.0f : 0.0f);

    for (auto& channel : channelState)
        channel = {};
}

void FilterModule::reset()
{
    cutoffSmoother.setCurrentAndTargetValue (cutoffSmoother.getTargetValue());
    kSmoother.setCurrentAndTargetValue (kSmoother.getTargetValue());
    modeSmoother.setCurrentAndTargetValue (modeSmoother.getTargetValue());

    for (auto& channel : channelState)
        channel = {};
}

void FilterModule::process (juce::AudioBuffer<float>& buffer)
{
    const auto numSamples  = buffer.getNumSamples();
    const auto numChannels = buffer.getNumChannels();

    if (numSamples <= 0 || numChannels <= 0)
        return;

    // Hedefler: cutoff Hz, sönümleme k ve mod harmanı (0 = LP, 1 = HP).
    // Hepsi 20 ms yumuşatıcıdan geçer: tık oluşmaz.
    const auto cutoffTarget = getParam (cutoff);
    const auto kTarget      = phly::filter_dsp::resonanceToK (getParam (resonance) * 0.01f);
    const auto modeTarget   = getParam (mode) > 0.5f ? 1.0f : 0.0f;

    if (! juce::approximatelyEqual (cutoffTarget, cutoffSmoother.getTargetValue()))
        cutoffSmoother.setTargetValue (cutoffTarget);

    if (! juce::approximatelyEqual (kTarget, kSmoother.getTargetValue()))
        kSmoother.setTargetValue (kTarget);

    if (! juce::approximatelyEqual (modeTarget, modeSmoother.getTargetValue()))
        modeSmoother.setTargetValue (modeTarget);

    const auto numProcessed = juce::jmin (numChannels, 2);

    float* channelData[2] = { nullptr, nullptr };

    for (int channel = 0; channel < numProcessed; ++channel)
        channelData[channel] = buffer.getWritePointer (channel);

    if (cutoffSmoother.isSmoothing() || kSmoother.isSmoothing() || modeSmoother.isSmoothing())
    {
        // Rampa sürüyor: yumuşatıcılar ÖRNEK başına ilerlemeli; bu yüzden
        // döngü örnek-dışarı, kanal-içeri kurulur.
        for (int i = 0; i < numSamples; ++i)
        {
            const auto coefficients = phly::filter_dsp::makeCoefficients (cutoffSmoother.getNextValue(),
                                                                          kSmoother.getNextValue(),
                                                                          currentSampleRate);
            const auto mix = modeSmoother.getNextValue();

            for (int channel = 0; channel < numProcessed; ++channel)
            {
                const auto response = phly::filter_dsp::process (channelData[channel][i],
                                                                 channelState[channel],
                                                                 coefficients);
                channelData[channel][i] = response.lp + (response.hp - response.lp) * mix;
            }
        }
    }
    else
    {
        // Rampa yokken katsayılar blok başına bir kez yeter (CPU dostu).
        const auto coefficients = phly::filter_dsp::makeCoefficients (cutoffSmoother.getCurrentValue(),
                                                                      kSmoother.getCurrentValue(),
                                                                      currentSampleRate);
        const auto mix = modeSmoother.getCurrentValue();

        for (int channel = 0; channel < numProcessed; ++channel)
        {
            auto* data  = channelData[channel];
            auto& state = channelState[channel];

            for (int i = 0; i < numSamples; ++i)
            {
                const auto response = phly::filter_dsp::process (data[i], state, coefficients);
                data[i] = response.lp + (response.hp - response.lp) * mix;
            }
        }
    }
}
} // namespace phly::core
