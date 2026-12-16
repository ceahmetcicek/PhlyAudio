#include "PluginProcessor.h"

#include <cmath>

#include "NestPresets.h"
#include "PluginEditor.h"

namespace
{
    // Yeni bir PhlyNest örneği üç bantla açılır (bas / orta / tiz).
    constexpr float defaultSplitLowHz  = 200.0f;
    constexpr float defaultSplitHighHz = 2000.0f;

    // v0.1'den taşınan tek bandın (kullanılmayan) üst kenarı.
    constexpr float unusedSplitHz = 1000.0f;
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout PhlyNestProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (int i = 0; i < phly::core::numMacros; ++i)
    {
        const auto id = "macro" + juce::String (i + 1);
        const auto name = "Macro " + juce::String (i + 1);

        auto attributes = juce::AudioParameterFloatAttributes()
                              .withLabel ("%")
                              .withStringFromValueFunction ([] (float value, int)
                              {
                                  return juce::String (juce::roundToInt (value)) + " %";
                              });

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 },
            name,
            juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f),
            0.0f,
            attributes));
    }

    return layout;
}

PhlyNestProcessor::PhlyNestProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    // Rack ve MOTION ağaçları APVTS durumunun ÇOCUKLARIDIR: böylece
    // getStateInformation / setStateInformation ek iş yapmadan ikisini taşır.
    rackTree = parameters.state.getOrCreateChildWithName ("RACK", nullptr);
    motionTree = parameters.state.getOrCreateChildWithName ("MOTION", nullptr);

    if (motionTree.getNumChildren() == 0)
        motionTree.copyPropertiesAndChildrenFrom (phlynest::motion::makeDefaultTree(), nullptr);

    for (int i = 0; i < phly::core::numMacros; ++i)
        macroParams[(size_t) i] = parameters.getRawParameterValue ("macro" + juce::String (i + 1));

    createDefaultBands();
    rebuildFromTree();
    applyMotionTree();
}

PhlyNestProcessor::~PhlyNestProcessor() = default;

//==============================================================================
phly::core::ModulationState PhlyNestProcessor::getMotionState() const
{
    return phlynest::motion::fromTree (motionTree);
}

void PhlyNestProcessor::setMotionState (const phly::core::ModulationState& state)
{
    beginUndoStep();
    motionTree.copyPropertiesAndChildrenFrom (phlynest::motion::toTree (state), &undoManager);
    applyMotionTree();
}

void PhlyNestProcessor::applyMotionTree()
{
    engine.setModulationState (phlynest::motion::fromTree (motionTree));
    ++motionVersion;
}

void PhlyNestProcessor::resetMotionTree()
{
    const auto defaultTree = phlynest::motion::makeDefaultTree();

    // Zaten boşsa gereksiz bir undo adımı üretme (eski presetlerin tek
    // adımda geri alınması korunur).
    if (motionTree.isEquivalentTo (defaultTree))
        return;

    motionTree.copyPropertiesAndChildrenFrom (defaultTree, &undoManager);
    applyMotionTree();
}

//==============================================================================
void PhlyNestProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    preparedSampleRate.store (sampleRate);

    engine.prepare (sampleRate, samplesPerBlockExpected,
                    juce::jmax (1, getTotalNumOutputChannels()));
}

void PhlyNestProcessor::releaseResources()
{
    // Motorun scratch tamponları prepare'da ayrılır; bırakılacak kilitli
    // kaynak yoktur (ses iş parçacığı önceden ayrılmış her şeyle çalışır).
}

bool PhlyNestProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();

    if (input.isDisabled() || output.isDisabled())
        return false;

    // Mono <-> mono, stereo <-> stereo (modüller mono sinyalde de çalışır).
    return input == output
           && (input == juce::AudioChannelSet::mono()
               || input == juce::AudioChannelSet::stereo());
}

