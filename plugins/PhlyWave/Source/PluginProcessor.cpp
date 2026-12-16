#include "PluginProcessor.h"

#include "PhlyWavePresets.h"
#include "PluginEditor.h"

//==============================================================================
PhlyWaveProcessor::PhlyWaveProcessor()
    : AudioProcessor (BusesProperties()
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& type = phly::core::WaveEngine::getParamType();

    for (size_t i = 0; i < type.params.size(); ++i)
        rawParams[i] = parameters.getRawParameterValue (type.params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyWaveProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::WaveEngine::createParameterLayout();
}

void PhlyWaveProcessor::syncParamsToEngine()
{
    for (int i = 0; i < phly::core::WaveEngine::numParams; ++i)
        if (rawParams[(size_t) i] != nullptr)
            waveEngine.setParam (i, rawParams[(size_t) i]->load (std::memory_order_relaxed));
}

void PhlyWaveProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToEngine();
    waveEngine.prepare (sampleRate, samplesPerBlockExpected);
    keyboardState.reset();
}

void PhlyWaveProcessor::releaseResources()
{
    waveEngine.reset();
}

bool PhlyWaveProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Enstrüman: ses girişi yok; çıkış mono veya stereo olabilir.
    if (! layouts.getMainInputChannelSet().isDisabled())
        return false;

    const auto& mainOut = layouts.getMainOutputChannelSet();
    return mainOut == juce::AudioChannelSet::mono()
        || mainOut == juce::AudioChannelSet::stereo();
}

void PhlyWaveProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const auto numSamples = buffer.getNumSamples();

    if (numSamples <= 0)
        return;

    // Ekran klavyesi notalarını MIDI akışına ekle; DAW'dan gelen notaları da
    // klavyede işaretle (injectIndirectEvents = true).
    keyboardState.processNextMidiBuffer (midiMessages, 0, numSamples, true);

    syncParamsToEngine();
    waveEngine.render (buffer, midiMessages, numSamples);
}

juce::AudioProcessorEditor* PhlyWaveProcessor::createEditor()
{
    return new PhlyWaveEditor (*this);
}

void PhlyWaveProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyWaveProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyWaveProcessor::getPresetManager()
{
    if (presetManager == nullptr)
        presetManager = std::make_unique<phly::core::PresetManager> (
            "PhlyWave",
            phly::core::PresetManager::apvtsCallbacks (parameters),
            createWaveFactoryPresets (parameters));

    return *presetManager;
}

//==============================================================================
// JUCE'nin VST3/Standalone kabuğunun çağırdığı fabrika fonksiyonu.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyWaveProcessor();
}
