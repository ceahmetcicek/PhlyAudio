#include "PluginProcessor.h"

#include <cmath>
#include <limits>

#include "PhlyModule.h"
#include "PhlySynthPresets.h"
#include "PluginEditor.h"
#include "RandomExclusions.h"

namespace
{
// Durum XML'inde rastgelelikten çıkarma listesi (APVTS ağacının dışında).
constexpr const char* randomNodeTag    = "RANDOM";
constexpr const char* randomExcludedKey = "excluded";
constexpr const char* randomScopeSoundKey = "scopeSound";
constexpr const char* randomScopeSeqKey   = "scopeSequencer";
constexpr const char* randomScopeFxKey    = "scopeFx";
constexpr const char* randomVaryAmountKey  = "varyAmount";
}

//==============================================================================
PhlySynthProcessor::PhlySynthProcessor()
    : AudioProcessor (BusesProperties()
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& type = phly::core::SynthEngine::getParamType();

    for (size_t i = 0; i < type.params.size(); ++i)
        rawParams[i] = parameters.getRawParameterValue (type.params[i].id);

    // FX otomasyon aynaları: kimlikler sabit, hedefler zincirle güncellenir.
    for (int slot = 0; slot < fxAutoSlotCount; ++slot)
    {
        for (int param = 0; param < fxAutoParamCount; ++param)
        {
            const auto index = (size_t) (slot * fxAutoParamCount + param);
            const auto id = phly::synth::FxAutomationParameter::parameterId (slot, param);

            fxAutoParams[index] = dynamic_cast<phly::synth::FxAutomationParameter*> (
                parameters.getParameter (id));
            rawFxAuto[index] = parameters.getRawParameterValue (id);
        }
    }

    lastAppliedFxAuto.fill (std::numeric_limits<float>::quiet_NaN());
    lastTreeFxAuto.fill (0.0f);

    // Arayüz kapalıyken de otomasyon ağaca yazılsın diye işlemcide döner.
    startTimerHz (20);
}

PhlySynthProcessor::~PhlySynthProcessor()
{
    stopTimer();
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlySynthProcessor::createParameterLayout()
{
    auto layout = phly::core::SynthEngine::createParameterLayout();

    // FX otomasyonu: 6 yuva x 8 parametre. Yalnızca işlemci düzenine eklenir;
    // çekirdek synth parametre listesi (v0.1/v0.2 presetleri) değişmez.
    for (int slot = 0; slot < fxAutoSlotCount; ++slot)
        for (int param = 0; param < fxAutoParamCount; ++param)
            layout.add (std::make_unique<phly::synth::FxAutomationParameter> (slot, param));

    return layout;
}

//==============================================================================
void PhlySynthProcessor::syncParamsToEngine()
{
    for (int i = 0; i < phly::core::SynthEngine::numParams; ++i)
        if (rawParams[static_cast<size_t> (i)] != nullptr)
            synthEngine.setParam (i, rawParams[static_cast<size_t> (i)]->load (std::memory_order_relaxed));
}

void PhlySynthProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToEngine();
    synthEngine.prepare (sampleRate, samplesPerBlockExpected);

    // FX zinciri: en fazla 2 kanal (enstrüman çıkışı mono ya da stereo).
    preparedSampleRate.store (sampleRate);
    fxEngine.prepare (sampleRate, samplesPerBlockExpected, 2);
    rebuildFxEngine();

    keyboardState.reset();
}

void PhlySynthProcessor::releaseResources()
{
    synthEngine.reset();
    preparedSampleRate.store (0.0);
}

bool PhlySynthProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Enstrüman: ses girişi yok; çıkış mono veya stereo olabilir.
    if (! layouts.getMainInputChannelSet().isDisabled())
        return false;

    const auto& mainOut = layouts.getMainOutputChannelSet();
    return mainOut == juce::AudioChannelSet::mono()
        || mainOut == juce::AudioChannelSet::stereo();
}

void PhlySynthProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const auto numSamples = buffer.getNumSamples();

    if (numSamples <= 0)
        return;

    // Ekran klavyesi notalarını MIDI akışına ekle; DAW'dan gelen notaları da
    // klavyede işaretle (injectIndirectEvents = true).
    keyboardState.processNextMidiBuffer (midiMessages, 0, numSamples, true);

    // Host transport'u: arp senkronu (tempo + ızgara konumu).
    double bpm = 120.0;
    double ppq = 0.0;
    bool playing = false;

    if (auto* transport = getPlayHead())
    {
        if (const auto position = transport->getPosition())
        {
            bpm = position->getBpm().orFallback (120.0);
            ppq = position->getPpqPosition().orFallback (0.0);
            playing = position->getIsPlaying();
        }
    }

    synthEngine.setTransport (bpm, ppq, playing);

    syncParamsToEngine();
    applyFxAutomationToEngine();
    synthEngine.render (buffer, midiMessages, numSamples);

    // FX zinciri synth çıkışına uygulanır (seri pedalboard). Zincir boşsa
    // motor sinyale dokunmaz.
    fxEngine.process (buffer);
}

juce::AudioProcessorEditor* PhlySynthProcessor::createEditor()
{
    return new PhlySynthEditor (*this);
}

void PhlySynthProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // Host otomasyonu ağaca 20 Hz'de yazılır; kayıt anında en güncel değeri
    // yakalamak için bir kez elle eşitle (yalnızca mesaj iş parçacığında).
    if (juce::MessageManager::existsAndIsCurrentThread())
        flushFxAutomationToTree();

    if (auto xml = parameters.copyState().createXml())
    {
        // Rastgelelikten çıkarma listesi parametre ağacında tutulmaz: preset
        // "değişti" karşılaştırması onu görmez, proje kaydı yine taşır.
        juce::XmlElement random (randomNodeTag);
        random.setAttribute (randomExcludedKey,
                             phly::core::RandomExclusions::encode (randomExcluded));
        random.setAttribute (randomScopeSoundKey, randomScope.sound ? 1 : 0);
        random.setAttribute (randomScopeSeqKey, randomScope.sequencer ? 1 : 0);
        random.setAttribute (randomScopeFxKey, randomScope.fx ? 1 : 0);
        random.setAttribute (randomVaryAmountKey, (double) varyAmount);
        xml->addChildElement (std::make_unique<juce::XmlElement> (random).release());

        copyXmlToBinary (*xml, destData);
    }
}

void PhlySynthProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (parameters.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);

            if (auto* random = xml->getChildByName (randomNodeTag))
            {
                randomExcluded = phly::core::RandomExclusions::parse (
                    random->getStringAttribute (randomExcludedKey));

                // Eski projede kapsam yoktur: varsayılan (yalnızca ses).
                randomScope.sound     = random->getIntAttribute (randomScopeSoundKey, 1) != 0;
                randomScope.sequencer = random->getIntAttribute (randomScopeSeqKey, 0) != 0;
                randomScope.fx        = random->getIntAttribute (randomScopeFxKey, 0) != 0;
                varyAmount = juce::jlimit (0.05f, 1.0f,
                                           (float) random->getDoubleAttribute (randomVaryAmountKey, 0.5));
            }
            else
            {
                randomExcluded.clear(); // eski proje: dışlama yok
                randomScope = {};
                varyAmount = 0.5f;
            }

            // Ağaca karışmasın: APVTS durumu preset karşılaştırmasına girer.
            if (const auto node = tree.getChildWithName (randomNodeTag); node.isValid())
                tree.removeChild (node, nullptr);

            parameters.replaceState (tree);
            refreshAfterStateChange();
        }
    }
}

//==============================================================================
bool PhlySynthProcessor::isRandomExcluded (const juce::String& paramId) const
{
    return paramId.isNotEmpty() && randomExcluded.count (paramId) > 0;
}