//==============================================================================
void PhlyNestProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();

    if (numSamples <= 0 || buffer.getNumChannels() <= 0)
        return;

    // PhlyMotion transport'u: tempo senkron LFO'lar host'un pozisyonunu izler.
    double bpm = 120.0;
    double ppq = 0.0;
    bool playing = false;

    if (auto* hostPlayHead = getPlayHead())
        if (auto position = hostPlayHead->getPosition())
        {
            if (auto hostBpm = position->getBpm())
                bpm = *hostBpm;

            if (auto hostPpq = position->getPpqPosition())
                ppq = *hostPpq;

            playing = position->getIsPlaying();
        }

    engine.setTransport (bpm, ppq, playing);

    // Makro değerleri host otomasyonundan gelir (APVTS 0..100 -> 0..1).
    for (int i = 0; i < phly::core::numMacros; ++i)
        if (macroParams[(size_t) i] != nullptr)
            engine.getModulationEngine().setMacroValue (
                i, juce::jlimit (0.0f, 1.0f, macroParams[(size_t) i]->load() * 0.01f));

    // Spektrumlar: giriş (crossover'ların böldüğü sinyal) ve çıkış (işlenmiş).
    inputTap.push (buffer);

    engine.process (buffer);

    outputTap.push (buffer);
}

//==============================================================================
juce::AudioProcessorEditor* PhlyNestProcessor::createEditor()
{
    return new PhlyNestEditor (*this);
}

//==============================================================================
void PhlyNestProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyNestProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);

    if (xml == nullptr || ! xml->hasTagName (parameters.state.getType()))
        return;

    parameters.replaceState (juce::ValueTree::fromXml (*xml));

    rackTree = parameters.state.getChildWithName ("RACK");

    if (! rackTree.isValid())
    {
        rackTree = juce::ValueTree ("RACK");
        parameters.state.appendChild (rackTree, nullptr);
    }

    motionTree = parameters.state.getChildWithName ("MOTION");

    if (! motionTree.isValid())
    {
        motionTree = phlynest::motion::makeDefaultTree();
        parameters.state.appendChild (motionTree, nullptr);
    }
    else if (motionTree.getNumChildren() == 0)
    {
        motionTree.copyPropertiesAndChildrenFrom (phlynest::motion::makeDefaultTree(), nullptr);
    }

    migrateAndValidateTree();
    rebuildFromTree();
    applyMotionTree();

    // Yeni ağaç: eski ağaca bağlı geri alma adımları anlamsızlaştı.
    undoManager.clearUndoHistory();
    lastContinuousTarget.clear();
}

//==============================================================================
// Durum ağacı
//==============================================================================
juce::ValueTree PhlyNestProcessor::makeBand (int uid, float splitHz)
{
    juce::ValueTree band ("BAND");
    band.setProperty ("uid", uid, nullptr);
    band.setProperty ("split", (double) splitHz, nullptr);
    band.setProperty ("solo", false, nullptr);
    band.setProperty ("mute", false, nullptr);
    band.setProperty ("gain", 0.0, nullptr);
    return band;
}

void PhlyNestProcessor::createDefaultBands()
{
    if (rackTree.getNumChildren() > 0)
        return;

    rackTree.appendChild (makeBand (1, defaultSplitLowHz), nullptr);
    rackTree.appendChild (makeBand (2, defaultSplitHighHz), nullptr);
    rackTree.appendChild (makeBand (3, spectrumHighHz), nullptr);
    rackTree.setProperty ("selected", 0, nullptr);
}

void PhlyNestProcessor::migrateAndValidateTree()
{
    // 1) v0.1 durumu: SLOT'lar doğrudan RACK altında -> tek bir banda taşı
    //    (crossover yok: eski projeler örnek-örnek aynı sesle açılır).
    juce::Array<juce::ValueTree> legacySlots;

    for (const auto& child : rackTree)
        if (child.hasType ("SLOT"))
            legacySlots.add (child);

    if (! legacySlots.isEmpty())
    {
        auto band = makeBand (highestBandUid() + 1, unusedSplitHz);

        for (auto& slot : legacySlots)
        {
            rackTree.removeChild (slot, nullptr);
            band.appendChild (slot, nullptr);
        }

        rackTree.addChild (band, 0, nullptr);
    }

    // 2) Tanınmayan düğümler ve sınır dışı bantlar ayıklanır.
    for (int i = rackTree.getNumChildren(); --i >= 0;)
        if (! rackTree.getChild (i).hasType ("BAND") || i >= maxBands)
            rackTree.removeChild (i, nullptr);

    if (rackTree.getNumChildren() == 0)
        rackTree.appendChild (makeBand (1, unusedSplitHz), nullptr);

    // 3) Crossover'lar sıralı ve sınırlar içinde olmalı (bozuk/elle
    //    düzenlenmiş dosyalara karşı); setCrossoverHz kırpmayı yapar.
    for (int b = 0; b + 1 < getNumBands(); ++b)
        getBand (b).setProperty ("split", (double) juce::jlimit (phly::core::RackEngine::minSplitHz,
                                                                 phly::core::RackEngine::maxSplitHz,
                                                                 getBandHighHz (b)), nullptr);

    for (int b = 0; b + 1 < getNumBands(); ++b)
        setCrossoverHz (b, getBandHighHz (b));
}

