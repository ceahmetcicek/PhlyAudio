#include "CompModule.h"

#include <cmath>

namespace phly::core
{
namespace
{
    constexpr float silenceDb = -120.0f;

    /** dB -> lineer (std::exp; juce::Decibels'ten hızlı, eşdeğer). */
    inline float dbToGain (float db) noexcept
    {
        return std::exp (db * 0.11512925464970228f); // ln(10) / 20
    }

    inline float gainToDb (float gain) noexcept
    {
        return gain > 1.0e-6f ? 20.0f * std::log10 (gain) : silenceDb;
    }

    /** Zaman sabitinden (ms) tek kutuplu yumuşatma katsayısı. */
    inline float coefficientFor (float milliseconds, double sampleRate) noexcept
    {
        const auto samples = juce::jmax (1.0, (double) milliseconds * 0.001 * sampleRate);
        return (float) std::exp (-1.0 / samples);
    }

    /** "10.0" / "0.50" / "100" — ms gösterimi (büyüklüğe göre hassasiyet). */
    juce::String formatMilliseconds (float value)
    {
        // Eşikler yuvarlanmış değere göre: 99.97 -> "100", 9.996 -> "10.0".
        if (value < 9.995f)
            return juce::String (value, 2);

        if (value < 99.95f)
            return juce::String (value, 1);

        return juce::String (juce::roundToInt (value));
    }

    juce::NormalisableRange<float> logRange (float start, float end, float centre)
    {
        juce::NormalisableRange<float> range { start, end };
        range.setSkewForCentre (centre);
        return range;
    }