void PhlySynthProcessor::setRandomExcluded (const juce::String& paramId, bool excluded)
{
    if (paramId.isEmpty())
        return;

    if (excluded)
        randomExcluded.insert (paramId);
    else
        randomExcluded.erase (paramId);
}

//==============================================================================
void PhlySynthProcessor::setRandomScope (phly::core::SynthRandomizer::Scope scope)
{
    randomScope = scope;
}

void PhlySynthProcessor::setVaryAmount (float amount)
{
    varyAmount = juce::jlimit (0.05f, 1.0f, amount);
}

void PhlySynthProcessor::randomizeFxParams (juce::Random& random)
{
    auto node = fxNode();

    if (! node.isValid())
        return;

    for (int slot = 0; slot < node.getNumChildren(); ++slot)
    {
        auto slotNode = node.getChild (slot);
        const auto* type = phly::core::findModuleType (slotNode["type"].toString());

        if (type == nullptr)
            continue;

        for (size_t index = 0; index < type->params.size(); ++index)
        {
            const auto& descriptor = type->params[index];
            const auto low = descriptor.range.start;
            const auto high = descriptor.range.end;

            float value = 0.0f;

            if (descriptor.kind == phly::core::ParamKind::Selector
                || descriptor.kind == phly::core::ParamKind::Toggle)
            {
                const auto choices = juce::jmax (2, descriptor.choices.size());
                value = descriptor.kind == phly::core::ParamKind::Toggle
                            ? (random.nextFloat() < 0.5f ? 1.0f : 0.0f)
                            : (float) random.nextInt (choices);
            }
            else if (descriptor.id.containsIgnoreCase ("mix"))
            {
                // Tam wet bir zincir patch'i kullanılamaz kılar: kuru sinyal
                // her zaman duyulsun.
                value = juce::jlimit (low, high, low + (high - low) * (0.1f + 0.4f * random.nextFloat()));
            }
            else if (descriptor.id.containsIgnoreCase ("feedback"))
            {
                value = juce::jlimit (low, high, low + (high - low) * (0.1f + 0.5f * random.nextFloat()));
            }
            else
            {
                // Uçlardan kaçın: aralığın %10-%90'ı.
                value = low + (high - low) * (0.1f + 0.8f * random.nextFloat());
            }

            slotNode.setProperty (descriptor.id, (double) value, nullptr);
        }
    }

    rebuildFxEngine();
}

//==============================================================================
// FX zinciri - durum agaci ("FX" dugumu) + ortak rack motoru.
//==============================================================================
juce::ValueTree PhlySynthProcessor::fxNode()
{
    return parameters.state.getOrCreateChildWithName ("FX", nullptr);
}

juce::ValueTree PhlySynthProcessor::fxNode() const
{
    return parameters.state.getChildWithName ("FX");
}

juce::ValueTree PhlySynthProcessor::fxSlot (int slot) const
{
    const auto node = fxNode();

    if (! node.isValid() || slot < 0 || slot >= node.getNumChildren())
        return {};

    return node.getChild (slot);
}

int PhlySynthProcessor::getNumFxSlots() const
{
    const auto node = fxNode();
    return node.isValid() ? node.getNumChildren() : 0;
}

int PhlySynthProcessor::getFxSlotUid (int slot) const
{
    const auto node = fxSlot (slot);
    return node.isValid() ? (int) node["uid"] : 0;
}

int PhlySynthProcessor::highestFxSlotUid() const
{
    int maxUid = 0;
    const auto node = fxNode();

    if (node.isValid())
        for (const auto& slot : node)
            maxUid = juce::jmax (maxUid, (int) slot["uid"]);

    return maxUid;
}

void PhlySynthProcessor::rebuildFxEngine()
{
    // Yapı değişti: editörün "kartları tazele" sinyali de bu sayaçtır.
    ++fxStructureVersion;

    std::vector<phly::core::SlotRecipe> recipes;
    const auto node = fxNode();

    if (node.isValid())
    {
        recipes.reserve ((size_t) node.getNumChildren());

        for (const auto& slot : node)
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

            recipes.push_back (std::move (recipe));
        }
    }

    fxEngine.setRecipes (std::move (recipes));
    syncFxAutomationTargets();
}