juce::ValueTree PhlyNestProcessor::getBand (int band) const
{
    return rackTree.getChild (band);
}

juce::ValueTree PhlyNestProcessor::getSlot (int band, int slot) const
{
    return getBand (band).getChild (slot);
}

//==============================================================================
// Bantlar
//==============================================================================
int PhlyNestProcessor::getNumBands() const noexcept
{
    return rackTree.getNumChildren();
}

int PhlyNestProcessor::getBandUid (int band) const
{
    const auto node = getBand (band);
    return node.isValid() ? (int) node["uid"] : 0;
}

float PhlyNestProcessor::getBandLowHz (int band) const
{
    if (band <= 0)
        return spectrumLowHz;

    return getBandHighHz (band - 1);
}

float PhlyNestProcessor::getBandHighHz (int band) const
{
    if (band < 0 || band >= getNumBands() - 1)
        return spectrumHighHz;

    return (float) (double) getBand (band).getProperty ("split", (double) unusedSplitHz);
}

void PhlyNestProcessor::setCrossoverHz (int band, float hz)
{
    const int numBands = getNumBands();

    if (band < 0 || band >= numBands - 1)
        return;

    // Komşu crossover'lara en az 1 oktav; kenarlarda motor sınırları.
    const auto ratio = phly::core::RackEngine::minSplitRatio;
    const auto lo = band > 0 ? getBandHighHz (band - 1) * ratio
                             : phly::core::RackEngine::minSplitHz;
    const auto hi = band + 2 < numBands ? getBandHighHz (band + 1) / ratio
                                        : phly::core::RackEngine::maxSplitHz;

    const auto clamped = juce::jlimit (lo, juce::jmax (lo, hi), hz);

    auto node = getBand (band);
    beginContinuousUndoStep ("split:" + node["uid"].toString());
    node.setProperty ("split", (double) clamped, &undoManager);

    // Yapı değişmedi: canlı crossover'a ve bekleyen tarife tek noktadan yaz.
    engine.setBandSplit ((int) node["uid"], clamped);
}

bool PhlyNestProcessor::isBandSoloed (int band) const
{
    return (bool) getBand (band)["solo"];
}

bool PhlyNestProcessor::isBandMuted (int band) const
{
    return (bool) getBand (band)["mute"];
}

void PhlyNestProcessor::setBandSolo (int band, bool shouldSolo)
{
    auto node = getBand (band);

    if (! node.isValid())
        return;

    beginUndoStep();
    node.setProperty ("solo", shouldSolo, &undoManager);
    pushBandSoloMute (band);
}

void PhlyNestProcessor::setBandMute (int band, bool shouldMute)
{
    auto node = getBand (band);

    if (! node.isValid())
        return;

    beginUndoStep();
    node.setProperty ("mute", shouldMute, &undoManager);
    pushBandSoloMute (band);
}

float PhlyNestProcessor::getBandGainDb (int band) const
{
    // v0.4 ve öncesi dosyalarda nitelik yok: 0 dB.
    return (float) (double) getBand (band).getProperty ("gain", 0.0);
}

void PhlyNestProcessor::setBandGainDb (int band, float gainDb)
{
    auto node = getBand (band);

    if (! node.isValid())
        return;

    const auto clamped = juce::jlimit (minBandGainDb, maxBandGainDb, gainDb);

    beginContinuousUndoStep ("gain:" + node["uid"].toString());
    node.setProperty ("gain", (double) clamped, &undoManager);

    // Yapı değişmedi: canlı bant kazancına tek noktadan yaz.
    engine.setBandGain ((int) node["uid"], clamped);
}

void PhlyNestProcessor::pushBandSoloMute (int band)
{
    engine.setBandSoloMute (getBandUid (band), isBandSoloed (band), isBandMuted (band));
}

