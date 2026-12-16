#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyMeterProcessor::PhlyMeterProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& params = phly::core::MeterModule::getStaticType().params;

    for (size_t i = 0; i < paramValues.size(); ++i)
        paramValues[i] = parameters.getRawParameterValue (params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyMeterProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::createParameterLayout (phly::core::MeterModule::getStaticType());
}

void PhlyMeterProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün
    // içindeki rampalardan geçer (tık yok).
    for (size_t i = 0; i < paramValues.size(); ++i)
        meterModule.setParam ((int) i, paramValues[i]->load());
}

void PhlyMeterProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    meterModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyMeterProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyMeterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyMeterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    meterModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyMeterProcessor::createEditor()
{
    return new PhlyMeterEditor (*this);
}

void PhlyMeterProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyMeterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyMeterProcessor::getPresetManager()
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
            factory ("Streaming -14", { { "target", -14.0f } }),
            factory ("Podcast -16", { { "target", -16.0f } }),
            factory ("Broadcast -23", { { "target", -23.0f } }),
            factory ("Club -9", { { "target", -9.0f } }),
            factory ("Cinema -27", { { "target", -27.0f } }),
        };

        presetManager = std::make_unique<Presets> ("PhlyMeter", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}


//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyMeterProcessor();
}
