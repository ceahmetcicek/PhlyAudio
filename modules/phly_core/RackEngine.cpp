#include "RackEngine.h"

#include <cmath>

namespace phly::core
{
namespace
{
    /** Solo/mute + çıkış kazancı -> bandın hedef kazancı (lineer; 0 = sessiz). */
    float bandGainTarget (bool solo, bool mute, bool anySolo, float gainDb) noexcept
    {
        if (mute || (anySolo && ! solo))
            return 0.0f;

        // 0 dB tam 1.0 olsun: tek bantlı boş rack örnek-örnek passthrough kalır.
        return gainDb == 0.0f ? 1.0f : juce::Decibels::decibelsToGain (gainDb);
    }

    float clampSplit (float hz) noexcept
    {
        return juce::jlimit (RackEngine::minSplitHz, RackEngine::maxSplitHz, hz);
    }
}

//==============================================================================
RackEngine::RackEngine()
{
    for (auto& flag : busy)
        flag.store (false);
}

RackEngine::~RackEngine()
{
    // Zamanlayıcı yalnızca mesaj iş parçacığında durdurulabilir; motor,
    // işlemciyle aynı yaşam döngüsünde yıkılır (mesaj iş parçacığı).
    stopTimer();
}

//==============================================================================
bool RackEngine::isTransitionActive() const noexcept
{
    return pendingIdx.load() >= 0 || fadeRunning.load();
}

//==============================================================================
void RackEngine::prepare (double sampleRate, int maxBlockSize, int maxChannels)
{
    const int numChannels = juce::jmax (1, maxChannels);

    preparedSampleRate.store (sampleRate);
    preparedBlockSize.store (maxBlockSize);
    preparedChannels.store (numChannels);

    scratchCapacity = juce::jmax (maxBlockSize, 4096);
    scratchA.setSize (numChannels, scratchCapacity, false, true);
    scratchB.setSize (numChannels, scratchCapacity, false, true);
    envelopeScratch.setSize (1, scratchCapacity, false, true);

    for (auto& band : bandScratch)
        band.setSize (numChannels, scratchCapacity, false, true);

    modulation.prepare (sampleRate, maxBlockSize);

    fadeLength = juce::jmax (1, juce::roundToInt (crossfadeSeconds * sampleRate));
    fadePos = 0;

    // Havuzu sıfırla (host, prepare sırasında processBlock çağırmaz).
    for (int i = 0; i < numBuffers; ++i)
    {
        auto& layout = layouts[(size_t) i];
        layout.numBands = 0;

        for (auto& band : layout.bands)
            band.slots.clear();

        busy[(size_t) i].store (false);
    }

    pendingIdx.store (-1);
    currentIdx = -1;
    fadeFromIdx = -1;
    fadeActive = false;
    fadeRunning.store (false);
    numAppliedModulationTargets = 0;

    // Son tarifi geçişsiz kur: hazırlık sınırında fade'e gerek yok.
    if (! lastBands.empty())
    {
        buildLayout (0, lastBands);
        busy[0].store (true);
        currentIdx = 0;
    }

    bandsDirty = false;
}

//==============================================================================
void RackEngine::setBands (std::vector<BandRecipe> newBands)
{
    lastBands = std::move (newBands);
    bandsDirty = true;

    // Henüz prepare edilmediyse yeniden denemeye gerek yok: prepare() son
    // tarifi kendisi kurar (işlemci kurucusu da buraya düşer).
    if (! tryApplyPendingBands() && preparedSampleRate.load() > 0.0 && ! isTimerRunning())
        startTimer (15); // kısa aralıklarla yeniden dene; ara istekler birleşir
}

void RackEngine::setRecipes (std::vector<SlotRecipe> newRecipes)
{
    std::vector<BandRecipe> bands;

    if (! newRecipes.empty())
    {
        BandRecipe band;
        band.uid = 1;
        band.slots = std::move (newRecipes);
        bands.push_back (std::move (band));
    }

    setBands (std::move (bands));
}

//==============================================================================
void RackEngine::setSlotParam (int uid, int paramIndex, float value)
{
    // 1) Bekleyen yeniden kurmalar da en güncel değeri görsün.
    for (auto& band : lastBands)
        for (auto& recipe : band.slots)
            if (recipe.uid == uid
                && paramIndex >= 0 && paramIndex < (int) recipe.paramValues.size())
                recipe.paramValues[(size_t) paramIndex] = value;

    // 2) Yaşayan tüm örnekler (atomik yazım: ses iş parçacığı güvenli).
    for (auto& layout : layouts)
        for (auto& band : layout.bands)
            for (auto& slot : band.slots)
                if (slot.uid == uid && slot.module != nullptr
                    && paramIndex >= 0 && paramIndex < slot.module->getNumParams())
                    slot.module->setParam (paramIndex, value);
}

void RackEngine::setSlotParamLive (int uid, int paramIndex, float value) noexcept
{
    // Yalnızca ses iş parçacığının sahip olduğu yapılar: yeniden kurulan
    // tamponlara (mesaj iş parçacığı yazar) dokunmamak için current/fade.
    for (const int layoutIndex : { currentIdx, fadeFromIdx })
    {
        if (layoutIndex < 0 || layoutIndex >= numBuffers)
            continue;

        auto& layout = layouts[(size_t) layoutIndex];

        for (auto& band : layout.bands)
            for (auto& slot : band.slots)
                if (slot.uid == uid && slot.module != nullptr
                    && paramIndex >= 0 && paramIndex < slot.module->getNumParams())
                    slot.module->setParam (paramIndex, value);
    }
}

void RackEngine::setBandSplit (int bandUid, float splitHz)
{
    const auto hz = clampSplit (splitHz);

    for (auto& band : lastBands)
        if (band.uid == bandUid)
            band.splitHz = hz;

    for (auto& layout : layouts)
        for (auto& band : layout.bands)
            if (band.uid == bandUid)
                band.splitHz.store (hz);
}

void RackEngine::setBandGain (int bandUid, float gainDb)
{
    for (auto& band : lastBands)
        if (band.uid == bandUid)
            band.gainDb = gainDb;

    for (auto& layout : layouts)
        for (auto& band : layout.bands)
            if (band.uid == bandUid)
                band.gainDb.store (gainDb);
}

void RackEngine::setModulationState (const phly::core::ModulationState& state)
{
    modulation.setState (state);
}

void RackEngine::setTransport (double bpm, double ppq, bool isPlaying) noexcept
{
    transportBpm.store ((std::isfinite (bpm) && bpm > 0.0) ? bpm : 120.0);
    transportPpq.store (std::isfinite (ppq) ? ppq : 0.0);
    transportPlaying.store (isPlaying);
}

void RackEngine::setBandSoloMute (int bandUid, bool solo, bool mute)
{
    for (auto& band : lastBands)
        if (band.uid == bandUid)
        {
            band.solo = solo;
            band.mute = mute;
        }

    for (auto& layout : layouts)
        for (auto& band : layout.bands)
            if (band.uid == bandUid)
            {
                band.solo.store (solo);
                band.mute.store (mute);
            }
}

float RackEngine::getSlotGainReduction (int uid) const
{
    // Yalnızca meşgul tamponlara bakılır (çalan / solan / yayınlanmış).
    // Yapılar yalnızca mesaj iş parçacığında kurulur; bu çağrı da oradan
    // gelir: kurma ile okuma çakışmaz. Modülün göstergesi atomiktir.
    float result = 0.0f;

    for (int i = 0; i < numBuffers; ++i)
    {
        if (! busy[(size_t) i].load())
            continue;

        const auto& layout = layouts[(size_t) i];

        for (int b = 0; b < layout.numBands; ++b)
            for (const auto& slot : layout.bands[(size_t) b].slots)
                if (slot.uid == uid && slot.module != nullptr && ! slot.bypassed)
                    result = juce::jmax (result, slot.module->getGainReductionDb());
    }

    return result;
}

//==============================================================================
void RackEngine::timerCallback()
{
    if (tryApplyPendingBands())
        stopTimer();
}

//==============================================================================
bool RackEngine::tryApplyPendingBands()
{
    if (! bandsDirty)
        return true;

    if (preparedSampleRate.load() <= 0.0)
        return false; // henüz prepare edilmedi; prepare() kendisi kurar

    const int index = pickFreeBuffer();

    if (index < 0)
        return false; // tüm tamponlar kısa süreliğine meşgul; sonra yeniden dene

    buildLayout (index, lastBands);

    // Yayınla; okunmadan eskimiş bir bekleyen varsa tamponunu geri al
    // (iki exchange atomik olarak sıralanır: kimse iki tamponu birden almaz).
    const int previous = pendingIdx.exchange (index, std::memory_order_acq_rel);

    if (previous >= 0)
        busy[(size_t) previous].store (false);

    bandsDirty = false;
    return true;
}

//==============================================================================
int RackEngine::pickFreeBuffer()
{
    for (int i = 0; i < numBuffers; ++i)
    {
        bool expected = false;

        if (busy[(size_t) i].compare_exchange_strong (expected, true))
            return i;
    }

    return -1;
}

//==============================================================================
void RackEngine::buildLayout (int bufferIndex, const std::vector<BandRecipe>& recipes)
{
    auto& layout = layouts[(size_t) bufferIndex];

    const auto sampleRate = preparedSampleRate.load();
    const int blockSize = juce::jmax (32, preparedBlockSize.load());
    const int numChannels = juce::jmax (1, preparedChannels.load());

    layout.numBands = juce::jmin ((int) recipes.size(), maxBands);

    bool anySolo = false;

    for (int b = 0; b < layout.numBands; ++b)
        anySolo = anySolo || recipes[(size_t) b].solo;

    for (int b = 0; b < maxBands; ++b)
    {
        auto& band = layout.bands[(size_t) b];
        band.slots.clear();

        if (b >= layout.numBands)
            continue;

        const auto& recipe = recipes[(size_t) b];

        band.uid = recipe.uid;
        band.splitHz.store (clampSplit (recipe.splitHz));
        band.solo.store (recipe.solo);
        band.mute.store (recipe.mute);
        band.gainDb.store (recipe.gainDb);
        band.modOffsetNormalized.store (0.0f);

        band.gain.reset (sampleRate, crossfadeSeconds);
        band.gain.setCurrentAndTargetValue (bandGainTarget (recipe.solo, recipe.mute, anySolo, recipe.gainDb));

        for (const auto& slotRecipe : recipe.slots)
        {
            auto module = phly::core::createModule (slotRecipe.typeId);

            if (module == nullptr)
                continue; // bilinmeyen tür: slot atlanır (eski/kirli durum dosyası)

            const int numParams = juce::jmin ((int) slotRecipe.paramValues.size(),
                                              module->getNumParams());

            for (int p = 0; p < numParams; ++p)
                module->setParam (p, slotRecipe.paramValues[(size_t) p]);

            // prepare(), rampaları az önce yazılan güncel değerlerden başlatır.
            module->prepare (sampleRate, blockSize);

            Slot slot;
            slot.uid = slotRecipe.uid;
            slot.bypassed = slotRecipe.bypassed;
            slot.module = std::move (module);
            band.slots.push_back (std::move (slot));
        }
    }

    // Crossover'lar: bant j ile j+1 arası; alt bantlara (k < j) allpass eşleniği.
    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) blockSize, (juce::uint32) numChannels };

    for (int j = 0; j + 1 < layout.numBands; ++j)
    {
        auto& crossover = layout.crossovers[(size_t) j];
        const auto hz = clampSplit (recipes[(size_t) j].splitHz);

        crossover.split.prepare (spec);
        crossover.split.setCutoffFrequency (hz);

        for (int k = 0; k < j; ++k)
        {
            auto& allpass = crossover.allpass[(size_t) k];
            allpass.setType (juce::dsp::LinkwitzRileyFilterType::allpass);
            allpass.prepare (spec);
            allpass.setCutoffFrequency (hz);
        }

        crossover.frequency.reset (sampleRate, crossfadeSeconds);
        crossover.frequency.setCurrentAndTargetValue (hz);
    }
}