//==============================================================================
namespace
{
    /** Bandın logaritmik ortası; bölünemiyorsa (yeni crossover'ın iki yanı
        sınır kurallarına uymuyorsa) negatif döner. */
    float splitPointFor (float lowHz, float highHz, bool hasLowerCrossover, bool hasUpperCrossover)
    {
        const auto ratio = phly::core::RackEngine::minSplitRatio;
        const auto middle = std::sqrt (lowHz * highHz);

        if (middle < phly::core::RackEngine::minSplitHz || middle > phly::core::RackEngine::maxSplitHz)
            return -1.0f;

        if (hasLowerCrossover && middle / lowHz < ratio)
            return -1.0f;

        if (hasUpperCrossover && highHz / middle < ratio)
            return -1.0f;

        return middle;
    }
}

bool PhlyNestProcessor::canAddBand() const
{
    const int numBands = getNumBands();

    if (numBands >= maxBands)
        return false;

    for (int b = 0; b < numBands; ++b)
        if (splitPointFor (getBandLowHz (b), getBandHighHz (b), b > 0, b + 1 < numBands) > 0.0f)
            return true;

    return false;
}

bool PhlyNestProcessor::addBand()
{
    const int numBands = getNumBands();

    if (numBands >= maxBands)
        return false;

    // Önce seçili bant; bölünemiyorsa en geniş (oktav olarak) bölünebilir bant.
    auto splitFor = [this, numBands] (int b)
    {
        return splitPointFor (getBandLowHz (b), getBandHighHz (b), b > 0, b + 1 < numBands);
    };

    int target = getSelectedBand();

    if (splitFor (target) <= 0.0f)
    {
        target = -1;
        float widest = 0.0f;

        for (int b = 0; b < numBands; ++b)
        {
            const auto width = getBandHighHz (b) / getBandLowHz (b);

            if (splitFor (b) > 0.0f && width > widest)
            {
                widest = width;
                target = b;
            }
        }
    }

    if (target < 0)
        return false;

    const auto middle = splitFor (target);
    auto targetNode = getBand (target);

    // Yeni bant hedefin üst yarısıdır: hedefin eski üst kenarını devralır.
    auto newBand = makeBand (highestBandUid() + 1,
                             (float) (double) targetNode.getProperty ("split", (double) spectrumHighHz));
    beginUndoStep();
    targetNode.setProperty ("split", (double) middle, &undoManager);

    rackTree.addChild (newBand, target + 1, &undoManager);
    rackTree.setProperty ("selected", target + 1, nullptr); // görünüm: geçmişe girmez

    rebuildFromTree();
    return true;
}

void PhlyNestProcessor::removeBand (int band)
{
    const int numBands = getNumBands();

    if (numBands <= 1 || band < 0 || band >= numBands)
        return;

    // Aralık alt komşuya katılır: alt komşu bu bandın üst kenarını devralır.
    // (Son bant kaldırılırsa alt komşu son bant olur; ilk bant kaldırılırsa
    // üst komşu spektrumun altına kadar uzar.)
    beginUndoStep();

    if (band > 0 && band < numBands - 1)
        getBand (band - 1).setProperty ("split", getBand (band)["split"], &undoManager);

    rackTree.removeChild (band, &undoManager);

    const int selected = getSelectedBand();
    rackTree.setProperty ("selected", juce::jlimit (0, numBands - 2, selected > band ? selected - 1 : selected),
                          nullptr);

    rebuildFromTree();
}

int PhlyNestProcessor::getSelectedBand() const
{
    return juce::jlimit (0, juce::jmax (0, getNumBands() - 1), (int) rackTree["selected"]);
}

void PhlyNestProcessor::setSelectedBand (int band)
{
    // Görünüm durumu: yapı sayılmaz (motoru etkilemez), projeyle kaydedilir.
    rackTree.setProperty ("selected", juce::jlimit (0, juce::jmax (0, getNumBands() - 1), band), nullptr);
}

//==============================================================================
// Slotlar
//==============================================================================
int PhlyNestProcessor::getNumSlots (int band) const
{
    return getBand (band).getNumChildren();
}

juce::String PhlyNestProcessor::getSlotTypeId (int band, int slot) const
{
    const auto node = getSlot (band, slot);
    return node.isValid() ? node["type"].toString() : juce::String();
}

int PhlyNestProcessor::getSlotUid (int band, int slot) const
{
    const auto node = getSlot (band, slot);
    return node.isValid() ? (int) node["uid"] : 0;
}

