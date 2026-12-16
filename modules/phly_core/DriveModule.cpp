#include "DriveModule.h"

#include <cmath>

namespace phly::core
{
namespace
{
    constexpr float tubeBias = 0.2f;

    juce::String signedText (float value, int decimals)
    {
        const auto rounded = std::round (value * std::pow (10.0f, (float) decimals)) / std::pow (10.0f, (float) decimals) + 0.0f;
        return (rounded >= 0.0f ? "+" : "") + juce::String (rounded, decimals);
    }

    float parseNumber (const juce::String& text, float start, float end)
    {
        return juce::jlimit (start, end, text.retainCharacters ("0123456789.-").getFloatValue());
    }
}

//==============================================================================
float DriveModule::shape (int characterType, float x) noexcept
{
    switch (characterType)
    {
        case tape:
            // Yumuşak, simetrik: tek harmonikler; türev(0) = 1.
            return 0.63661977f * std::atan (1.57079633f * x);

        case hard:
            return juce::jlimit (-1.0f, 1.0f, x);

        case tube:
        default:
        {
            // Asimetrik tanh: çift harmonikler; küçük-sinyal kazancı 1'e normalize.
            static const float offset = std::tanh (tubeBias);
            static const float slope = 1.0f - offset * offset; // sech^2(bias)
            return (std::tanh (x + tubeBias) - offset) / slope;
        }
    }
}

//==============================================================================
const ModuleType& DriveModule::getStaticType()
{
    static const ModuleType type = []
    {
        ModuleType result;
        result.typeId      = "drive";
        result.displayName = "DRIVE";
        result.cardColumns = 2; // 2 x 2 knob + karakter seçicisi

        ParamDescriptor driveParam;
        driveParam.id           = "drive";
        driveParam.name         = "Drive";
        driveParam.kind         = ParamKind::Knob;
        driveParam.range        = { 0.0f, 24.0f, 0.1f };
        driveParam.defaultValue = 0.0f;
        driveParam.unitLabel    = "dB";
        driveParam.textFromValue = [] (float v) { return juce::String (v, 1) + " dB"; };
        driveParam.valueFromText = [] (const juce::String& t) { return parseNumber (t, 0.0f, 24.0f); };
        driveParam.displayValueFromValue = [] (float v) { return juce::String (std::round (v * 10.0f) / 10.0f, 1); };
        driveParam.displayUnitFromValue  = [] (float) { return juce::String ("dB"); };
        result.params.push_back (std::move (driveParam));

        ParamDescriptor characterParam;
        characterParam.id           = "character";
        characterParam.name         = "Character";
        characterParam.kind         = ParamKind::Selector;
        characterParam.range        = { 0.0f, (float) (numCharacters - 1), 1.0f };
        characterParam.defaultValue = (float) tube;
        characterParam.choices      = { "Tube", "Tape", "Hard" };
        result.params.push_back (std::move (characterParam));

        ParamDescriptor toneParam;
        toneParam.id           = "tone";
        toneParam.name         = "Tone";
        toneParam.kind         = ParamKind::Knob;
        toneParam.range        = { -100.0f, 100.0f, 1.0f };
        toneParam.defaultValue = 0.0f;
        toneParam.bipolar      = true;
        toneParam.textFromValue = [] (float v) { return signedText (v, 0) + " %"; };
        toneParam.valueFromText = [] (const juce::String& t) { return parseNumber (t, -100.0f, 100.0f); };
        toneParam.displayValueFromValue = [] (float v) { return signedText (v, 0); };
        toneParam.displayUnitFromValue  = [] (float) { return juce::String ("%"); };
        result.params.push_back (std::move (toneParam));

        ParamDescriptor mixParam;
        mixParam.id           = "mix";
        mixParam.name         = "Mix";
        mixParam.kind         = ParamKind::Knob;
        mixParam.range        = { 0.0f, 100.0f, 1.0f };
        mixParam.defaultValue = 100.0f;
        mixParam.textFromValue = [] (float v) { return juce::String (juce::roundToInt (v)) + " %"; };
        mixParam.valueFromText = [] (const juce::String& t) { return parseNumber (t, 0.0f, 100.0f); };
        mixParam.displayValueFromValue = [] (float v) { return juce::String (juce::roundToInt (v)); };
        mixParam.displayUnitFromValue  = [] (float) { return juce::String ("%"); };
        result.params.push_back (std::move (mixParam));

        ParamDescriptor outputParam;
        outputParam.id           = "output";
        outputParam.name         = "Output";
        outputParam.kind         = ParamKind::Knob;
        outputParam.range        = { -12.0f, 12.0f, 0.1f };
        outputParam.defaultValue = 0.0f;
        outputParam.unitLabel    = "dB";
        outputParam.bipolar      = true;
        outputParam.textFromValue = [] (float v) { return signedText (v, 1) + " dB"; };
        outputParam.valueFromText = [] (const juce::String& t) { return parseNumber (t, -12.0f, 12.0f); };
        outputParam.displayValueFromValue = [] (float v) { return signedText (v, 1); };
        outputParam.displayUnitFromValue  = [] (float) { return juce::String ("dB"); };
        result.params.push_back (std::move (outputParam));

        return result;
    }();

    return type;
}

//==============================================================================
DriveModule::DriveModule()
    : Module (getStaticType())
{
}

DriveModule::~DriveModule() = default;

void DriveModule::prepare (double sampleRate, int maxBlockSize)
{
    maxChunk = juce::jmax (32, maxBlockSize);

    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
        2, oversamplingOrder, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampling->initProcessing ((size_t) maxChunk);

    oversampledRate = sampleRate * (double) (1 << oversamplingOrder);

    for (auto* smoother : { &driveGain, &toneTilt, &mixAmount, &outputGain, &characterBlend })
        smoother->reset (oversampledRate, 0.02);

    driveGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (getParam (drive)));
    toneTilt.setCurrentAndTargetValue (getParam (tone) * 0.06f);           // ±6 dB
    mixAmount.setCurrentAndTargetValue (getParam (mix) * 0.01f);
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (getParam (output)));

    activeCharacter = previousCharacter = juce::roundToInt (getParam (character));
    characterBlend.setCurrentAndTargetValue (1.0f);

    // DC engeli ~8 Hz, ton (tilt) ayrımı ~1 kHz — oversampled hızda.
    dcCoefficient = (float) std::exp (-juce::MathConstants<double>::twoPi * 8.0 / oversampledRate);
    toneCoefficient = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 1000.0 / oversampledRate));

    reset();
}