//==============================================================================
void RackEngine::process (juce::AudioBuffer<float>& buffer)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (numSamples <= 0 || numChannels <= 0 || scratchCapacity <= 0)
        return; // prepare edilmediyse: güvenli passthrough

    const double sr = preparedSampleRate.load();
    const double bpm = transportBpm.load();
    const double basePpq = transportPpq.load();
    const bool playing = transportPlaying.load();

    int offset = 0;

    while (offset < numSamples)
    {
        const int chunk = juce::jmin (numSamples - offset,
                                      juce::jmin (scratchCapacity, modulationQuantum));

        // Yeni yapı yalnızca süren bir fade YOKKEN devralınır: geçişler
        // asla üst üste binmez (tık yok garantisinin çekirdeği).
        if (! fadeActive)
            consumePending();

        // Envelope girişi: global seçimde rack girişinin mono toplamı.
        // Bant seçiliyse processLayoutInto(), zincirden ÖNCE o bandın
        // split sonrası sinyalini envelopeScratch'e yazar (bir kontrol
        // kuantumu gecikmeyle; 1.33 ms @ 48 kHz).
        auto* envelope = envelopeScratch.getWritePointer (0);

        if (modulation.getEnvelopeBandUid() == 0)
        {
            const auto* left = buffer.getReadPointer (0, offset);
            const auto* right = numChannels > 1 ? buffer.getReadPointer (1, offset) : nullptr;

            for (int i = 0; i < chunk; ++i)
                envelope[i] = right != nullptr ? 0.5f * (left[i] + right[i]) : left[i];
        }

        const double chunkPpq = basePpq + (sr > 0.0
                                               ? ((double) offset / sr) * (bpm / 60.0)
                                               : 0.0);

        applyModulation (chunk, bpm, chunkPpq, playing, envelope);
        processChunk (buffer, offset, chunk);
        offset += chunk;
    }
}