PhlyNestProcessor::SlotAddress PhlyNestProcessor::findSlot (int uid) const
{
    for (int b = 0; b < getNumBands(); ++b)
    {
        const auto band = getBand (b);

        for (int s = 0; s < band.getNumChildren(); ++s)
            if ((int) band.getChild (s)["uid"] == uid)
                return { b, s };
    }

    return {};
}

bool PhlyNestProcessor::isSlotBypassed (int band, int slot) const
{
    const auto node = getSlot (band, slot);
    return node.isValid() && (bool) node["bypass"];
}

float PhlyNestProcessor::getSlotParamValue (int band, int slot, int paramIndex) const
{
    const auto node = getSlot (band, slot);

    if (! node.isValid())
        return 0.0f;

    const auto* type = phly::core::findModuleType (node["type"].toString());

    if (type == nullptr || paramIndex < 0 || paramIndex >= (int) type->params.size())
        return 0.0f;

    const auto& param = type->params[(size_t) paramIndex];
    return (float) (double) node.getProperty (param.id, param.defaultValue);
}

bool PhlyNestProcessor::addModule (int band, const juce::String& typeId)
{
    return insertModule (band, typeId, getNumSlots (band));
}

bool PhlyNestProcessor::insertModule (int band, const juce::String& typeId, int insertIndex)
{
    const auto* type = phly::core::findModuleType (typeId);
    auto bandNode = getBand (band);

    if (type == nullptr || ! bandNode.isValid())
        return false;

    juce::ValueTree slot ("SLOT");
    slot.setProperty ("uid", highestSlotUid() + 1, nullptr);
    slot.setProperty ("type", typeId, nullptr);
    slot.setProperty ("bypass", false, nullptr);

    // Slot nitelikleri: "uid" / "type" / "bypass". Modül parametre kimlikleri
    // bu üçüyle çakışamaz (marka kuralı); değerler kendi id'leriyle yazılır.
    for (const auto& param : type->params)
        slot.setProperty (param.id, (double) param.defaultValue, nullptr);

    beginUndoStep();
    bandNode.addChild (slot, juce::jlimit (0, bandNode.getNumChildren(), insertIndex), &undoManager);
    rebuildFromTree();
    return true;
}

void PhlyNestProcessor::removeSlot (int band, int slot)
{
    auto bandNode = getBand (band);

    if (slot < 0 || slot >= bandNode.getNumChildren())
        return;

    beginUndoStep();
    bandNode.removeChild (slot, &undoManager);
    rebuildFromTree();
}

void PhlyNestProcessor::moveSlot (int band, int fromIndex, int toIndex)
{
    auto bandNode = getBand (band);
    const int count = bandNode.getNumChildren();

    if (fromIndex < 0 || fromIndex >= count
        || toIndex < 0 || toIndex >= count
        || fromIndex == toIndex)
        return;

    beginUndoStep();
    bandNode.moveChild (fromIndex, toIndex, &undoManager);
    rebuildFromTree();
}

bool PhlyNestProcessor::moveSlotToBand (int uid, int targetBand)
{
    const auto address = findSlot (uid);
    auto target = getBand (targetBand);

    if (! address.isValid() || ! target.isValid() || address.band == targetBand)
        return false;

    auto source = getBand (address.band);
    const auto slot = source.getChild (address.slot);

    beginUndoStep();
    source.removeChild (slot, &undoManager);
    target.appendChild (slot, &undoManager);

    rebuildFromTree();
    return true;
}

void PhlyNestProcessor::setSlotBypassed (int band, int slot, bool shouldBypass)
{
    auto node = getSlot (band, slot);

    if (! node.isValid())
        return;

    beginUndoStep();
    node.setProperty ("bypass", shouldBypass, &undoManager);
    rebuildFromTree();
}

void PhlyNestProcessor::setSlotParamValue (int band, int slot, int paramIndex, float value)
{
    auto node = getSlot (band, slot);

    if (! node.isValid())
        return;

    const auto* type = phly::core::findModuleType (node["type"].toString());

    if (type == nullptr || paramIndex < 0 || paramIndex >= (int) type->params.size())
        return;

    const auto& param = type->params[(size_t) paramIndex];
    beginContinuousUndoStep (node["uid"].toString() + ":" + param.id);
    node.setProperty (param.id, (double) value, &undoManager);

    // Yapı değişmedi: canlı örneklere ve bekleyen tarife tek noktadan yaz.
    engine.setSlotParam ((int) node["uid"], paramIndex, value);
}

