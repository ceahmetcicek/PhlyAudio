#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyWidthProcessor::PhlyWidthProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    widthParam = parameters.getRawParameterValue ("width");
    monoParam  = parameters.getRawParameterValue ("mono");
    swapParam  = parameters.getRawParameterValue ("swap");
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyWidthProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, metin biçimleri ve varsayılanlar
    // phly_core'daki tek doğruluk kaynağında yaşar (Aşama 7a).
    return phly::core::createParameterLayout (phly::core::WidthModule::getStaticType());
}

void PhlyWidthProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün içindeki
    // 20 ms yumuşatıcıdan geçer (tık yok).
    widthModule.setParam (phly::core::WidthModule::width, widthParam->load());
    widthModule.setParam (phly::core::WidthModule::mono, monoParam->load() > 0.5f ? 1.0f : 0.0f);
    widthModule.setParam (phly::core::WidthModule::swap, swapParam->load() > 0.5f ? 1.0f : 0.0f);
}

void PhlyWidthProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    widthModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyWidthProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyWidthProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyWidthProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    widthModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyWidthProcessor::createEditor()
{
    return new PhlyWidthEditor (*this);
}

void PhlyWidthProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyWidthProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyWidthProcessor::getPresetManager()
{
    if (presetManager == nullptr)
    {
        using Presets = phly::core::PresetManager;

        // Fabrika preseti: tüm parametreler varsayılan + verilen değerler.
        auto factory = [this] (const juce::String& name, std::map<juce::String, float> values)
        {
            return Presets::Factory { name, [this, values] { return Presets::buildApvtsState (parameters, values); } };
        };

        std::vector<Presets::Factory> factories {
            factory ("Init", {}),

            // Mono / daraltma.
            factory ("Mono Check", { { "mono", 1.0f } }),
            factory ("Mono 0%", { { "width", 0.0f } }),
            factory ("Width 25%", { { "width", 25.0f } }),
            factory ("Width 40%", { { "width", 40.0f } }),
            factory ("Width 50%", { { "width", 50.0f } }),
            factory ("Narrow 60%", { { "width", 60.0f } }),
            factory ("Width 70%", { { "width", 70.0f } }),
            factory ("Narrow 75%", { { "width", 75.0f } }),
            factory ("Width 80%", { { "width", 80.0f } }),
            factory ("Width 90%", { { "width", 90.0f } }),

            // Genişletme.
            factory ("Width 110%", { { "width", 110.0f } }),
            factory ("Subtle Wide 115%", { { "width", 115.0f } }),
            factory ("Width 120%", { { "width", 120.0f } }),
            factory ("Width 125%", { { "width", 125.0f } }),
            factory ("Club Wide 130%", { { "width", 130.0f } }),
            factory ("Width 140%", { { "width", 140.0f } }),
            factory ("Wide 150%", { { "width", 150.0f } }),
            factory ("Width 175%", { { "width", 175.0f } }),
            factory ("Width 200%", { { "width", 200.0f } }),

            // Swap ve kombinasyonlar.
            factory ("Swap L/R", { { "swap", 1.0f } }),
            factory ("Narrow + Swap", { { "width", 60.0f }, { "swap", 1.0f } }),
            factory ("Wide + Swap", { { "width", 150.0f }, { "swap", 1.0f } }),
            factory ("Mono + Swap", { { "mono", 1.0f }, { "swap", 1.0f } }),
        };

        presetManager = std::make_unique<Presets> ("PhlyWidth", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}

//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyWidthProcessor();
}