//==============================================================================
void RackEngine::processChunk (juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    const int numChannels = juce::jmin (juce::jmin (buffer.getNumChannels(),
                                                    scratchA.getNumChannels()),
                                        scratchB.getNumChannels());

    if (numChannels <= 0 || numSamples <= 0)
        return;

    // Kanal görünümü: mevcut belleğe atıftır, ayırma yapmaz.
    juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), numChannels,
                                   startSample, numSamples);

    if (fadeActive)
    {
        juce::AudioBuffer<float> fadeSourceView (scratchA.getArrayOfWritePointers(), numChannels,
                                                 0, numSamples);
        juce::AudioBuffer<float> newLayoutView (scratchB.getArrayOfWritePointers(), numChannels,
                                                0, numSamples);

        processLayoutInto (fadeFromIdx, view, fadeSourceView); // eski (veya kuru)
        processLayoutInto (currentIdx, view, newLayoutView);   // yeni

        const auto step = 1.0f / (float) fadeLength;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const auto* source = fadeSourceView.getReadPointer (ch);
            const auto* target = newLayoutView.getReadPointer (ch);
            auto* out = view.getWritePointer (ch);

            for (int i = 0; i < numSamples; ++i)
            {
                const auto t = juce::jlimit (0.0f, 1.0f, (float) (fadePos + i) * step);
                out[i] = source[i] + (target[i] - source[i]) * t;
            }
        }

        fadePos += numSamples;

        if (fadePos >= fadeLength)
            finishFade();
    }
    else if (currentIdx >= 0)
    {
        processLayoutInto (currentIdx, view, view);
    }

    // currentIdx < 0 ve fade yok: boş yapı = passthrough (dokunma yok).
}

