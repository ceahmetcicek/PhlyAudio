#include "TapeModule.h"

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

    juce::String signedPercent (float v)
    {
        const auto rounded = juce::roundToInt (v);
        return (rounded >= 0 ? "+" : "") + juce::String (rounded);
    }

    juce::String signedText (float v, int decimals)
    {
        const auto rounded = std::round (v * std::pow (10.0f, (float) decimals))
                             / std::pow (10.0f, (float) decimals) + 0.0f;
        return (rounded >= 0.0f ? "+" : "") + juce::String (rounded, decimals);
    }
}

//==============================================================================
const ModuleType& TapeModule::getStaticType()
{
    static const ModuleType type = []
    {
        ModuleType result;
        result.typeId      = "tape";
        result.displayName = "TAPE";
        result.cardColumns = 3;

        const auto percent = [] (const juce::String& id, const juce::String& name,
                                 float defaultValue, bool bipolar)
        {
            ParamDescriptor p;
            p.id           = id;
            p.name         = name;
            p.kind         = ParamKind::Knob;
            p.range        = { bipolar ? -100.0f : 0.0f, 100.0f, 1.0f };
            p.defaultValue = defaultValue;
            p.unitLabel    = "%";
            p.bipolar      = bipolar;
            p.textFromValue = [bipolar] (float v)
            {
                return (bipolar ? signedPercent (v) : juce::String (juce::roundToInt (v))) + " %";
            };
            p.valueFromText = [bipolar] (const juce::String& t)
            {
                return parseNumber (t, bipolar ? -100.0f : 0.0f, 100.0f);
            };
            p.displayValueFromValue = [bipolar] (float v)
            {
                return bipolar ? signedPercent (v) : juce::String (juce::roundToInt (v));
            };
            p.displayUnitFromValue = [] (float) { return juce::String ("%"); };
            return p;
        };

        ParamDescriptor driveParam;
        driveParam.id           = "drive";
        driveParam.name         = "Drive";
        driveParam.kind         = ParamKind::Knob;
        driveParam.range        = { 0.0f, 24.0f, 0.1f };
        driveParam.defaultValue = 0.0f;
        driveParam.unitLabel    = "dB";
        driveParam.textFromValue = [] (float v)
        {
            return juce::String (std::round (v * 10.0f) / 10.0f + 0.0f, 1) + " dB";
        };
        driveParam.valueFromText = [] (const juce::String& t)
        {
            return parseNumber (t, 0.0f, 24.0f);
        };
        driveParam.displayValueFromValue = [] (float v)
        {
            return juce::String (std::round (v * 10.0f) / 10.0f + 0.0f, 1);
        };
        driveParam.displayUnitFromValue = [] (float) { return juce::String ("dB"); };
        result.params.push_back (std::move (driveParam));

        result.params.push_back (percent ("tone", "Tone", 0.0f, true));
        result.params.push_back (percent ("wow", "Wow", 0.0f, false));
        result.params.push_back (percent ("flutter", "Flutter", 0.0f, false));
        result.params.push_back (percent ("mix", "Mix", 100.0f, false));

        ParamDescriptor outputParam;
        outputParam.id           = "output";
        outputParam.name         = "Output";
        outputParam.kind         = ParamKind::Knob;
        outputParam.range        = { -12.0f, 12.0f, 0.1f };
        outputParam.defaultValue = 0.0f;
        outputParam.unitLabel    = "dB";
        outputParam.bipolar      = true;
        outputParam.textFromValue = [] (float v) { return signedText (v, 1) + " dB"; };
        outputParam.valueFromText = [] (const juce::String& t)
        {
            return parseNumber (t, -12.0f, 12.0f);
        };
        outputParam.displayValueFromValue = [] (float v) { return signedText (v, 1); };
        outputParam.displayUnitFromValue = [] (float) { return juce::String ("dB"); };
        result.params.push_back (std::move (outputParam));

        return result;
    }();

    return type;
}

//==============================================================================
TapeModule::TapeModule()
    : Module (getStaticType())
{
}

TapeModule::~TapeModule() = default;

void TapeModule::prepare (double sampleRate, int maxBlockSize)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    maxChunk = juce::jmax (32, maxBlockSize);

    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
        2, oversamplingOrder, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,
        true, false);
    oversampling->initProcessing ((size_t) maxChunk);

    dryBuffer.setSize (2, maxChunk);
    dryBuffer.clear();

    const auto delayLength = (int) (0.03 * currentSampleRate) + 8;

    for (auto& line : delayLines)
    {
        line.assign ((size_t) delayLength, 0.0f);
    }

    for (auto* smoother : { &driveGain, &tiltDb, &mixAmount, &outputGain })
        smoother->reset (currentSampleRate, 0.02);

    driveGain.setCurrentAndTargetValue (
        juce::Decibels::decibelsToGain (getParam (drive)));
    tiltDb.setCurrentAndTargetValue (getParam (tone) * 0.09f);
    mixAmount.setCurrentAndTargetValue (getParam (mix) * 0.01f);
    outputGain.setCurrentAndTargetValue (
        juce::Decibels::decibelsToGain (getParam (output)));

    reset();
}

void TapeModule::reset()
{
    if (oversampling != nullptr)
        oversampling->reset();

    dryBuffer.clear();

    for (auto& line : delayLines)
        std::fill (line.begin(), line.end(), 0.0f);

    delayWriteIndex = 0;
    toneLowState.fill (0.0f);
    wowPhase = 0.0;
    flutterPhase = 0.0;

    driveGain.setCurrentAndTargetValue (
        juce::Decibels::decibelsToGain (getParam (drive)));
    tiltDb.setCurrentAndTargetValue (getParam (tone) * 0.09f);
    mixAmount.setCurrentAndTargetValue (getParam (mix) * 0.01f);
    outputGain.setCurrentAndTargetValue (
        juce::Decibels::decibelsToGain (getParam (output)));
}