void PhlySynthProcessor::refreshAfterStateChange()
{
    rebuildFxEngine();
}

bool PhlySynthProcessor::addFxModule (const juce::String& typeId)
{
    return insertFxModule (typeId, getNumFxSlots());
}

bool PhlySynthProcessor::insertFxModule (const juce::String& typeId, int insertIndex)
{
    const auto* type = phly::core::findModuleType (typeId);

    if (type == nullptr)
        return false;

    juce::ValueTree slot ("SLOT");
    slot.setProperty ("uid", highestFxSlotUid() + 1, nullptr);
    slot.setProperty ("type", typeId, nullptr);
    slot.setProperty ("bypass", false, nullptr);

    // Slot nitelikleri: "uid" / "type" / "bypass" (PhlyNest ile aynı şema).
    for (const auto& param : type->params)
        slot.setProperty (param.id, (double) param.defaultValue, nullptr);

    auto node = fxNode();
    node.addChild (slot, juce::jlimit (0, node.getNumChildren(), insertIndex), nullptr);
    rebuildFxEngine();
    return true;
}

void PhlySynthProcessor::moveFxSlot (int fromIndex, int toIndex)
{
    auto node = fxNode();
    const int count = node.getNumChildren();

    if (fromIndex < 0 || fromIndex >= count
        || toIndex < 0 || toIndex >= count
        || fromIndex == toIndex)
        return;

    node.moveChild (fromIndex, toIndex, nullptr);
    rebuildFxEngine();
}

//==============================================================================
// phly::ui::FxRackHost - kartlarin konustugu yuz (band daima 0).
//==============================================================================
juce::String PhlySynthProcessor::getSlotTypeId (int, int slot) const
{
    const auto node = fxSlot (slot);
    return node.isValid() ? node["type"].toString() : juce::String();
}

phly::ui::FxSlotAddress PhlySynthProcessor::findSlot (int uid) const
{
    const auto node = fxNode();

    if (node.isValid())
        for (int i = 0; i < node.getNumChildren(); ++i)
            if ((int) node.getChild (i)["uid"] == uid)
                return { 0, i };

    return {};
}

bool PhlySynthProcessor::isSlotBypassed (int, int slot) const
{
    const auto node = fxSlot (slot);
    return node.isValid() && (bool) node["bypass"];
}

float PhlySynthProcessor::getSlotParamValue (int, int slot, int paramIndex) const
{
    const auto node = fxSlot (slot);

    if (! node.isValid())
        return 0.0f;

    const auto* type = phly::core::findModuleType (node["type"].toString());

    if (type == nullptr || paramIndex < 0 || paramIndex >= (int) type->params.size())
        return 0.0f;

    const auto& param = type->params[(size_t) paramIndex];
    return (float) (double) node.getProperty (param.id, param.defaultValue);
}

void PhlySynthProcessor::setSlotParamValue (int, int slot, int paramIndex, float value)
{
    auto node = fxSlot (slot);

    if (! node.isValid())
        return;

    const auto* type = phly::core::findModuleType (node["type"].toString());

    if (type == nullptr || paramIndex < 0 || paramIndex >= (int) type->params.size())
        return;

    const auto& param = type->params[(size_t) paramIndex];
    const auto clamped = juce::jlimit (param.range.start, param.range.end, value);

    node.setProperty (param.id, (double) clamped, nullptr);

    // Canlı yazım: yapı değişmez, motor 20 ms yumuşatmayla uygular.
    fxEngine.setSlotParam ((int) node["uid"], paramIndex, clamped);

    // DAW aynası: host değeri görsün (gesture zaten açıksa tek adım sürer).
    if (auto* target = automationParam (slot, paramIndex))
    {
        const auto index = (size_t) (slot * fxAutoParamCount + paramIndex);
        const auto normalised = param.range.convertTo0to1 (clamped);

        target->setTarget ((int) node["uid"], &param);

        if (rawFxAuto[index] == nullptr
            || rawFxAuto[index]->load (std::memory_order_relaxed) != normalised)
            target->setRealValue (clamped);

        lastTreeFxAuto[index] = normalised;
    }
}

