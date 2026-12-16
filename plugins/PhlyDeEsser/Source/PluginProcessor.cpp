#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyDeEsserProcessor::PhlyDeEsserProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& params = phly::core::DeEsserModule::getStaticType().params;

    for (size_t i = 0; i < paramValues.size(); ++i)
        paramValues[i] = parameters.getRawParameterValue (params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyDeEsserProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::createParameterLayout (phly::core::DeEsserModule::getStaticType());
}

void PhlyDeEsserProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün
    // içindeki rampalardan geçer (tık yok).
    for (size_t i = 0; i < paramValues.size(); ++i)
        deEsserModule.setParam ((int) i, paramValues[i]->load());
}

void PhlyDeEsserProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    deEsserModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyDeEsserProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyDeEsserProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyDeEsserProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    deEsserModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyDeEsserProcessor::createEditor()
{
    return new PhlyDeEsserEditor (*this);
}

void PhlyDeEsserProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyDeEsserProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyDeEsserProcessor::getPresetManager()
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
            factory ("Vocal 6k", { { "frequency", 6000.0f }, { "threshold", -32.0f }, { "range", 8.0f } }),
            factory ("Vocal 8k", { { "frequency", 8000.0f }, { "threshold", -30.0f }, { "range", 7.0f } }),
            factory ("Harsh 5k", { { "frequency", 5000.0f }, { "threshold", -34.0f }, { "range", 10.0f } }),
            factory ("Air Protect", { { "frequency", 11000.0f }, { "threshold", -36.0f }, { "range", 6.0f } }),
            factory ("Sibilance Soft", { { "frequency", 7000.0f }, { "threshold", -28.0f }, { "range", 5.0f }, { "release", 120.0f } }),
            factory ("Sibilance Hard", { { "frequency", 7500.0f }, { "threshold", -34.0f }, { "range", 15.0f }, { "attack", 0.3f }, { "release", 60.0f } }),
            factory ("Female Vocal", { { "frequency", 8500.0f }, { "threshold", -30.0f }, { "range", 9.0f } }),
            factory ("Male Vocal", { { "frequency", 5500.0f }, { "threshold", -32.0f }, { "range", 9.0f } }),
            factory ("Cymbal Tame", { { "frequency", 9000.0f }, { "threshold", -26.0f }, { "range", 4.0f }, { "release", 200.0f } }),
            factory ("Hi-Hat Tame", { { "frequency", 10000.0f }, { "threshold", -28.0f }, { "range", 6.0f }, { "release", 150.0f } }),
            factory ("Acoustic Guitar", { { "frequency", 6500.0f }, { "threshold", -30.0f }, { "range", 7.0f } }),
            factory ("Podcast", { { "frequency", 7000.0f }, { "threshold", -36.0f }, { "range", 10.0f } }),
            factory ("Dialogue", { { "frequency", 6000.0f }, { "threshold", -38.0f }, { "range", 12.0f }, { "release", 100.0f } }),
            factory ("Remix Bright", { { "frequency", 12000.0f }, { "threshold", -30.0f }, { "range", 8.0f } }),
            factory ("Listen 6k", { { "frequency", 6000.0f }, { "listen", 1.0f } }),
            factory ("Aggressive", { { "frequency", 7000.0f }, { "threshold", -40.0f }, { "range", 24.0f }, { "attack", 0.2f }, { "release", 40.0f } }),
        };

        presetManager = std::make_unique<Presets> ("PhlyDeEsser", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}


//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyDeEsserProcessor();
}