void DriveModule::reset()
{
    if (oversampling != nullptr)
        oversampling->reset();

    dcInput = {};
    dcOutput = {};
    toneLowState = {};
}

//==============================================================================
void DriveModule::process (juce::AudioBuffer<float>& buffer)
{
    const int numChannels = juce::jmin (buffer.getNumChannels(), 2);
    const int numSamples = buffer.getNumSamples();

    if (numChannels <= 0 || numSamples <= 0 || oversampling == nullptr)
        return;

    driveGain.setTargetValue (juce::Decibels::decibelsToGain (getParam (drive)));
    toneTilt.setTargetValue (getParam (tone) * 0.06f);
    mixAmount.setTargetValue (getParam (mix) * 0.01f);
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (getParam (output)));

    // Karakter değişimi: eski ve yeni eğri 20 ms harmanlanır.
    const int wantCharacter = juce::jlimit (0, numCharacters - 1, juce::roundToInt (getParam (character)));

    if (wantCharacter != activeCharacter && ! characterBlend.isSmoothing())
    {
        previousCharacter = activeCharacter;
        activeCharacter = wantCharacter;
        characterBlend.setCurrentAndTargetValue (0.0f);
        characterBlend.setTargetValue (1.0f);
    }

    // Oversampling hazırlıktaki blok boyuyla kurulur: daha büyük bloklar
    // (ör. PhlyNest motorunun parçaları) dilimlere bölünür.
    juce::dsp::AudioBlock<float> whole (buffer.getArrayOfWritePointers(), (size_t) numChannels, (size_t) numSamples);

    for (int start = 0; start < numSamples; start += maxChunk)
    {
        auto chunk = whole.getSubBlock ((size_t) start, (size_t) juce::jmin (maxChunk, numSamples - start));
        processChunk (chunk);
    }
}

void DriveModule::processChunk (juce::dsp::AudioBlock<float>& block)
{
    auto upsampled = oversampling->processSamplesUp (block);
    const auto numChannels = (int) upsampled.getNumChannels();
    const auto numSamples = (int) upsampled.getNumSamples();

    for (int i = 0; i < numSamples; ++i)
    {
        const auto gain = driveGain.getNextValue();
        const auto tiltDb = toneTilt.getNextValue();
        const auto wetAmount = mixAmount.getNextValue();
        const auto out = outputGain.getNextValue();
        const auto blend = characterBlend.getNextValue();

        const auto highGain = juce::Decibels::decibelsToGain (tiltDb * 0.5f);
        const auto lowGain = juce::Decibels::decibelsToGain (-tiltDb * 0.5f);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* data = upsampled.getChannelPointer ((size_t) ch);
            const auto dry = data[i];
            const auto driven = dry * gain;

            auto wet = shape (activeCharacter, driven);

            if (blend < 1.0f)
                wet = shape (previousCharacter, driven) + (wet - shape (previousCharacter, driven)) * blend;

            // DC engeli (Tube asimetrisi DC üretir).
            const auto dcFree = wet - dcInput[(size_t) ch] + dcCoefficient * dcOutput[(size_t) ch];
            dcInput[(size_t) ch] = wet;
            dcOutput[(size_t) ch] = dcFree;

            // Ton: 1 kHz tek kutuplu ayrım; alçak / yüksek karşıt kazanç (tilt).
            auto& low = toneLowState[(size_t) ch];
            low += toneCoefficient * (dcFree - low);
            const auto toned = low * lowGain + (dcFree - low) * highGain;

            data[i] = (dry + (toned - dry) * wetAmount) * out;
        }
    }

    oversampling->processSamplesDown (block);
}
} // namespace phly::core
