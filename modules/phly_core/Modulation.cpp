#include "Modulation.h"

#include <algorithm>
#include <cmath>

namespace phly::core
{
namespace
{
    float finiteOr (float value, float fallback) noexcept
    {
        return std::isfinite (value) ? value : fallback;
    }

    float clampFinite (float value, float lo, float hi, float fallback) noexcept
    {
        return juce::jlimit (lo, hi, finiteOr (value, fallback));
    }

    float wrapPhase (float value) noexcept
    {
        if (! std::isfinite (value))
            return 0.0f;

        return value - std::floor (value);
    }

    float smoothingCoefficient (float milliseconds, double sampleRate) noexcept
    {
        const double seconds = juce::jmax (0.0001, (double) milliseconds * 0.001);
        return (float) (1.0 - std::exp (-1.0 / (seconds * juce::jmax (1.0, sampleRate))));
    }
}

//==============================================================================
float syncDivisionBeats (SyncDivision division) noexcept
{
    switch (division)
    {
        case SyncDivision::quarter:          return 1.0f;
        case SyncDivision::eighth:           return 0.5f;
        case SyncDivision::eighthTriplet:    return 1.0f / 3.0f;
        case SyncDivision::sixteenth:        return 0.25f;
        case SyncDivision::half:             return 2.0f;
        case SyncDivision::bar:              return 4.0f;
        case SyncDivision::quarterTriplet:   return 2.0f / 3.0f;
        case SyncDivision::sixteenthTriplet: return 1.0f / 6.0f;
    }

    return 1.0f;
}

//==============================================================================
ModulationState ModulationState::sanitised() const
{
    ModulationState out = *this;
    out.version = 1;

    for (auto& lfo : out.lfos)
    {
        lfo.rateHz = clampFinite (lfo.rateHz, minLfoRateHz, maxLfoRateHz, 0.5f);
        lfo.phase = wrapPhase (lfo.phase);
        lfo.fadeInSeconds = clampFinite (lfo.fadeInSeconds, 0.0f, 5.0f, 0.0f);

        const int shape = juce::jlimit (0, 5, (int) lfo.shape);
        lfo.shape = (LfoShape) shape;

        const int division = juce::jlimit (0, 7, (int) lfo.division);
        lfo.division = (SyncDivision) division;
    }

    out.envelope.bandUid = juce::jmax (0, out.envelope.bandUid);
    out.envelope.attackMs = clampFinite (out.envelope.attackMs, 0.1f, 200.0f, 10.0f);
    out.envelope.releaseMs = clampFinite (out.envelope.releaseMs, 1.0f, 2000.0f, 200.0f);
    out.envelope.sensitivityDb = clampFinite (out.envelope.sensitivityDb, -24.0f, 24.0f, 0.0f);
    out.envelope.gain = clampFinite (out.envelope.gain, 0.0f, 4.0f, 1.0f);

    const int requested = juce::jlimit (0, maxModulationRoutes, numRoutes);
    int kept = 0;

    for (int i = 0; i < requested; ++i)
    {
        auto route = routes[(size_t) i];

        if (! isValidModulationSource (route.sourceId) || route.targetUid <= 0)
            continue;

        route.depth = clampFinite (route.depth, minDepth, maxDepth, 0.0f);
        route.paramIndex = route.targetIsBandGain ? -1 : juce::jmax (0, route.paramIndex);
        out.routes[(size_t) kept++] = route;
    }

    out.numRoutes = kept;
    return out;
}

//==============================================================================
ModulationEngine::ModulationEngine()
{
    for (auto& value : sourceValues)
        value.store (0.0f, std::memory_order_relaxed);

    for (auto& value : routeOffsets)
        value.store (0.0f, std::memory_order_relaxed);

    for (auto& value : macroValues)
        value.store (0.0f, std::memory_order_relaxed);

    for (auto& runtime : routeRuntime)
    {
        runtime.smoother.reset (sampleRate, modulationSmoothingSeconds);
        runtime.smoother.setCurrentAndTargetValue (0.0f);
    }

    currentState = sharedState;
}

//==============================================================================
void ModulationEngine::prepare (double newSampleRate, int newMaxBlockSize)
{
    sampleRate = (std::isfinite (newSampleRate) && newSampleRate > 0.0) ? newSampleRate : 48000.0;
    maxBlockSize = juce::jmax (1, newMaxBlockSize);

    for (auto& runtime : routeRuntime)
    {
        runtime.smoother.reset (sampleRate, modulationSmoothingSeconds);
        runtime.smoother.setCurrentAndTargetValue (0.0f);
    }

    reset();
}

void ModulationEngine::reset()
{
    for (auto& runtime : lfoRuntime)
    {
        runtime.phase = 0.0;
        runtime.elapsedSamples = 0.0;
    }

    envelopeRuntime.value = 0.0f;
    envelopeBandUid = currentState.envelope.bandUid;
    wasPlaying = false;

    for (auto& runtime : routeRuntime)
    {
        runtime.smoother.reset (sampleRate, modulationSmoothingSeconds);
        runtime.smoother.setCurrentAndTargetValue (0.0f);
        runtime.releasing = false;
    }

    for (auto& value : sourceValues)
        value.store (0.0f, std::memory_order_relaxed);

    for (auto& value : routeOffsets)
        value.store (0.0f, std::memory_order_relaxed);

    // Makro değerleri host otomasyonundan gelir; reset onları silmez.
    for (int i = 0; i < numMacros; ++i)
        sourceValues[(size_t) macroSourceId (i)].store (
            macroValues[(size_t) i].load (std::memory_order_relaxed),
            std::memory_order_relaxed);

    syncState (currentState);
}

//==============================================================================
void ModulationEngine::setState (const ModulationState& newState)
{
    const auto clean = newState.sanitised();

    const juce::SpinLock::ScopedLockType lock (stateLock);
    sharedState = clean;
}

ModulationState ModulationEngine::getState() const
{
    const juce::SpinLock::ScopedLockType lock (stateLock);
    return sharedState;
}

//==============================================================================
void ModulationEngine::setMacroValue (int index, float value01) noexcept
{
    if (index < 0 || index >= numMacros)
        return;

    const float value = clampFinite (value01, 0.0f, 1.0f, 0.0f);

    macroValues[(size_t) index].store (value, std::memory_order_relaxed);

    // İlk process'ten önce de UI/route testleri doğru değeri görsün.
    sourceValues[(size_t) macroSourceId (index)].store (value, std::memory_order_relaxed);
}

float ModulationEngine::getMacroValue (int index) const noexcept
{
    if (index < 0 || index >= numMacros)
        return 0.0f;

    return macroValues[(size_t) index].load (std::memory_order_relaxed);
}

//==============================================================================
void ModulationEngine::syncState (const ModulationState& state) noexcept
{
    envelopeRuntime.attackCoeff = smoothingCoefficient (state.envelope.attackMs, sampleRate);
    envelopeRuntime.releaseCoeff = smoothingCoefficient (state.envelope.releaseMs, sampleRate);

    if (state.envelope.bandUid != envelopeBandUid)
    {
        envelopeBandUid = state.envelope.bandUid;
        envelopeRuntime.value = 0.0f;
    }

    for (int i = 0; i < maxModulationRoutes; ++i)
    {
        auto& runtime = routeRuntime[(size_t) i];

        if (i < state.numRoutes)
        {
            const auto& route = state.routes[(size_t) i];

            const bool same = runtime.metadataValid
                              && runtime.sourceId == route.sourceId
                              && runtime.targetUid == route.targetUid
                              && runtime.paramIndex == route.paramIndex
                              && runtime.targetIsBandGain == route.targetIsBandGain;

            if (! same)
            {
                runtime.smoother.reset (sampleRate, modulationSmoothingSeconds);
                runtime.smoother.setCurrentAndTargetValue (0.0f);
            }

            runtime.active = true;
            runtime.releasing = false;
            runtime.metadataValid = true;
            runtime.sourceId = route.sourceId;
            runtime.targetUid = route.targetUid;
            runtime.paramIndex = route.paramIndex;
            runtime.targetIsBandGain = route.targetIsBandGain;
        }
        else if (runtime.active && ! runtime.releasing)
        {
            // Route silindi: sıfıra yumuşat, sonra yayından çıkar.
            runtime.releasing = true;
            runtime.smoother.setTargetValue (0.0f);
        }
    }
}

//==============================================================================
void ModulationEngine::resetTransport (const ModulationState& state, double ppq) noexcept
{
    for (int i = 0; i < numLfos; ++i)
    {
        auto& runtime = lfoRuntime[(size_t) i];

        runtime.phase = state.lfos[(size_t) i].sync
                            ? ppq / (double) syncDivisionBeats (state.lfos[(size_t) i].division)
                            : 0.0;
        runtime.elapsedSamples = 0.0;
    }

    envelopeRuntime.value = 0.0f;
}

//==============================================================================
void ModulationEngine::process (int numSamples, double bpm, double ppq, bool isPlaying,
                                const float* envelopeInput) noexcept
{
    if (numSamples <= 0 || sampleRate <= 0.0)
        return;

    // Ses iş parçacığı beklemez: kilit doluysa son snapshot'la devam eder.
    ModulationState snapshot;
    const ModulationState* state = &currentState;

    {
        const juce::SpinLock::ScopedTryLockType lock (stateLock);

        if (lock.isLocked())
        {
            snapshot = sharedState;
            currentState = snapshot;
            state = &snapshot;
        }
    }

    syncState (*state);

    if (isPlaying && ! wasPlaying)
        resetTransport (*state, std::isfinite (ppq) ? ppq : 0.0);

    wasPlaying = isPlaying;

    const double safeBpm = (std::isfinite (bpm) && bpm > 0.0) ? bpm : 120.0;
    const double safePpq = std::isfinite (ppq) ? ppq : 0.0;

    int processed = 0;

    while (processed < numSamples)
    {
        const int length = juce::jmin (modulationControlInterval, numSamples - processed);

        std::array<float, maxModulationSources + 1> sources {};

        for (int i = 0; i < numLfos; ++i)
            sources[(size_t) lfoSourceId (i)] = evaluateLfo (state->lfos[(size_t) i],
                                                             lfoRuntime[(size_t) i], i,
                                                             safeBpm, safePpq, processed, isPlaying);

        const float envelopeGain = clampFinite (state->envelope.gain, 0.0f, 4.0f, 1.0f);
        sources[(size_t) envelopeSourceId] = juce::jlimit (0.0f, 1.0f,
                                                           envelopeRuntime.value * envelopeGain);

        for (int i = 0; i < numMacros; ++i)
            sources[(size_t) macroSourceId (i)] =
                macroValues[(size_t) i].load (std::memory_order_relaxed);

        for (int id = 1; id <= maxModulationSources; ++id)
        {
            sources[(size_t) id] = finiteOr (sources[(size_t) id], 0.0f);
            sourceValues[(size_t) id].store (sources[(size_t) id], std::memory_order_relaxed);
        }

        for (int i = 0; i < maxModulationRoutes; ++i)
        {
            auto& runtime = routeRuntime[(size_t) i];
            float offset = 0.0f;

            if (i < state->numRoutes)
            {
                const auto& route = state->routes[(size_t) i];
                const float source = sources[(size_t) juce::jlimit (1, maxModulationSources,
                                                                    route.sourceId)];

                float amount = source * clampFinite (route.depth, minDepth, maxDepth, 0.0f);

                if (route.invert)
                    amount = -amount;

                if (route.exponential)
                    amount = std::copysign (amount * amount, amount);

                amount = finiteOr (amount, 0.0f);

                runtime.active = true;
                runtime.releasing = false;
                runtime.smoother.setTargetValue (amount);
                offset = runtime.smoother.skip (length);
            }
            else if (runtime.active)
            {
                runtime.smoother.setTargetValue (0.0f);
                offset = runtime.smoother.skip (length);

                if (! runtime.smoother.isSmoothing())
                {
                    runtime.active = false;
                    runtime.releasing = false;
                    offset = 0.0f;
                }
            }

            routeOffsets[(size_t) i].store (finiteOr (offset, 0.0f),
                                            std::memory_order_relaxed);
        }

        for (int i = 0; i < numLfos; ++i)
            advanceLfo (state->lfos[(size_t) i], lfoRuntime[(size_t) i], length, safeBpm);

        updateEnvelope (state->envelope,
                        envelopeInput != nullptr ? envelopeInput + processed : nullptr,
                        length);

        processed += length;
    }
}

//==============================================================================
float ModulationEngine::evaluateLfo (const LfoSettings& settings, LfoRuntime& runtime,
                                      int lfoIndex, double bpm, double ppq,
                                      int sampleOffset, bool isPlaying) noexcept
{
    const double safeBpm = (std::isfinite (bpm) && bpm > 0.0) ? bpm : 120.0;
    double basePhase = runtime.phase;

    if (settings.sync && isPlaying)
    {
        const double beats = ppq
                             + ((double) sampleOffset / juce::jmax (1.0, sampleRate))
                                   * (safeBpm / 60.0);

        basePhase = beats / (double) syncDivisionBeats (settings.division);
        runtime.phase = basePhase;
    }

    const double absolutePhase = basePhase + (double) settings.phase;
    const double wrapped = absolutePhase - std::floor (absolutePhase);

    float raw = shapeValue (settings.shape, (float) wrapped, absolutePhase, lfoIndex);
    raw = finiteOr (raw, 0.0f);

    float fade = 1.0f;
    const double fadeSamples = (double) settings.fadeInSeconds * sampleRate;

    if (fadeSamples > 0.0)
        fade = (float) juce::jlimit (0.0, 1.0, runtime.elapsedSamples / fadeSamples);

    if (settings.bipolar)
        return raw * fade;

    return (raw + 1.0f) * 0.5f * fade;
}

void ModulationEngine::advanceLfo (const LfoSettings& settings, LfoRuntime& runtime,
                                   int numSamples, double bpm) noexcept
{
    double cyclesPerSecond = 0.0;

    if (settings.sync)
    {
        const double safeBpm = (std::isfinite (bpm) && bpm > 0.0) ? bpm : 120.0;
        cyclesPerSecond = (safeBpm / 60.0) / (double) syncDivisionBeats (settings.division);
    }
    else
    {
        cyclesPerSecond = (double) clampFinite (settings.rateHz, minLfoRateHz, maxLfoRateHz, 0.5f);
    }

    cyclesPerSecond = std::isfinite (cyclesPerSecond) ? cyclesPerSecond : 0.0;

    runtime.phase += cyclesPerSecond * (double) numSamples / juce::jmax (1.0, sampleRate);
    runtime.elapsedSamples += (double) numSamples;
}

float ModulationEngine::shapeValue (LfoShape shape, float wrappedPhase,
                                    double absolutePhase, int lfoIndex) const noexcept
{
    switch (shape)
    {
        case LfoShape::sine:
            return (float) std::sin ((double) wrappedPhase
                                     * juce::MathConstants<double>::twoPi);

        case LfoShape::triangle:
            return 1.0f - 4.0f * std::abs (wrappedPhase - 0.5f);

        case LfoShape::sawUp:
            return 2.0f * wrappedPhase - 1.0f;

        case LfoShape::sawDown:
            return 1.0f - 2.0f * wrappedPhase;

        case LfoShape::square:
            return wrappedPhase < 0.5f ? 1.0f : -1.0f;

        case LfoShape::sampleHold:
        {
            const auto cycle = (std::int64_t) std::floor (absolutePhase);

            std::uint64_t x = (std::uint64_t) cycle
                              + 0x9E3779B97F4A7C15ull * (std::uint64_t) (lfoIndex + 1);

            x ^= x >> 30;
            x *= 0xBF58476D1CE4E5B9ull;
            x ^= x >> 27;
            x *= 0x94D049BB133111EBull;
            x ^= x >> 31;

            const float unit = (float) (x >> 40) * (1.0f / 16777216.0f);
            return unit * 2.0f - 1.0f;
        }
    }

    return 0.0f;
}

//==============================================================================
void ModulationEngine::updateEnvelope (const EnvelopeSettings& settings,
                                       const float* input, int numSamples) noexcept
{
    const float sensitivity = juce::Decibels::decibelsToGain (
        clampFinite (settings.sensitivityDb, -24.0f, 24.0f, 0.0f));

    float value = envelopeRuntime.value;

    for (int i = 0; i < numSamples; ++i)
    {
        float sample = input != nullptr ? std::abs (input[i]) : 0.0f;

        if (! std::isfinite (sample))
            sample = 0.0f;

        sample *= sensitivity;

        const float coefficient = sample > value ? envelopeRuntime.attackCoeff
                                                 : envelopeRuntime.releaseCoeff;

        value += (sample - value) * coefficient;
        value = juce::jlimit (0.0f, 1.0f, value);
    }

    envelopeRuntime.value = value;
}

//==============================================================================
float ModulationEngine::getSourceValue (int sourceId) const noexcept
{
    if (sourceId >= firstMacroSourceId && sourceId < firstMacroSourceId + numMacros)
        return macroValues[(size_t) (sourceId - firstMacroSourceId)].load (std::memory_order_relaxed);

    if (sourceId >= 1 && sourceId <= maxModulationSources)
        return sourceValues[(size_t) sourceId].load (std::memory_order_relaxed);

    return 0.0f;
}

float ModulationEngine::getRouteOffset (int routeIndex) const noexcept
{
    if (routeIndex < 0 || routeIndex >= maxModulationRoutes)
        return 0.0f;

    return routeOffsets[(size_t) routeIndex].load (std::memory_order_relaxed);
}

int ModulationEngine::copyActiveRoutes (ActiveModulationRoute* dest, int capacity) const noexcept
{
    if (dest == nullptr || capacity <= 0)
        return 0;

    int count = 0;

    for (int i = 0; i < maxModulationRoutes && count < capacity; ++i)
    {
        const auto& runtime = routeRuntime[(size_t) i];

        if (! runtime.active)
            continue;

        auto& out = dest[count++];
        out.sourceId = runtime.sourceId;
        out.targetUid = runtime.targetUid;
        out.paramIndex = runtime.paramIndex;
        out.targetIsBandGain = runtime.targetIsBandGain;
        out.offset = routeOffsets[(size_t) i].load (std::memory_order_relaxed);
    }

    return count;
}
} // namespace phly::core
