#include "WidthModule.h"

namespace phly::core
{
namespace
{
    /** Tek örneğe mid/side genişlik + L/R swap harmanı uygular.

        mid  = (L + R) / 2
        side = (L - R) / 2 x width    (width: 0 = mono, 1 = değişmez, 2 = geniş)
        L'   = mid + side,  R' = mid - side

        swapMix: 0 = normal, 1 = L/R yer değişmiş. Aradaki değerler yumuşak
        geçiş harmanıdır (SWAP düğmesi 20 ms'de tıksız döner; harmanın ortasında
        iki kanal kısa süreliğine mono'ya yaklaşır). */
    inline void applyWidthSample (float& left, float& right, float width, float swapMix)
    {
        const auto mid  = (left + right) * 0.5f;
        const auto side = (left - right) * 0.5f * width;

        const auto normalLeft  = mid + side;
        const auto normalRight = mid - side;

        if (swapMix <= 0.0f)
        {
            left  = normalLeft;
            right = normalRight;
        }
        else if (swapMix >= 1.0f)
        {
            left  = normalRight;
            right = normalLeft;
        }
        else
        {
            // Harman: out = normal + (swap'li - normal) x mix
            left  = normalLeft  + (normalRight - normalLeft) * swapMix;
            right = normalRight + (normalLeft  - normalRight) * swapMix;
        }
    }
}

//==============================================================================
const ModuleType& WidthModule::getStaticType()
{
    static const ModuleType type = []
    {
        ModuleType result;
        result.typeId      = "width";
        result.displayName = "WIDTH";

        // Width: %0 (mono) ... %200 (geniş). %100 = değişmez; knob'un tam ortası.
        ParamDescriptor widthParam;
        widthParam.id           = "width";
        widthParam.name         = "Width";
        widthParam.kind         = ParamKind::Knob;
        widthParam.range        = { 0.0f, 200.0f, 1.0f };
        widthParam.defaultValue = 100.0f;
        widthParam.textFromValue = [] (float value)
        {
            return juce::String (juce::roundToInt (value)) + "%";
        };
        widthParam.valueFromText = [] (const juce::String& text)
        {
            return juce::jlimit (0.0f, 200.0f, text.getFloatValue());
        };
        widthParam.displayValueFromValue = [] (float value)
        {
            return juce::String (juce::roundToInt (value));
        };
        widthParam.displayUnitFromValue = [] (float) { return juce::String ("%"); };
        result.params.push_back (std::move (widthParam));

        // Mono: çıkışı mono'ya katlar ("width = 0"). Varsayılan: kapalı.
        ParamDescriptor monoParam;
        monoParam.id           = "mono";
        monoParam.name         = "Mono";
        monoParam.kind         = ParamKind::Toggle;
        monoParam.defaultValue = 0.0f;
        result.params.push_back (std::move (monoParam));

        // Swap: sol/sağ kanalları yer değiştirir. Varsayılan: kapalı.
        ParamDescriptor swapParam;
        swapParam.id           = "swap";
        swapParam.name         = "Swap";
        swapParam.kind         = ParamKind::Toggle;
        swapParam.defaultValue = 0.0f;
        result.params.push_back (std::move (swapParam));

        return result;
    }();

    return type;
}

//==============================================================================
WidthModule::WidthModule()
    : Module (getStaticType())
{
}

void WidthModule::prepare (double sampleRate, int)
{
    // 20 ms yumuşatma rampaları (marka standardı: PhlyGain ile aynı his).
    widthSmoother.reset (sampleRate, 0.02);
    widthSmoother.setCurrentAndTargetValue (getParam (mono) > 0.5f ? 0.0f
                                                                  : getParam (width) * 0.01f);

    swapSmoother.reset (sampleRate, 0.02);
    swapSmoother.setCurrentAndTargetValue (getParam (swap) > 0.5f ? 1.0f : 0.0f);
}

void WidthModule::reset()
{
    widthSmoother.setCurrentAndTargetValue (widthSmoother.getTargetValue());
    swapSmoother.setCurrentAndTargetValue (swapSmoother.getTargetValue());
}

void WidthModule::process (juce::AudioBuffer<float>& buffer)
{
    const auto numSamples  = buffer.getNumSamples();
    const auto numChannels = buffer.getNumChannels();

    if (numSamples <= 0 || numChannels <= 0)
        return;

    // Hedef genişlik çarpanı: mono açıksa 0 (tam katlama), değilse % -> 0..2.
    // Hedef swap harmanı: düğme kapalıysa 0, açıksa 1.
    // Her iki geçiş de 20 ms yumuşatıcıdan geçer: tık oluşmaz.
    const auto monoOn      = getParam (mono) > 0.5f;
    const auto targetWidth = monoOn ? 0.0f : getParam (width) * 0.01f;
    const auto targetSwap  = getParam (swap) > 0.5f ? 1.0f : 0.0f;

    if (! juce::approximatelyEqual (targetWidth, widthSmoother.getTargetValue()))
        widthSmoother.setTargetValue (targetWidth);

    if (! juce::approximatelyEqual (targetSwap, swapSmoother.getTargetValue()))
        swapSmoother.setTargetValue (targetSwap);

    // Mono bus: genişlik anlamsızdır (side bileşeni yok) — dokunmadan geç.
    if (numChannels < 2)
        return;

    auto* left  = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);

    if (widthSmoother.isSmoothing() || swapSmoother.isSmoothing())
    {
        // Rampa sürüyor: örnek örnek yumuşatılmış değerleri uygula.
        for (int i = 0; i < numSamples; ++i)
            applyWidthSample (left[i], right[i], widthSmoother.getNextValue(), swapSmoother.getNextValue());
    }
    else
    {
        // Rampa yokken sabit değerler yeter.
        const auto widthValue = widthSmoother.getCurrentValue();
        const auto swapMix    = swapSmoother.getCurrentValue();

        for (int i = 0; i < numSamples; ++i)
            applyWidthSample (left[i], right[i], widthValue, swapMix);
    }
}
} // namespace phly::core