//==============================================================================
// Geri al / yinele
//==============================================================================
namespace
{
    // Aynı hedefe bu süreden uzun aralıkla gelen yazım yeni adım başlatır
    // (ör. knob'u bırakıp tekrar tutmak = iki ayrı adım).
    constexpr juce::uint32 continuousPauseMs = 600;
}

void PhlyNestProcessor::beginUndoStep()
{
    if (editGestureDepth > 0)
        return; // jest içinde: tek adım

    undoManager.beginNewTransaction();
    lastContinuousTarget.clear();
}

void PhlyNestProcessor::beginContinuousUndoStep (const juce::String& target)
{
    if (editGestureDepth > 0)
        return; // jest içinde: tek adım

    const auto now = juce::Time::getMillisecondCounter();

    if (target != lastContinuousTarget || now - lastContinuousTime > continuousPauseMs)
        undoManager.beginNewTransaction();

    lastContinuousTarget = target;
    lastContinuousTime = now;
}

void PhlyNestProcessor::beginEditGesture()
{
    if (editGestureDepth++ == 0)
    {
        undoManager.beginNewTransaction();
        lastContinuousTarget.clear();
    }
}

void PhlyNestProcessor::endEditGesture()
{
    editGestureDepth = juce::jmax (0, editGestureDepth - 1);

    if (editGestureDepth == 0)
        lastContinuousTarget.clear(); // sonraki düzenleme yeni adım
}

bool PhlyNestProcessor::canUndo() const { return undoManager.canUndo(); }
bool PhlyNestProcessor::canRedo() const { return undoManager.canRedo(); }

bool PhlyNestProcessor::undo()
{
    if (! undoManager.undo())
        return false;

    afterHistoryChange();
    return true;
}

bool PhlyNestProcessor::redo()
{
    if (! undoManager.redo())
        return false;

    afterHistoryChange();
    return true;
}

void PhlyNestProcessor::afterHistoryChange()
{
    // Geri alınan adım parametre ya da crossover olabilir: canlı yollar
    // yerine tüm yapı tariften yeniden kurulur (yapı sürümü de artar →
    // editör kartları ve bant şeridini tazeler).
    lastContinuousTarget.clear();
    rebuildFromTree();
    applyMotionTree();
}

//==============================================================================
// PhlyMotion — arayüz yardımcıları
//==============================================================================
float PhlyNestProcessor::getModulationSourceValue (int sourceId) const
{
    return engine.getModulationEngine().getSourceValue (sourceId);
}

phly::core::ModulationRoute PhlyNestProcessor::findModulationRoute (int targetUid, int paramIndex,
                                                                    bool targetIsBandGain) const
{
    const auto state = getMotionState();

    for (int i = 0; i < state.numRoutes; ++i)
    {
        const auto& route = state.routes[(size_t) i];

        if (route.targetUid == targetUid && route.targetIsBandGain == targetIsBandGain
            && (targetIsBandGain || route.paramIndex == paramIndex))
            return route;
    }

    // "Route yok": ModulationRoute varsayılanı sourceId = 1 olduğu için
    // boş bir nesne DÖNDÜRÜLEMEZ; çağıranlar sourceId == 0 bekler.
    phly::core::ModulationRoute none;
    none.sourceId = 0;
    return none;
}

bool PhlyNestProcessor::addModulationRoute (int sourceId, int slotUid, int paramIndex, float depth)
{
    if (! phly::core::isValidModulationSource (sourceId))
        return false;

    // Hedef sürekli bir parametre olmalı: toggle/seçici modüle edilmez.
    const auto address = findSlot (slotUid);

    if (! address.isValid())
        return false;

    const auto* type = phly::core::findModuleType (getSlotTypeId (address.band, address.slot));

    if (type == nullptr || paramIndex < 0 || paramIndex >= (int) type->params.size()
        || type->params[(size_t) paramIndex].kind != phly::core::ParamKind::Knob)
        return false;

    auto state = getMotionState();

    // Aynı kaynak + hedef: derinliği güncelle (ikinci kez eklenmez).
    for (int i = 0; i < state.numRoutes; ++i)
    {
        auto& route = state.routes[(size_t) i];

        if (route.sourceId == sourceId && route.targetUid == slotUid
            && route.paramIndex == paramIndex && ! route.targetIsBandGain)
        {
            route.depth = juce::jlimit (-1.0f, 1.0f, depth);
            setMotionState (state);
            return true;
        }
    }

    if (state.numRoutes >= phly::core::maxModulationRoutes)
        return false;

    phly::core::ModulationRoute route;
    route.sourceId = sourceId;
    route.targetUid = slotUid;
    route.paramIndex = paramIndex;
    route.targetIsBandGain = false;
    route.depth = juce::jlimit (-1.0f, 1.0f, depth);

    state.routes[(size_t) state.numRoutes++] = route;
    setMotionState (state);
    return true;
}