void PhlySynthProcessor::setSlotBypassed (int, int slot, bool shouldBypass)
{
    auto node = fxSlot (slot);

    if (! node.isValid() || (bool) node["bypass"] == shouldBypass)
        return;

    node.setProperty ("bypass", shouldBypass, nullptr);
    rebuildFxEngine(); // yapısal: motor 20 ms çapraz geçişle uygular
}

void PhlySynthProcessor::removeSlot (int, int slot)
{
    auto node = fxNode();

    if (slot < 0 || slot >= node.getNumChildren())
        return;

    node.removeChild (slot, nullptr);
    rebuildFxEngine();
}

//==============================================================================
// FX otomasyonu - sabit host parametreleri (6 yuva x 8 parametre).
//==============================================================================
phly::synth::FxAutomationParameter* PhlySynthProcessor::automationParam (int slot,
                                                                        int paramIndex) const noexcept
{
    if (slot < 0 || slot >= fxAutoSlotCount
        || paramIndex < 0 || paramIndex >= fxAutoParamCount)
        return nullptr;

    return fxAutoParams[(size_t) (slot * fxAutoParamCount + paramIndex)];
}

void PhlySynthProcessor::syncFxAutomationTargets()
{
    juce::String signature;

    for (int slot = 0; slot < fxAutoSlotCount; ++slot)
    {
        const auto node = fxSlot (slot);
        const auto* type = node.isValid()
                               ? phly::core::findModuleType (node["type"].toString())
                               : nullptr;
        const auto uid = node.isValid() ? (int) node["uid"] : 0;

        signature << uid << ':' << (type != nullptr ? type->typeId : juce::String ("-"));

        for (int param = 0; param < fxAutoParamCount; ++param)
        {
            auto* target = automationParam (slot, param);

            if (target == nullptr)
                continue;

            const bool hasTarget = type != nullptr && param < (int) type->params.size();

            if (! hasTarget)
            {
                target->clearTarget();

                const auto index = (size_t) (slot * fxAutoParamCount + param);

                if (rawFxAuto[index] != nullptr
                    && rawFxAuto[index]->load (std::memory_order_relaxed) != 0.0f)
                    target->setValueNotifyingHost (0.0f);

                continue;
            }

            const auto& descriptor = type->params[(size_t) param];
            target->setTarget (uid, &descriptor);

            const auto real = (float) (double) node.getProperty (descriptor.id,
                                                                 descriptor.defaultValue);
            const auto normalised = descriptor.range.convertTo0to1 (
                juce::jlimit (descriptor.range.start, descriptor.range.end, real));
            const auto index = (size_t) (slot * fxAutoParamCount + param);

            // Yalnızca gerçekten değişen değeri host'a bildir (gürültü yok).
            if (rawFxAuto[index] == nullptr
                || rawFxAuto[index]->load (std::memory_order_relaxed) != normalised)
                target->setRealValue (real);
        }
    }

    // Zincir değişti: ses iş parçacığı bir sonraki blokta tüm değerleri
    // yeniden uygulasın (yeni modül örnekleri doğru değerle başlasın).
    fxAutoReapply.store (true, std::memory_order_release);

    if (signature != fxAutomationSignature)
    {
        fxAutomationSignature = signature;
        fxHostDisplayDirty.store (true, std::memory_order_release);
    }
}