//==============================================================================
void RackEngine::processLayoutInto (int layoutIndex, const juce::AudioBuffer<float>& source,
                                    juce::AudioBuffer<float>& dest)
{
    const int numChannels = juce::jmin (source.getNumChannels(), dest.getNumChannels());
    const int numSamples = dest.getNumSamples();

    // Kaynak ile hedef ayrıysa önce kopyala (hedef, kuru sinyalin taşıyıcısı).
    if (&source != &dest)
        for (int ch = 0; ch < numChannels; ++ch)
            dest.copyFrom (ch, 0, source, ch, 0, numSamples);

    if (layoutIndex < 0 || layoutIndex >= numBuffers)
        return; // "kuru" kaynak: kopya yeterli (passthrough)

    auto& layout = layouts[(size_t) layoutIndex];

    const int envelopeBandUid = modulation.getEnvelopeBandUid();
    const bool captureEnvelope = envelopeBandUid != 0 && layoutIndex == currentIdx;

    if (layout.numBands <= 0)
    {
        // Seçili bant yoksa envelope girişini sessize al; aksi hâlde son
        // çözümlenen bloğun sinyali tekrar tekrar okunurdu.
        if (captureEnvelope)
            envelopeScratch.clear (0, numSamples);

        return;
    }

    updateBandGainTargets (layout);

    // Tek bant: crossover yok — v0.1 seri rack'iyle örnek-örnek aynı yol.
    if (layout.numBands == 1)
    {
        auto& band = layout.bands[0];

        if (captureEnvelope)
        {
            if (band.uid == envelopeBandUid)
                captureEnvelopeInput (dest, numSamples);
            else
                envelopeScratch.clear (0, numSamples);
        }

        processChain (band, dest);

        if (band.gain.isSmoothing() || band.gain.getTargetValue() != 1.0f)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                const auto gain = band.gain.getNextValue();

                for (int ch = 0; ch < numChannels; ++ch)
                    dest.getWritePointer (ch)[i] *= gain;
            }
        }

        return;
    }

    // Çok bant: ayır -> her bandı kendi zincirinde işle -> kazançla topla.
    splitIntoBands (layout, dest, numChannels);
    dest.clear (0, numSamples);

    for (int b = 0; b < layout.numBands; ++b)
    {
        auto& band = layout.bands[(size_t) b];
        juce::AudioBuffer<float> bandView (bandScratch[(size_t) b].getArrayOfWritePointers(),
                                           numChannels, 0, numSamples);

        if (captureEnvelope && band.uid == envelopeBandUid)
            captureEnvelopeInput (bandView, numSamples);

        processChain (band, bandView);

        if (! band.gain.isSmoothing())
        {
            const auto gain = band.gain.getTargetValue();

            if (gain > 0.0f)
                for (int ch = 0; ch < numChannels; ++ch)
                    dest.addFrom (ch, 0, bandView, ch, 0, numSamples, gain);

            continue;
        }

        for (int i = 0; i < numSamples; ++i)
        {
            const auto gain = band.gain.getNextValue();

            for (int ch = 0; ch < numChannels; ++ch)
                dest.getWritePointer (ch)[i] += bandView.getReadPointer (ch)[i] * gain;
        }
    }
}

