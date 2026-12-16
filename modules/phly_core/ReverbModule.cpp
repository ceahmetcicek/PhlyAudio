#include "ReverbModule.h"

#include <cmath>

namespace phly::core
{
namespace
{
    constexpr int coefficientInterval = 16;

    // Hat uzunlukları (ms, 1.0x size): asal sayılara yakın, ortak katı yok —
    // tekrar eden desen (flutter) oluşmaz.
    constexpr float baseDelaysMs[ReverbModule::numLines]
        { 29.7f, 37.1f, 41.3f, 47.9f, 53.7f, 61.1f, 67.3f, 73.9f };

    // Difüzör gecikmeleri (ms): kısa ve asal; iki kanalda hafif farklı
    // (stereo görüntü açılır).
    constexpr float diffuserMs[2][ReverbModule::numDiffusers]
        { { 4.7f, 7.3f, 11.1f, 17.3f }, { 5.3f, 8.1f, 12.7f, 19.1f } };

    juce::NormalisableRange<float> logRange (float start, float end)
    {
        juce::NormalisableRange<float> range { start, end };
        range.setSkewForCentre (std::sqrt (start * end));
        return range;
    }

    float parseNumber (const juce::String& text, float start, float end)
    {
        const auto trimmed = text.trim();
        const auto multiplier = trimmed.containsIgnoreCase ("k") ? 1000.0f : 1.0f;
        return juce::jlimit (start, end, trimmed.retainCharacters ("0123456789.-").getFloatValue() * multiplier);
    }

    juce::String percentValue (float v) { return juce::String (juce::roundToInt (v)); }

    juce::String secondsValue (float s)
    {
        return s < 9.995f ? juce::String (s, 2) : juce::String (s, 1);
    }

    juce::String frequencyValue (float hz)
    {
        return hz < 999.5f ? juce::String (juce::roundToInt (hz)) : juce::String (hz / 1000.0f, 2);
    }

    juce::String frequencyUnit (float hz)
    {
        return hz < 999.5f ? juce::String ("Hz") : juce::String ("kHz");
    }