void PhlySynthProcessor::flushFxAutomationToTree()
{
    for (int slot = 0; slot < fxAutoSlotCount; ++slot)
    {
        auto node = fxSlot (slot);

        if (! node.isValid())
            continue;

        const auto* type = phly::core::findModuleType (node["type"].toString());

        if (type == nullptr)
            continue;

        const auto uid = (int) node["uid"];
        const auto count = juce::jmin ((int) type->params.size(), fxAutoParamCount);

        for (int param = 0; param < count; ++param)
        {
            const auto index = (size_t) (slot * fxAutoParamCount + param);
            auto* target = fxAutoParams[index];

            if (target == nullptr || rawFxAuto[index] == nullptr
                || target->getTargetUid() != uid)
                continue;

            const auto normalised = rawFxAuto[index]->load (std::memory_order_relaxed);

            if (normalised == lastTreeFxAuto[index])
                continue;

            lastTreeFxAuto[index] = normalised;

            const auto& descriptor = type->params[(size_t) param];
            const auto real = descriptor.range.convertFrom0to1 (
                juce::jlimit (0.0f, 1.0f, normalised));
            const auto current = (float) (double) node.getProperty (descriptor.id,
                                                                    descriptor.defaultValue);

            if (std::abs (current - real) > 1.0e-6f)
                node.setProperty (descriptor.id, (double) real, nullptr);
        }
    }
}

void PhlySynthProcessor::applyFxAutomationToEngine()
{
    if (fxAutoReapply.exchange (false, std::memory_order_acq_rel))
        lastAppliedFxAuto.fill (std::numeric_limits<float>::quiet_NaN());

    for (size_t i = 0; i < lastAppliedFxAuto.size(); ++i)
    {
        auto* raw = rawFxAuto[i];
        auto* target = fxAutoParams[i];

        if (raw == nullptr || target == nullptr)
            continue;

        const auto normalised = raw->load (std::memory_order_relaxed);

        if (normalised == lastAppliedFxAuto[i])
            continue;

        lastAppliedFxAuto[i] = normalised;

        const auto* descriptor = target->getTargetDescriptor();
        const auto uid = target->getTargetUid();

        if (descriptor == nullptr || uid == 0)
            continue;

        const auto real = descriptor->range.convertFrom0to1 (
            juce::jlimit (0.0f, 1.0f, normalised));
        fxEngine.setSlotParamLive (uid, target->getParamIndex(), real);
    }
}

void PhlySynthProcessor::timerCallback()
{
    flushFxAutomationToTree();

    // Parametre adları/birimleri değiştiyse host'a haber ver (mesaj iş
    // parçacığı: zincir kurulumu hangi iş parçacığında olursa olsun güvenli).
    if (fxHostDisplayDirty.exchange (false, std::memory_order_acq_rel))
        updateHostDisplay (juce::AudioProcessorListener::ChangeDetails()
                               .withParameterInfoChanged (true)
                               .withNonParameterStateChanged (true));
}

void PhlySynthProcessor::beginSlotParamGesture (int, int slot, int paramIndex)
{
    if (auto* target = automationParam (slot, paramIndex))
        target->beginChangeGesture();
}

void PhlySynthProcessor::endSlotParamGesture (int, int slot, int paramIndex)
{
    if (auto* target = automationParam (slot, paramIndex))
        target->endChangeGesture();
}

//==============================================================================
phly::core::PresetManager& PhlySynthProcessor::getPresetManager()
{
    if (presetManager == nullptr)
    {
        using Presets = phly::core::PresetManager;

        // Presetler APVTS ağacının tamamını taşır (FX düğümü dahil); geri
        // yükledikten sonra motoru ağaçla eşitlemek gerekir.
        auto callbacks = Presets::apvtsCallbacks (parameters);
        auto baseRestore = callbacks.restore;

        callbacks.restore = [this, baseRestore] (const juce::ValueTree& state)
        {
            if (baseRestore)
                baseRestore (state);

            refreshAfterStateChange();
        };

        presetManager = std::make_unique<Presets> ("PhlySynth", std::move (callbacks),
                                                   createSynthFactoryPresets (parameters));
    }

    return *presetManager;
}

//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlySynthProcessor();
}