//==============================================================================
void RackEngine::splitIntoBands (Layout& layout, const juce::AudioBuffer<float>& source, int numChannels)
{
    const int numBands = layout.numBands;
    const int numSamples = source.getNumSamples();

    for (int start = 0; start < numSamples; start += splitUpdateInterval)
    {
        const int length = juce::jmin (splitUpdateInterval, numSamples - start);

        // Crossover frekansları: canlı değere çarpımsal 20 ms yumuşatma;
        // katsayılar alt blok başına bir kez güncellenir.
        for (int j = 0; j + 1 < numBands; ++j)
        {
            auto& crossover = layout.crossovers[(size_t) j];
            crossover.frequency.setTargetValue (clampSplit (layout.bands[(size_t) j].splitHz.load()));

            if (crossover.frequency.isSmoothing())
            {
                const auto hz = crossover.frequency.skip (length);
                crossover.split.setCutoffFrequency (hz);

                for (int k = 0; k < j; ++k)
                    crossover.allpass[(size_t) k].setCutoffFrequency (hz);
            }
        }

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const auto* input = source.getReadPointer (ch, start);

            std::array<float*, maxBands> out {};

            for (int b = 0; b < numBands; ++b)
                out[(size_t) b] = bandScratch[(size_t) b].getWritePointer (ch, start);

            for (int i = 0; i < length; ++i)
            {
                auto rest = input[i];

                for (int j = 0; j + 1 < numBands; ++j)
                {
                    auto& crossover = layout.crossovers[(size_t) j];
                    float low = 0.0f, high = 0.0f;

                    crossover.split.processSample (ch, rest, low, high);
                    out[(size_t) j][i] = low;

                    // Alt bantlar bu crossover'ın faz dönüşünü de alır:
                    // toplamda tüm bantlar aynı allpass zincirinden geçmiş olur.
                    for (int k = 0; k < j; ++k)
                        out[(size_t) k][i] = crossover.allpass[(size_t) k].processSample (ch, out[(size_t) k][i]);

                    rest = high;
                }

                out[(size_t) (numBands - 1)][i] = rest;
            }
        }
    }

    // Örnek-örnek işleme: filtre durumlarındaki denormalleri temizle.
    for (int j = 0; j + 1 < numBands; ++j)
    {
        auto& crossover = layout.crossovers[(size_t) j];
        crossover.split.snapToZero();

        for (int k = 0; k < j; ++k)
            crossover.allpass[(size_t) k].snapToZero();
    }
}

