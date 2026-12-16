#include "FxAutomation.h"

namespace phly::synth
{
namespace
{
juce::String fit (juce::String text, int maximumStringLength)
{
    return maximumStringLength > 0 ? text.substring (0, maximumStringLength) : text;
}
} // namespace

//==============================================================================
juce::String FxAutomationParameter::parameterId (int slotIndex, int paramIndex)
{
    return "fxSlot" + juce::String (slotIndex + 1) + "Param" + juce::String (paramIndex + 1);
}

juce::String FxAutomationParameter::parameterName (int slotIndex, int paramIndex)
{
    return "FX " + juce::String (slotIndex + 1) + " Param " + juce::String (paramIndex + 1);
}

FxAutomationParameter::FxAutomationParameter (int slotIndex, int paramIndex)
    : AudioParameterFloat (parameterId (slotIndex, paramIndex),
                           parameterName (slotIndex, paramIndex),
                           juce::NormalisableRange<float> (0.0f, 1.0f),
                           0.0f),
      slot (slotIndex),
      param (paramIndex)
{
    jassert (juce::isPositiveAndBelow (slotIndex, numSlots));
    jassert (juce::isPositiveAndBelow (paramIndex, numParams));
}

//==============================================================================
void FxAutomationParameter::setTarget (int newUid,
                                       const phly::core::ParamDescriptor* newDescriptor) noexcept
{
    targetDescriptor.store (newDescriptor, std::memory_order_release);
    targetUid.store (newUid, std::memory_order_release);
}

void FxAutomationParameter::clearTarget() noexcept
{
    targetDescriptor.store (nullptr, std::memory_order_release);
    targetUid.store (0, std::memory_order_release);
}

void FxAutomationParameter::setRealValue (float realValue)
{
    if (const auto* descriptor = getTargetDescriptor())
    {
        const auto clamped = juce::jlimit (descriptor->range.start,
                                           descriptor->range.end,
                                           realValue);
        setValueNotifyingHost (descriptor->range.convertTo0to1 (clamped));
    }
}

//==============================================================================
juce::String FxAutomationParameter::getName (int maximumStringLength) const
{
    const auto* descriptor = getTargetDescriptor();
    auto result = "FX " + juce::String (slot + 1) + " ";

    result << (descriptor != nullptr ? descriptor->name : juce::String ("-"));

    return fit (result, maximumStringLength);
}

juce::String FxAutomationParameter::getLabel() const
{
    const auto* descriptor = getTargetDescriptor();
    return descriptor != nullptr ? descriptor->unitLabel : juce::String();
}

juce::String FxAutomationParameter::getText (float normalised, int maximumStringLength) const
{
    const auto* descriptor = getTargetDescriptor();

    if (descriptor == nullptr)
        return {};

    const auto limited = juce::jlimit (0.0f, 1.0f, normalised);
    const auto real = descriptor->range.convertFrom0to1 (limited);

    juce::String text;

    if (descriptor->kind == phly::core::ParamKind::Toggle)
    {
        text = real >= 0.5f ? "On" : "Off";
    }
    else if (descriptor->kind == phly::core::ParamKind::Selector)
    {
        const auto index = juce::jlimit (0,
                                         juce::jmax (0, descriptor->choices.size() - 1),
                                         juce::roundToInt (real));
        text = descriptor->choices.isEmpty() ? juce::String (index)
                                             : descriptor->choices[index];
    }
    else
    {
        text = descriptor->textFromValue ? descriptor->textFromValue (real)
                                         : juce::String (real, 2);

        if (descriptor->unitLabel.isNotEmpty()
            && ! text.endsWithIgnoreCase (descriptor->unitLabel))
            text << ' ' << descriptor->unitLabel;
    }

    return fit (text, maximumStringLength);
}

int FxAutomationParameter::getNumSteps() const
{
    const auto* descriptor = getTargetDescriptor();

    if (descriptor != nullptr)
    {
        if (descriptor->kind == phly::core::ParamKind::Toggle)
            return 2;

        if (descriptor->kind == phly::core::ParamKind::Selector)
            return juce::jmax (1, descriptor->choices.size());
    }

    return juce::AudioProcessorParameter::getDefaultNumParameterSteps();
}
} // namespace phly::synth