//==============================================================================
void TapeModule::processSaturation (juce::dsp::AudioBlock<float>& block)
{
    auto upsampled = oversampling->processSamplesUp (block);

    const auto upSamples = (int) upsampled.getNumSamples();
    const auto numChannels = (int) upsampled.getNumChannels();
    constexpr int factor = 1 << oversamplingOrder;

    float drive = juce::jmax (0.01f, driveGain.getNextValue());

    for (int i = 0; i < upSamples; ++i)
    {
        if (i > 0 && i % factor == 0)
            drive = juce::jmax (0.01f, driveGain.getNextValue());

        for (int channel = 0; channel < numChannels; ++channel)
        {
            auto sample = upsampled.getSample (channel, (size_t) i) * drive;
            sample = std::tanh (sample) / drive;
            upsampled.setSample (channel, (size_t) i, sample);
        }
    }

    oversampling->processSamplesDown (block);
}

//==============================================================================
void TapeModule::process (juce::AudioBuffer<float>& buffer)
{
    const auto numSamples  = buffer.getNumSamples();
    const auto numChannels = juce::jmin (2, buffer.getNumChannels());

    if (numSamples <= 0 || numChannels <= 0 || oversampling == nullptr)
        return;

    dryBuffer.setSize (numChannels, numSamples, false, false, true);

    for (int channel = 0; channel < numChannels; ++channel)
        dryBuffer.copyFrom (channel, 0, buffer, channel, 0, numSamples);

    const auto driveDb = getParam (drive);
    const auto driveTarget = juce::Decibels::decibelsToGain (driveDb);

    driveGain.setTargetValue (driveTarget);
    tiltDb.setTargetValue (getParam (tone) * 0.09f);
    mixAmount.setTargetValue (getParam (mix) * 0.01f);
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (getParam (output)));

    // --- Doyum: yalnızca drive > 0 iken (varsayılan şeffaf) ---------------
    if (driveDb > 0.01f)
    {
        juce::dsp::AudioBlock<float> whole (buffer.getArrayOfWritePointers(),
                                            (size_t) numChannels,
                                            (size_t) numSamples);

        for (int start = 0; start < numSamples; start += maxChunk)
        {
            auto chunk = whole.getSubBlock ((size_t) start,
                                            (size_t) juce::jmin (maxChunk, numSamples - start));
            processSaturation (chunk);
        }
    }
    else
    {
        driveGain.skip (numSamples);
    }

    // --- Ton + wow/flutter + kuru/ıslak ----------------------------------
    const auto wowAmount = getParam (wow) * 0.01f;
    const auto flutterAmount = getParam (flutter) * 0.01f;
    const auto modulationOn = wowAmount > 0.001f || flutterAmount > 0.001f;

    const auto baseDelay = (float) (0.005 * currentSampleRate);
    const auto wowDepth = wowAmount * (float) (0.003 * currentSampleRate);
    const auto flutterDepth = flutterAmount * (float) (0.0004 * currentSampleRate);

    const auto wowIncrement = 2.0 * juce::MathConstants<double>::pi * 0.7 / currentSampleRate;
    const auto flutterIncrement = 2.0 * juce::MathConstants<double>::pi * 6.5 / currentSampleRate;

    const auto toneCoeff = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi
                                                    * 1500.0 / currentSampleRate));

    auto* const* channels = buffer.getArrayOfWritePointers();
    const auto* const* dry = dryBuffer.getArrayOfReadPointers();

    for (int i = 0; i < numSamples; ++i)
    {
        const auto mix = mixAmount.getNextValue();
        const auto outGain = outputGain.getNextValue();
        const auto tilt = tiltDb.getNextValue();
        const auto lowGain = juce::Decibels::decibelsToGain (-tilt);
        const auto highGain = juce::Decibels::decibelsToGain (tilt);

        std::array<float, 2> wet { 0.0f, 0.0f };

        for (int channel = 0; channel < numChannels; ++channel)
        {
            const auto input = channels[channel][i];
            auto& low = toneLowState[(size_t) channel];
            low += toneCoeff * (input - low);

            // LP + HP = giriş: tilt 0 iken tamamen şeffaf.
            wet[(size_t) channel] = low * lowGain + (input - low) * highGain;
        }

        if (modulationOn)
        {
            const auto wow = (float) std::sin (wowPhase);
            const auto flutter = (float) std::sin (flutterPhase);
            const auto delay = baseDelay + wowDepth * wow + flutterDepth * flutter;

            for (int channel = 0; channel < numChannels; ++channel)
                delayLines[(size_t) channel][(size_t) delayWriteIndex] = wet[(size_t) channel];

            for (int channel = 0; channel < numChannels; ++channel)
                wet[(size_t) channel] = fractional_delay::read (
                    delayLines[(size_t) channel], delayWriteIndex, delay);

            if (++delayWriteIndex >= (int) delayLines[0].size())
                delayWriteIndex = 0;

            wowPhase += wowIncrement;
            flutterPhase += flutterIncrement;

            if (wowPhase >= 2.0 * juce::MathConstants<double>::pi)
                wowPhase -= 2.0 * juce::MathConstants<double>::pi;

            if (flutterPhase >= 2.0 * juce::MathConstants<double>::pi)
                flutterPhase -= 2.0 * juce::MathConstants<double>::pi;
        }

        for (int channel = 0; channel < numChannels; ++channel)
        {
            const auto mixed = dry[(size_t) channel][i] * (1.0f - mix)
                               + wet[(size_t) channel] * mix;
            channels[channel][i] = mixed * outGain;
        }
    }
}
} // namespace phly::core