//==============================================================================
void RackEngine::captureEnvelopeInput (const juce::AudioBuffer<float>& bandAudio, int numSamples) noexcept
{
    const int length = juce::jmin (numSamples, envelopeScratch.getNumSamples());
    const int numChannels = bandAudio.getNumChannels();

    if (length <= 0 || numChannels <= 0)
        return;

    auto* dest = envelopeScratch.getWritePointer (0);
    const auto* left = bandAudio.getReadPointer (0);

    if (numChannels == 1)
    {
        juce::FloatVectorOperations::copy (dest, left, length);
        return;
    }

    const auto* right = bandAudio.getReadPointer (1);
    juce::FloatVectorOperations::add (dest, left, right, length);
    juce::FloatVectorOperations::multiply (dest, 0.5f, length);
}

void RackEngine::processChain (Band& band, juce::AudioBuffer<float>& audio)
{
    for (auto& slot : band.slots)
        if (! slot.bypassed && slot.module != nullptr)
            slot.module->process (audio);
}

void RackEngine::updateBandGainTargets (Layout& layout)
{
    bool anySolo = false;

    for (int b = 0; b < layout.numBands; ++b)
        anySolo = anySolo || layout.bands[(size_t) b].solo.load();

    // Tek bantta solo anlamsızdır (kendini dinlemek = her şeyi dinlemek).
    if (layout.numBands == 1)
        anySolo = false;

    for (int b = 0; b < layout.numBands; ++b)
    {
        auto& band = layout.bands[(size_t) b];

        const float baseDb = juce::jlimit (minBandGainDb, maxBandGainDb, band.gainDb.load());
        const float modOffset = band.modOffsetNormalized.load();
        float effectiveDb = baseDb;

        if (modOffset != 0.0f)
        {
            const float normalizedBase = (baseDb - minBandGainDb)
                                         / (maxBandGainDb - minBandGainDb);
            const float normalized = juce::jlimit (0.0f, 1.0f, normalizedBase + modOffset);
            effectiveDb = minBandGainDb + normalized * (maxBandGainDb - minBandGainDb);
        }

        band.gain.setTargetValue (bandGainTarget (band.solo.load(), band.mute.load(), anySolo,
                                                  effectiveDb));
    }
}

//==============================================================================
void RackEngine::clearAppliedModulationTargets() noexcept
{
    const std::array<int, 2> activeLayouts { currentIdx, fadeFromIdx };

    for (int t = 0; t < numAppliedModulationTargets; ++t)
    {
        const auto& target = appliedModulationTargets[(size_t) t];

        for (const int layoutIndex : activeLayouts)
        {
            if (layoutIndex < 0 || layoutIndex >= numBuffers)
                continue;

            auto& layout = layouts[(size_t) layoutIndex];

            for (int b = 0; b < layout.numBands; ++b)
            {
                auto& band = layout.bands[(size_t) b];

                if (target.bandGain)
                {
                    if (band.uid == target.uid)
                        band.modOffsetNormalized.store (0.0f);

                    continue;
                }

                for (auto& slot : band.slots)
                {
                    if (slot.uid != target.uid || slot.module == nullptr)
                        continue;

                    if (target.paramIndex >= 0
                        && target.paramIndex < slot.module->getNumParams())
                        slot.module->clearModulationOffset (target.paramIndex);
                }
            }
        }
    }

    numAppliedModulationTargets = 0;
}

