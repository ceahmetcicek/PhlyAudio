#include "LimiterModule.h"

#include <cmath>

namespace phly::core
{
namespace
{
    juce::String signedDb (float value, int decimals = 1)
    {
        const auto scale = std::pow (10.0f, (float) decimals);
        const auto rounded = std::round (value * scale) / scale + 0.0f;
        return (rounded >= 0.0f ? "+" : "") + juce::String (rounded, decimals);
    }

    float parseNumber (const juce::String& text, float start, float end)
    {
        return juce::jlimit (start, end, text.retainCharacters ("0123456789.-").getFloatValue());
    }

    /** Yumuşak tavan: küçük sinyalde neredeyse doğrusal, 1'de TAM 1 verir.
        tanh(k·x)/tanh(k) — normalize edilmezse (tanh(1) = 0.76) warm mod
        sesi tavanın belirgin altında tutardı. */
    inline float softClip (float x) noexcept
    {
        constexpr float k = 1.6f;
        static const float norm = 1.0f / std::tanh (k);
        return std::tanh (k * juce::jlimit (-1.5f, 1.5f, x)) * norm;
    }
}

//==============================================================================
const ModuleType& LimiterModule::getStaticType()
{
    static const ModuleType type = []
    {
        ModuleType result;
        result.typeId      = "limiter";
        result.displayName = "LIMIT";
        result.cardColumns = 2; // 2 x 2: input/ceiling + release/character
        result.hasGainReductionMeter = true;

        ParamDescriptor inputParam;
        inputParam.id           = "input";
        inputParam.name         = "Input";
        inputParam.kind         = ParamKind::Knob;
        inputParam.range        = { 0.0f, 24.0f, 0.1f };
        inputParam.defaultValue = 0.0f;
        inputParam.unitLabel    = "dB";
        inputParam.textFromValue = [] (float v) { return juce::String (v, 1) + " dB"; };
        inputParam.valueFromText = [] (const juce::String& t) { return parseNumber (t, 0.0f, 24.0f); };
        inputParam.displayValueFromValue = [] (float v) { return juce::String (std::round (v * 10.0f) / 10.0f, 1); };
        inputParam.displayUnitFromValue  = [] (float) { return juce::String ("dB"); };
        result.params.push_back (std::move (inputParam));

        ParamDescriptor ceilingParam;
        ceilingParam.id           = "ceiling";
        ceilingParam.name         = "Ceiling";
        ceilingParam.kind         = ParamKind::Knob;
        ceilingParam.range        = { -20.0f, 0.0f, 0.1f };
        ceilingParam.defaultValue = -0.3f;
        ceilingParam.unitLabel    = "dB";
        ceilingParam.textFromValue = [] (float v) { return signedDb (v) + " dB"; };
        ceilingParam.valueFromText = [] (const juce::String& t) { return parseNumber (t, -20.0f, 0.0f); };
        ceilingParam.displayValueFromValue = [] (float v) { return signedDb (v); };
        ceilingParam.displayUnitFromValue  = [] (float) { return juce::String ("dB"); };
        result.params.push_back (std::move (ceilingParam));

        ParamDescriptor releaseParam;
        releaseParam.id           = "release";
        releaseParam.name         = "Release";
        releaseParam.kind         = ParamKind::Knob;
        releaseParam.range        = []
        {
            juce::NormalisableRange<float> range { 5.0f, 500.0f };
            range.setSkewForCentre (50.0f);
            return range;
        }();
        releaseParam.defaultValue = 80.0f;
        releaseParam.unitLabel    = "ms";
        releaseParam.textFromValue = [] (float v) { return juce::String (juce::roundToInt (v)) + " ms"; };
        releaseParam.valueFromText = [] (const juce::String& t) { return parseNumber (t, 5.0f, 500.0f); };
        releaseParam.displayValueFromValue = [] (float v) { return juce::String (juce::roundToInt (v)); };
        releaseParam.displayUnitFromValue  = [] (float) { return juce::String ("ms"); };
        result.params.push_back (std::move (releaseParam));

        ParamDescriptor characterParam;
        characterParam.id           = "character";
        characterParam.name         = "Character";
        characterParam.kind         = ParamKind::Selector;
        characterParam.range        = { 0.0f, (float) (numCharacters - 1), 1.0f };
        characterParam.defaultValue = (float) clean;
        characterParam.choices      = { "Clean", "Warm" };
        result.params.push_back (std::move (characterParam));

        return result;
    }();

    return type;
}

//==============================================================================
LimiterModule::LimiterModule()
    : Module (getStaticType())
{
}

void LimiterModule::prepare (double sampleRate, int)
{
    currentSampleRate = sampleRate;

    inputGain.reset (sampleRate, 0.02);
    ceilingLinear.reset (sampleRate, 0.02);

    inputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (getParam (input)));
    ceilingLinear.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (getParam (ceiling)));

    reset();
}

void LimiterModule::reset()
{
    envelope = 1.0f;
    gainReductionDb.store (0.0f);
}

void LimiterModule::process (juce::AudioBuffer<float>& buffer)
{
    const int numChannels = juce::jmin (buffer.getNumChannels(), 2);
    const int numSamples = buffer.getNumSamples();

    if (numChannels <= 0 || numSamples <= 0)
        return;

    inputGain.setTargetValue (juce::Decibels::decibelsToGain (getParam (input)));
    ceilingLinear.setTargetValue (juce::Decibels::decibelsToGain (getParam (ceiling)));

    // Release: kazancın 1'e dönüş hızı (dB alanında üstel).
    const auto releaseSeconds = juce::jmax (0.001f, getParam (release) * 0.001f);
    releaseCoefficient = (float) std::exp (-1.0 / (releaseSeconds * currentSampleRate));

    const bool warmCharacter = juce::roundToInt (getParam (character)) == warm;

    auto* left = buffer.getWritePointer (0);
    auto* right = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    float blockMaxReduction = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const auto gain = inputGain.getNextValue();
        const auto limit = ceilingLinear.getNextValue();

        auto l = left[i] * gain;
        auto r = right != nullptr ? right[i] * gain : 0.0f;

        // 1) Kanallar bağlı tepe: stereo görüntü kaymaz.
        const auto peak = juce::jmax (std::abs (l), right != nullptr ? std::abs (r) : 0.0f);

        // 2) Gereken kazanç (attack = 0: aşım anında tam iner).
        const auto required = peak > limit && peak > 1.0e-9f ? limit / peak : 1.0f;

        if (required < envelope)
            envelope = required;                                   // anında yakala
        else
            envelope = required + (envelope - required) * releaseCoefficient; // yumuşak bırak

        l *= envelope;
        r *= envelope;

        // 3) Güvenlik tavanı: limiter'ın bıraktığı küçük aşımları kes.
        //    Warm'da yumuşak doyum, Clean'de sert kırpma.
        if (warmCharacter)
        {
            l = softClip (l / limit) * limit;
            r = softClip (r / limit) * limit;
        }
        else
        {
            l = juce::jlimit (-limit, limit, l);
            r = juce::jlimit (-limit, limit, r);
        }

        left[i] = l;

        if (right != nullptr)
            right[i] = r;

        blockMaxReduction = juce::jmax (blockMaxReduction,
                                        -juce::Decibels::gainToDecibels (envelope, -60.0f));
    }

    // Denormal koruması: 1'e çok yaklaşan zarf sabitlenir.
    if (envelope > 0.999999f)
        envelope = 1.0f;

    gainReductionDb.store (blockMaxReduction, std::memory_order_relaxed);
}
} // namespace phly::core