bool PhlyNestProcessor::addBandGainRoute (int sourceId, int bandUid, float depth)
{
    if (! phly::core::isValidModulationSource (sourceId))
        return false;

    auto state = getMotionState();

    for (int i = 0; i < state.numRoutes; ++i)
    {
        auto& route = state.routes[(size_t) i];

        if (route.sourceId == sourceId && route.targetUid == bandUid && route.targetIsBandGain)
        {
            route.depth = juce::jlimit (-1.0f, 1.0f, depth);
            setMotionState (state);
            return true;
        }
    }

    if (state.numRoutes >= phly::core::maxModulationRoutes)
        return false;

    phly::core::ModulationRoute route;
    route.sourceId = sourceId;
    route.targetUid = bandUid;
    route.paramIndex = -1;
    route.targetIsBandGain = true;
    route.depth = juce::jlimit (-1.0f, 1.0f, depth);

    state.routes[(size_t) state.numRoutes++] = route;
    setMotionState (state);
    return true;
}

bool PhlyNestProcessor::removeModulationRoutes (int targetUid, int paramIndex, bool targetIsBandGain, int sourceId)
{
    auto state = getMotionState();
    int write = 0;
    bool removed = false;

    for (int read = 0; read < state.numRoutes; ++read)
    {
        const auto& route = state.routes[(size_t) read];
        const bool matches = route.targetUid == targetUid
                             && route.targetIsBandGain == targetIsBandGain
                             && (targetIsBandGain || route.paramIndex == paramIndex)
                             && (sourceId == 0 || route.sourceId == sourceId);

        if (matches)
        {
            removed = true;
            continue;
        }

        state.routes[(size_t) write++] = route;
    }

    if (! removed)
        return false;

    for (int i = write; i < state.numRoutes; ++i)
        state.routes[(size_t) i] = {};

    state.numRoutes = write;
    setMotionState (state);
    return true;
}

void PhlyNestProcessor::clearModulationRoutes()
{
    auto state = getMotionState();

    if (state.numRoutes == 0)
        return;

    state.routes = {};
    state.numRoutes = 0;
    setMotionState (state);
}

//==============================================================================
// Presetler
//==============================================================================
phly::core::PresetManager::Callbacks PhlyNestProcessor::presetCallbacks()
{
    phly::core::PresetManager::Callbacks callbacks;

    callbacks.capture = [this]
    {
        juce::ValueTree state ("NEST");
        state.setProperty ("version", 1, nullptr);

        auto rack = rackTree.createCopy();
        rack.removeProperty ("selected", nullptr); // görünüm durumu: "değişti" sayılmaz
        state.appendChild (rack, nullptr);
        state.appendChild (motionTree.createCopy(), nullptr);

        juce::ValueTree macros ("MACROS");

        for (int i = 0; i < phly::core::numMacros; ++i)
            if (macroParams[(size_t) i] != nullptr)
                macros.setProperty ("macro" + juce::String (i + 1),
                                    (double) macroParams[(size_t) i]->load(), nullptr);

        state.appendChild (macros, nullptr);
        return state;
    };

    callbacks.restore = [this] (const juce::ValueTree& state)
    {
        if (state.hasType ("NEST"))
            loadNestPreset (state);
        else
            loadRackPreset (state);
    };
    callbacks.getName = [this] { return parameters.state["presetName"].toString(); };
    callbacks.setName = [this] (const juce::String& name) { parameters.state.setProperty ("presetName", name, nullptr); };

    return callbacks;
}

phly::core::PresetManager& PhlyNestProcessor::getPresetManager()
{
    if (presetManager == nullptr)
        presetManager = std::make_unique<phly::core::PresetManager> ("PhlyNest", presetCallbacks(),
                                                                     createNestFactoryPresets());

    return *presetManager;
}