    float parseClamped (const juce::String& text, float start, float end)
    {
        return juce::jlimit (start, end, text.retainCharacters ("0123456789.-").getFloatValue());
    }
}

//==============================================================================
const ModuleType& CompModule::getStaticType()
{
    static const ModuleType type = []
    {
        ModuleType result;
        result.typeId      = "comp";
        result.displayName = "COMP";
        result.cardColumns = 3;     // beş knob + gösterge: 3 x 2 ızgara
        result.hasGainReductionMeter = true;

        // Threshold: −60 … 0 dB.
        ParamDescriptor thresholdParam;
        thresholdParam.id           = "threshold";
        thresholdParam.name         = "Threshold";
        thresholdParam.kind         = ParamKind::Knob;
        thresholdParam.range        = { -60.0f, 0.0f, 0.1f };
        thresholdParam.defaultValue = -18.0f;
        thresholdParam.unitLabel    = "dB";
        thresholdParam.textFromValue = [] (float value) { return juce::String (value, 1) + " dB"; };
        thresholdParam.valueFromText = [] (const juce::String& text) { return parseClamped (text, -60.0f, 0.0f); };
        thresholdParam.displayValueFromValue = [] (float value) { return juce::String (value, 1); };
        thresholdParam.displayUnitFromValue  = [] (float) { return juce::String ("dB"); };
        result.params.push_back (std::move (thresholdParam));

        // Ratio: 1:1 … 20:1 (knob ortası 4:1).
        ParamDescriptor ratioParam;
        ratioParam.id           = "ratio";
        ratioParam.name         = "Ratio";
        ratioParam.kind         = ParamKind::Knob;
        ratioParam.range        = logRange (1.0f, 20.0f, 4.0f);
        ratioParam.defaultValue = 4.0f;
        ratioParam.textFromValue = [] (float value) { return juce::String (value, 1) + ":1"; };
        ratioParam.valueFromText = [] (const juce::String& text)
        {
            // "4", "4:1", "4.0:1" kabul edilir (":" sonrası yok sayılır).
            return parseClamped (text.upToFirstOccurrenceOf (":", false, false), 1.0f, 20.0f);
        };
        ratioParam.displayValueFromValue = [] (float value) { return juce::String (value, 1); };
        ratioParam.displayUnitFromValue  = [] (float) { return juce::String (": 1"); };
        result.params.push_back (std::move (ratioParam));

        // Attack: 0.1 … 100 ms (log; knob ortası ~3 ms).
        ParamDescriptor attackParam;
        attackParam.id           = "attack";
        attackParam.name         = "Attack";
        attackParam.kind         = ParamKind::Knob;
        attackParam.range        = logRange (0.1f, 100.0f, 3.1622777f); // sqrt(0.1 x 100)
        attackParam.defaultValue = 10.0f;
        attackParam.unitLabel    = "ms";
        attackParam.textFromValue = [] (float value) { return formatMilliseconds (value) + " ms"; };
        attackParam.valueFromText = [] (const juce::String& text) { return parseClamped (text, 0.1f, 100.0f); };
        attackParam.displayValueFromValue = [] (float value) { return formatMilliseconds (value); };
        attackParam.displayUnitFromValue  = [] (float) { return juce::String ("ms"); };
        result.params.push_back (std::move (attackParam));

        // Release: 10 … 1000 ms (log; knob ortası 100 ms).
        ParamDescriptor releaseParam;
        releaseParam.id           = "release";
        releaseParam.name         = "Release";
        releaseParam.kind         = ParamKind::Knob;
        releaseParam.range        = logRange (10.0f, 1000.0f, 100.0f);
        releaseParam.defaultValue = 100.0f;
        releaseParam.unitLabel    = "ms";
        releaseParam.textFromValue = [] (float value) { return formatMilliseconds (value) + " ms"; };
        releaseParam.valueFromText = [] (const juce::String& text) { return parseClamped (text, 10.0f, 1000.0f); };
        releaseParam.displayValueFromValue = [] (float value) { return formatMilliseconds (value); };
        releaseParam.displayUnitFromValue  = [] (float) { return juce::String ("ms"); };
        result.params.push_back (std::move (releaseParam));

        // Makeup: 0 … +24 dB.
        ParamDescriptor makeupParam;
        makeupParam.id           = "makeup";
        makeupParam.name         = "Makeup";
        makeupParam.kind         = ParamKind::Knob;
        makeupParam.range        = { 0.0f, 24.0f, 0.1f };
        makeupParam.defaultValue = 0.0f;
        makeupParam.unitLabel    = "dB";
        makeupParam.textFromValue = [] (float value) { return juce::String (value, 1) + " dB"; };
        makeupParam.valueFromText = [] (const juce::String& text) { return parseClamped (text, 0.0f, 24.0f); };
        makeupParam.displayValueFromValue = [] (float value)
        {
            return "+" + juce::String (std::round (value * 10.0f) / 10.0f + 0.0f, 1);
        };
        makeupParam.displayUnitFromValue = [] (float) { return juce::String ("dB"); };
        result.params.push_back (std::move (makeupParam));

        return result;
    }();

    return type;
}

//==============================================================================
float CompModule::computeGainDb (float inputDb, float thresholdDb, float ratioValue) noexcept
{
    // Yumuşak dizli statik eğri (Giannoulis, Massberg & Reiss, 2012).
    const auto overshoot = inputDb - thresholdDb;
    const auto slope = 1.0f / juce::jmax (1.0f, ratioValue) - 1.0f; // <= 0

    if (2.0f * overshoot < -kneeWidthDb)
        return 0.0f;

    if (2.0f * std::abs (overshoot) <= kneeWidthDb)
    {
        const auto x = overshoot + kneeWidthDb * 0.5f;
        return slope * x * x / (2.0f * kneeWidthDb);
    }

    return slope * overshoot;
}

//==============================================================================
CompModule::CompModule()
    : Module (getStaticType())
{
}

void CompModule::prepare (double sampleRate, int)
{
    currentSampleRate = sampleRate;

    thresholdSmoother.reset (sampleRate, 0.02);
    ratioSmoother.reset (sampleRate, 0.02);
    makeupSmoother.reset (sampleRate, 0.02);

    thresholdSmoother.setCurrentAndTargetValue (getParam (threshold));
    ratioSmoother.setCurrentAndTargetValue (getParam (ratio));
    makeupSmoother.setCurrentAndTargetValue (getParam (makeup));

    reductionDb = 0.0f;
    gainReductionDb.store (0.0f);
}

void CompModule::reset()
{
    thresholdSmoother.setCurrentAndTargetValue (thresholdSmoother.getTargetValue());
    ratioSmoother.setCurrentAndTargetValue (ratioSmoother.getTargetValue());
    makeupSmoother.setCurrentAndTargetValue (makeupSmoother.getTargetValue());

    reductionDb = 0.0f;
    gainReductionDb.store (0.0f);
}

void CompModule::process (juce::AudioBuffer<float>& buffer)
{
    const auto numSamples  = buffer.getNumSamples();
    const auto numChannels = juce::jmin (buffer.getNumChannels(), 2);

    if (numSamples <= 0 || numChannels <= 0)
        return;

    thresholdSmoother.setTargetValue (getParam (threshold));
    ratioSmoother.setTargetValue (getParam (ratio));
    makeupSmoother.setTargetValue (getParam (makeup));

    // Zaman sabitleri blok başına (yumuşatma gerektirmez: seviye değil, hız).
    const auto attackCoeff  = coefficientFor (getParam (attack), currentSampleRate);
    const auto releaseCoeff = coefficientFor (getParam (release), currentSampleRate);

    auto* left  = buffer.getWritePointer (0);
    auto* right = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    float blockMaxReduction = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const auto thresholdDb = thresholdSmoother.getNextValue();
        const auto ratioValue  = ratioSmoother.getNextValue();
        const auto makeupDb    = makeupSmoother.getNextValue();

        // 1) Kanallar bağlı tepe algılama: iki kanal aynı azaltımı alır
        //    (stereo görüntü kaymaz).
        auto peak = std::abs (left[i]);

        if (right != nullptr)
            peak = juce::jmax (peak, std::abs (right[i]));

        // 2) İstenen azaltım (dB, pozitif).
        const auto target = -computeGainDb (gainToDb (peak), thresholdDb, ratioValue);

        // 3) Dallanan tepe yumuşatıcı: artarken attack, azalırken release.
        const auto coeff = target > reductionDb ? attackCoeff : releaseCoeff;
        reductionDb = target + coeff * (reductionDb - target);

        blockMaxReduction = juce::jmax (blockMaxReduction, reductionDb);

        // 4) Kazanç: azaltım + makeup.
        const auto gain = dbToGain (makeupDb - reductionDb);

        left[i] *= gain;

        if (right != nullptr)
            right[i] *= gain;
    }

    // Denormal koruması: çok küçük azaltım sıfıra yuvarlanır.
    if (reductionDb < 1.0e-6f)
        reductionDb = 0.0f;

    gainReductionDb.store (blockMaxReduction, std::memory_order_relaxed);
}
} // namespace phly::core