    ParamDescriptor percentParam (const juce::String& id, const juce::String& name, float defaultValue)
    {
        ParamDescriptor param;
        param.id           = id;
        param.name         = name;
        param.kind         = ParamKind::Knob;
        param.range        = { 0.0f, 100.0f, 1.0f };
        param.defaultValue = defaultValue;
        param.textFromValue = [] (float v) { return percentValue (v) + " %"; };
        param.valueFromText = [] (const juce::String& t) { return parseNumber (t, 0.0f, 100.0f); };
        param.displayValueFromValue = [] (float v) { return percentValue (v); };
        param.displayUnitFromValue  = [] (float) { return juce::String ("%"); };
        return param;
    }
}

//==============================================================================
void ReverbModule::DelayLine::setLength (int samples)
{
    length = juce::jmax (4, samples);
    buffer.assign ((size_t) length, 0.0f);
    writeIndex = 0;
}

void ReverbModule::DelayLine::clear()
{
    std::fill (buffer.begin(), buffer.end(), 0.0f);
    writeIndex = 0;
}

float ReverbModule::DelayLine::read (float delaySamples) const noexcept
{
    const auto clamped = juce::jlimit (1.0f, (float) length - 2.0f, delaySamples);
    auto position = (double) writeIndex - (double) clamped;

    // Yazma okumasından sonra yapıldığı için konum tam olarak length'e
    // yuvarlanabilir (float hassasiyeti); tek bir toplama yeterli değildir.
    if (position < 0.0)
        position += (double) length;
    else if (position >= (double) length)
        position -= (double) length;

    const int index0 = (int) position;
    const int index1 = (index0 + 1) % length;
    const auto fraction = (float) (position - (double) index0);

    return buffer[(size_t) index0] + (buffer[(size_t) index1] - buffer[(size_t) index0]) * fraction;
}

void ReverbModule::DelayLine::write (float value) noexcept
{
    buffer[(size_t) writeIndex] = value;
    writeIndex = (writeIndex + 1) % length;
}

float ReverbModule::Diffuser::process (float input) noexcept
{
    // Schroeder allpass: y = -g·x + d + g·y_delayed  (burada sabit gecikme).
    const auto delayed = line.read ((float) line.length - 1.0f);
    const auto toStore = input + delayed * coefficient;
    line.write (toStore);
    return delayed - toStore * coefficient;
}

//==============================================================================
const ModuleType& ReverbModule::getStaticType()
{
    static const ModuleType type = []
    {
        ModuleType result;
        result.typeId      = "reverb";
        result.displayName = "VERB";
        result.cardColumns = 4; // 4 x 2: size/decay/predelay/damping + lowcut/width/mix

        result.params.push_back (percentParam ("size", "Size", 60.0f));

        ParamDescriptor decayParam;
        decayParam.id           = "decay";
        decayParam.name         = "Decay";
        decayParam.kind         = ParamKind::Knob;
        decayParam.range        = logRange (0.2f, 20.0f);
        decayParam.defaultValue = 2.0f;
        decayParam.unitLabel    = "s";
        decayParam.textFromValue = [] (float v) { return secondsValue (v) + " s"; };
        decayParam.valueFromText = [] (const juce::String& t) { return parseNumber (t, 0.2f, 20.0f); };
        decayParam.displayValueFromValue = [] (float v) { return secondsValue (v); };
        decayParam.displayUnitFromValue  = [] (float) { return juce::String ("s"); };
        result.params.push_back (std::move (decayParam));

        ParamDescriptor preDelayParam;
        preDelayParam.id           = "predelay";
        preDelayParam.name         = "Pre-Delay";
        preDelayParam.kind         = ParamKind::Knob;
        preDelayParam.range        = { 0.0f, 250.0f, 1.0f };
        preDelayParam.defaultValue = 20.0f;
        preDelayParam.unitLabel    = "ms";
        preDelayParam.textFromValue = [] (float v) { return juce::String (juce::roundToInt (v)) + " ms"; };
        preDelayParam.valueFromText = [] (const juce::String& t) { return parseNumber (t, 0.0f, 250.0f); };
        preDelayParam.displayValueFromValue = [] (float v) { return juce::String (juce::roundToInt (v)); };
        preDelayParam.displayUnitFromValue  = [] (float) { return juce::String ("ms"); };
        result.params.push_back (std::move (preDelayParam));

        result.params.push_back (percentParam ("damping", "Damping", 40.0f));

        ParamDescriptor lowCutParam;
        lowCutParam.id           = "lowcut";
        lowCutParam.name         = "Low Cut";
        lowCutParam.kind         = ParamKind::Knob;
        lowCutParam.range        = logRange (20.0f, 500.0f);
        lowCutParam.defaultValue = 60.0f;
        lowCutParam.unitLabel    = "Hz";
        lowCutParam.textFromValue = [] (float v) { return frequencyValue (v) + " " + frequencyUnit (v); };
        lowCutParam.valueFromText = [] (const juce::String& t) { return parseNumber (t, 20.0f, 500.0f); };
        lowCutParam.displayValueFromValue = [] (float v) { return frequencyValue (v); };
        lowCutParam.displayUnitFromValue  = [] (float v) { return frequencyUnit (v); };
        result.params.push_back (std::move (lowCutParam));

        result.params.push_back (percentParam ("width", "Width", 100.0f));
        result.params.push_back (percentParam ("mix", "Mix", 25.0f));

        return result;
    }();

    return type;
}

//==============================================================================
ReverbModule::ReverbModule()
    : Module (getStaticType())
{
}

void ReverbModule::prepare (double sampleRate, int)
{
    currentSampleRate = sampleRate;

    for (int l = 0; l < numLines; ++l)
    {
        // En büyük size (1.6x) + ara değer payı.
        baseDelaySamples[(size_t) l] = baseDelaysMs[l] * 0.001f * (float) sampleRate;
        lines[(size_t) l].setLength ((int) std::ceil (baseDelaySamples[(size_t) l] * 1.6f) + 8);
    }

    for (int ch = 0; ch < 2; ++ch)
    {
        for (int d = 0; d < numDiffusers; ++d)
        {
            auto& diffuser = diffusers[(size_t) ch][(size_t) d];
            diffuser.line.setLength ((int) std::ceil (diffuserMs[ch][d] * 0.001f * (float) sampleRate) + 2);
            diffuser.coefficient = 0.7f;
        }

        preDelayLines[(size_t) ch].setLength ((int) std::ceil (maxPreDelaySeconds * sampleRate) + 8);
    }

    sizeAmount.reset (sampleRate, 0.05);
    mixAmount.reset (sampleRate, 0.02);
    widthAmount.reset (sampleRate, 0.02);
    preDelaySamples.reset (sampleRate, 0.05);
    decaySeconds.reset (sampleRate, 0.05);
    dampingHz.reset (sampleRate, 0.02);
    lowCutHz.reset (sampleRate, 0.02);

    sizeAmount.setCurrentAndTargetValue (getParam (size) * 0.01f);
    mixAmount.setCurrentAndTargetValue (getParam (mix) * 0.01f);
    widthAmount.setCurrentAndTargetValue (getParam (width) * 0.01f);
    preDelaySamples.setCurrentAndTargetValue (getParam (preDelay) * 0.001f * (float) sampleRate);
    decaySeconds.setCurrentAndTargetValue (getParam (decay));
    dampingHz.setCurrentAndTargetValue (juce::jmap (getParam (damping), 0.0f, 100.0f, 20000.0f, 1200.0f));
    lowCutHz.setCurrentAndTargetValue (getParam (lowCut));

    reset();
    updateLineTargets();
}

void ReverbModule::reset()
{
    for (auto& line : lines)
        line.clear();

    for (auto& channel : diffusers)
        for (auto& diffuser : channel)
            diffuser.line.clear();

    for (auto& line : preDelayLines)
        line.clear();

    dampingState = {};
    lowCutState = {};
}

void ReverbModule::updateLineTargets()
{
    // Hat kazancı: RT60 -> g = 10^(-3 · T / RT60); her hat kendi uzunluğunca.
    const auto sizeScale = juce::jmap (sizeAmount.getCurrentValue(), 0.0f, 1.0f, 0.5f, 1.6f);
    const auto rt60 = juce::jmax (0.05f, decaySeconds.getCurrentValue());

    for (int l = 0; l < numLines; ++l)
    {
        const auto delaySeconds = baseDelaySamples[(size_t) l] * sizeScale / (float) currentSampleRate;
        lineGain[(size_t) l] = std::pow (10.0f, -3.0f * delaySeconds / rt60);
    }

    dampingCoefficient = 1.0f - std::exp (-juce::MathConstants<float>::twoPi
                                          * dampingHz.getCurrentValue() / (float) currentSampleRate);
    dampingCoefficient = juce::jlimit (0.005f, 1.0f, dampingCoefficient);

    lowCutCoefficients = phly::eq_dsp::makeCoefficients (phly::eq_dsp::Shape::lowCut,
                                                         lowCutHz.getCurrentValue(), 0.0f, 0.7071f, currentSampleRate);
}

//==============================================================================
void ReverbModule::process (juce::AudioBuffer<float>& buffer)
{
    const int numChannels = juce::jmin (buffer.getNumChannels(), 2);
    const int numSamples = buffer.getNumSamples();

    if (numChannels <= 0 || numSamples <= 0 || lines[0].length <= 0)
        return;

    sizeAmount.setTargetValue (getParam (size) * 0.01f);
    mixAmount.setTargetValue (getParam (mix) * 0.01f);
    widthAmount.setTargetValue (getParam (width) * 0.01f);
    preDelaySamples.setTargetValue (getParam (preDelay) * 0.001f * (float) currentSampleRate);
    decaySeconds.setTargetValue (getParam (decay));
    dampingHz.setTargetValue (juce::jmap (getParam (damping), 0.0f, 100.0f, 20000.0f, 1200.0f));
    lowCutHz.setTargetValue (getParam (lowCut));

    auto* left = buffer.getWritePointer (0);
    auto* right = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int start = 0; start < numSamples; start += coefficientInterval)
    {
        const int length = juce::jmin (coefficientInterval, numSamples - start);

        // Kazançlar ve filtre katsayıları alt blok başına.
        sizeAmount.skip (length);
        decaySeconds.skip (length);
        dampingHz.skip (length);
        lowCutHz.skip (length);
        updateLineTargets();

        const auto sizeScale = juce::jmap (sizeAmount.getCurrentValue(), 0.0f, 1.0f, 0.5f, 1.6f);

        for (int i = start; i < start + length; ++i)
        {
            const auto wetAmount = mixAmount.getNextValue();
            const auto stereoWidth = widthAmount.getNextValue();
            const auto preDelayAmount = preDelaySamples.getNextValue();

            const auto dryLeft = left[i];
            const auto dryRight = right != nullptr ? right[i] : dryLeft;

            // Pre-delay.
            preDelayLines[0].write (dryLeft);
            auto inLeft = preDelayAmount < 1.0f ? dryLeft : preDelayLines[0].read (preDelayAmount);

            auto inRight = inLeft;

            if (right != nullptr)
            {
                preDelayLines[1].write (dryRight);
                inRight = preDelayAmount < 1.0f ? dryRight : preDelayLines[1].read (preDelayAmount);
            }

            // Difüzörler (kanal başına 4 kademe allpass).
            for (int d = 0; d < numDiffusers; ++d)
            {
                inLeft = diffusers[0][(size_t) d].process (inLeft);
                inRight = diffusers[1][(size_t) d].process (inRight);
            }

            // FDN: hatları oku, damping + low cut, Hadamard ile karıştır.
            std::array<float, numLines> readings {};

            for (int l = 0; l < numLines; ++l)
            {
                auto value = lines[(size_t) l].read (baseDelaySamples[(size_t) l] * sizeScale);

                // Damping: tek kutuplu alçak geçiren (kuyrukta yüksekler söner).
                auto& state = dampingState[(size_t) l];
                state += dampingCoefficient * (value - state);
                value = state;

                value = phly::eq_dsp::process (value, lowCutState[(size_t) l], lowCutCoefficients);
                readings[(size_t) l] = value * lineGain[(size_t) l];
            }

            // Hadamard (8x8, hızlı dönüşüm): kayıpsız karıştırma.
            std::array<float, numLines> mixed = readings;

            for (int span = 1; span < numLines; span *= 2)
            {
                std::array<float, numLines> next {};

                for (int l = 0; l < numLines; ++l)
                {
                    const int partner = l ^ span;
                    next[(size_t) l] = (l & span) ? mixed[(size_t) partner] - mixed[(size_t) l]
                                                  : mixed[(size_t) l] + mixed[(size_t) partner];
                }

                mixed = next;
            }

            constexpr float hadamardScale = 0.35355339f; // 1/sqrt(8)

            for (int l = 0; l < numLines; ++l)
            {
                const auto input = (l % 2 == 0 ? inLeft : inRight) * 0.5f;
                lines[(size_t) l].write (input + mixed[(size_t) l] * hadamardScale);
            }

            // Stereo çıkış: çift hatlar sol, tek hatlar sağ.
            float wetLeft = 0.0f, wetRight = 0.0f;

            for (int l = 0; l < numLines; ++l)
                (l % 2 == 0 ? wetLeft : wetRight) += readings[(size_t) l];

            wetLeft *= 0.5f;
            wetRight *= 0.5f;

            // Genişlik: mid/side ile daralt (0 = mono kuyruk).
            const auto mid = (wetLeft + wetRight) * 0.5f;
            const auto side = (wetLeft - wetRight) * 0.5f * stereoWidth;
            wetLeft = mid + side;
            wetRight = mid - side;

            left[i] = dryLeft + (wetLeft - dryLeft) * wetAmount;

            if (right != nullptr)
                right[i] = dryRight + (wetRight - dryRight) * wetAmount;
        }
    }

    for (auto& state : lowCutState)
        phly::eq_dsp::snapToZero (state);

    for (auto& state : dampingState)
        if (std::abs (state) < 1.0e-15f)
            state = 0.0f;
}
} // namespace phly::core