void PhlyNestProcessor::loadRackPreset (const juce::ValueTree& rack)
{
    if (! rack.hasType ("RACK"))
        return;

    // Tüm rack tek adımda değişir (geri alınabilir); ardından doğrulama
    // (bant sınırı, crossover sıralaması) ve motorun yeniden kurulumu.
    beginUndoStep();
    rackTree.copyPropertiesAndChildrenFrom (rack, &undoManager);
    rackTree.setProperty ("selected", 0, nullptr);

    migrateAndValidateTree();
    rebuildFromTree();
    resetMotionTree(); // eski presetlerde MOTION yok: temiz başlangıç

    for (int i = 0; i < phly::core::numMacros; ++i)
        if (auto* parameter = parameters.getParameter ("macro" + juce::String (i + 1)))
            parameter->setValueNotifyingHost (0.0f);
}

void PhlyNestProcessor::loadNestPreset (const juce::ValueTree& state)
{
    const auto rack = state.getChildWithName ("RACK");

    if (! rack.isValid())
        return;

    beginUndoStep();

    rackTree.copyPropertiesAndChildrenFrom (rack, &undoManager);
    rackTree.setProperty ("selected", 0, nullptr);

    const auto motion = state.getChildWithName ("MOTION");
    const auto defaultMotion = phlynest::motion::makeDefaultTree();
    motionTree.copyPropertiesAndChildrenFrom (motion.isValid() ? motion : defaultMotion, &undoManager);

    const auto macros = state.getChildWithName ("MACROS");

    for (int i = 0; i < phly::core::numMacros; ++i)
    {
        auto* parameter = parameters.getParameter ("macro" + juce::String (i + 1));

        if (parameter == nullptr)
            continue;

        const auto id = "macro" + juce::String (i + 1);
        const auto value = (float) (double) macros.getProperty (id, 0.0);
        parameter->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, value * 0.01f));
    }

    migrateAndValidateTree();
    rebuildFromTree();
    applyMotionTree();
}

//==============================================================================
void PhlyNestProcessor::rebuildFromTree()
{
    // Yapı değişti: editörün "kartları tazele" sinyali de bu sayaçtır.
    ++structureVersion;

    engine.setBands (bandsFromTree (rackTree));
}

std::vector<phly::core::BandRecipe> PhlyNestProcessor::bandsFromTree (const juce::ValueTree& tree)
{
    std::vector<phly::core::BandRecipe> bands;
    bands.reserve ((size_t) tree.getNumChildren());

    for (const auto& bandNode : tree)
    {
        phly::core::BandRecipe band;
        band.uid = (int) bandNode["uid"];
        band.splitHz = (float) (double) bandNode.getProperty ("split", (double) unusedSplitHz);
        band.solo = (bool) bandNode["solo"];
        band.mute = (bool) bandNode["mute"];
        band.gainDb = (float) (double) bandNode.getProperty ("gain", 0.0);
        band.slots.reserve ((size_t) bandNode.getNumChildren());

        for (const auto& slot : bandNode)
        {
            const auto typeId = slot["type"].toString();
            const auto* type = phly::core::findModuleType (typeId);

            if (type == nullptr)
                continue; // bilinmeyen tür: yok sayılır (ileri sürüm toleransı)

            phly::core::SlotRecipe recipe;
            recipe.uid = (int) slot["uid"];
            recipe.typeId = typeId;
            recipe.bypassed = (bool) slot["bypass"];
            recipe.paramValues.reserve (type->params.size());

            for (const auto& param : type->params)
                recipe.paramValues.push_back (
                    (float) (double) slot.getProperty (param.id, param.defaultValue));

            band.slots.push_back (std::move (recipe));
        }

        bands.push_back (std::move (band));
    }

    return bands;
}

int PhlyNestProcessor::highestSlotUid() const
{
    int maxUid = 0;

    for (const auto& band : rackTree)
        for (const auto& slot : band)
            maxUid = juce::jmax (maxUid, (int) slot["uid"]);

    return maxUid;
}

int PhlyNestProcessor::highestBandUid() const
{
    int maxUid = 0;

    for (const auto& band : rackTree)
        if (band.hasType ("BAND"))
            maxUid = juce::jmax (maxUid, (int) band["uid"]);

    return maxUid;
}

//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyNestProcessor();
}