void RackEngine::applyModulation (int numSamples, double bpm, double ppq, bool isPlaying,
                                  const float* envelopeInput)
{
    modulation.process (numSamples, bpm, ppq, isPlaying, envelopeInput);

    // Yalnızca ses tarafının sahip olduğu yapılar: serbest havuzdaki bir
    // layout'u mesaj iş parçacığı kuruyor olabilir; ona dokunulmaz.
    clearAppliedModulationTargets();

    phly::core::ActiveModulationRoute active[phly::core::maxModulationRoutes] {};
    const int numActive = modulation.copyActiveRoutes (active,
                                                       phly::core::maxModulationRoutes);

    if (numActive <= 0)
        return;

    std::array<ModulationTarget, phly::core::maxModulationRoutes> targets {};
    std::array<float, phly::core::maxModulationRoutes> sums {};
    int numTargets = 0;

    for (int i = 0; i < numActive; ++i)
    {
        const auto& route = active[i];
        int found = -1;

        for (int t = 0; t < numTargets; ++t)
            if (targets[(size_t) t].uid == route.targetUid
                && targets[(size_t) t].paramIndex == route.paramIndex
                && targets[(size_t) t].bandGain == route.targetIsBandGain)
            {
                found = t;
                break;
            }

        if (found < 0)
        {
            found = numTargets++;
            targets[(size_t) found].uid = route.targetUid;
            targets[(size_t) found].paramIndex = route.paramIndex;
            targets[(size_t) found].bandGain = route.targetIsBandGain;
            sums[(size_t) found] = 0.0f;
        }

        sums[(size_t) found] += route.offset;
    }

    const std::array<int, 2> activeLayouts { currentIdx, fadeFromIdx };

    for (int t = 0; t < numTargets; ++t)
    {
        const auto& target = targets[(size_t) t];
        const float sum = juce::jlimit (-1.0f, 1.0f, sums[(size_t) t]);

        for (const int layoutIndex : activeLayouts)
        {
            if (layoutIndex < 0 || layoutIndex >= numBuffers)
                continue;

            auto& layout = layouts[(size_t) layoutIndex];

            for (int b = 0; b < layout.numBands; ++b)
            {
                auto& band = layout.bands[(size_t) b];

                if (target.bandGain)
                {
                    if (band.uid == target.uid)
                        band.modOffsetNormalized.store (sum);

                    continue;
                }

                for (auto& slot : band.slots)
                {
                    if (slot.uid != target.uid || slot.module == nullptr)
                        continue;

                    if (target.paramIndex < 0
                        || target.paramIndex >= slot.module->getNumParams())
                        continue;

                    const auto& descriptor = slot.module->getType()
                                                 .params[(size_t) target.paramIndex];

                    if (descriptor.kind == phly::core::ParamKind::Knob)
                        slot.module->setModulationOffsetNormalized (target.paramIndex, sum);
                }
            }
        }
    }

    for (int t = 0; t < numTargets; ++t)
        appliedModulationTargets[(size_t) t] = targets[(size_t) t];

    numAppliedModulationTargets = numTargets;
}

//==============================================================================
void RackEngine::consumePending()
{
    const int index = pendingIdx.exchange (-1, std::memory_order_acq_rel);

    if (index < 0)
        return;

    // Savunma: olağan akışta burada bir fade sürmez (bkz. process); yine de
    // olursa öncekini kapatıp temiz bir geçişe başla.
    if (fadeActive)
        finishFade();

    fadeFromIdx = currentIdx; // -1 ise "kurudan" yumuşama (ilk yapı)
    currentIdx = index;
    fadePos = 0;
    fadeActive = true;
    fadeRunning.store (true);
}

//==============================================================================
void RackEngine::finishFade()
{
    if (fadeFromIdx >= 0)
        busy[(size_t) fadeFromIdx].store (false); // eski yapı artık boşta

    fadeFromIdx = -1;
    fadeActive = false;
    fadeRunning.store (false);
}

//==============================================================================
} // namespace phly::core
