#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyTransientProcessor::PhlyTransientProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& params = phly::core::TransientModule::getStaticType().params;

    for (size_t i = 0; i < paramValues.size(); ++i)
        paramValues[i] = parameters.getRawParameterValue (params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyTransientProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::createParameterLayout (phly::core::TransientModule::getStaticType());
}

void PhlyTransientProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün
    // içindeki rampalardan geçer (tık yok).
    for (size_t i = 0; i < paramValues.size(); ++i)
        transientModule.setParam ((int) i, paramValues[i]->load());
}

void PhlyTransientProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    transientModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyTransientProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyTransientProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyTransientProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    transientModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyTransientProcessor::createEditor()
{
    return new PhlyTransientEditor (*this);
}

void PhlyTransientProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyTransientProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyTransientProcessor::getPresetManager()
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
            factory ("Drum Punch", { { "attack", 60.0f }, { "sustain", -20.0f }, { "sensitivity", -50.0f } }),
            factory ("Snare Crack", { { "attack", 80.0f }, { "sustain", -35.0f }, { "sensitivity", -45.0f } }),
            factory ("Kick Thump", { { "attack", 35.0f }, { "sustain", 15.0f }, { "sensitivity", -55.0f } }),
            factory ("Tight Drums", { { "attack", 45.0f }, { "sustain", -60.0f }, { "sensitivity", -40.0f } }),
            factory ("Room Control", { { "attack", -20.0f }, { "sustain", -40.0f }, { "sensitivity", -35.0f } }),
            factory ("Bass Body", { { "attack", 10.0f }, { "sustain", 30.0f }, { "sensitivity", -55.0f } }),
            factory ("Bass Tight", { { "attack", 50.0f }, { "sustain", -30.0f }, { "sensitivity", -45.0f } }),
            factory ("Vocal Pop", { { "attack", 40.0f }, { "sustain", -15.0f }, { "sensitivity", -50.0f } }),
            factory ("Vocal Smooth", { { "attack", -30.0f }, { "sustain", 20.0f }, { "sensitivity", -55.0f } }),
            factory ("Guitar Pick", { { "attack", 65.0f }, { "sustain", -25.0f }, { "sensitivity", -50.0f } }),
            factory ("Guitar Body", { { "attack", 5.0f }, { "sustain", 35.0f }, { "sensitivity", -60.0f } }),
            factory ("Piano Detail", { { "attack", 30.0f }, { "sustain", -10.0f }, { "sensitivity", -55.0f } }),
            factory ("Pad Soften", { { "attack", -60.0f }, { "sustain", -30.0f }, { "sensitivity", -30.0f } }),
            factory ("Mix Glue", { { "attack", 15.0f }, { "sustain", 8.0f }, { "sensitivity", -65.0f } }),
            factory ("Extreme Punch", { { "attack", 100.0f }, { "sustain", -80.0f }, { "sensitivity", -40.0f }, { "output", -3.0f } }),
            factory ("Gentle Lift", { { "attack", 25.0f }, { "sustain", 10.0f }, { "sensitivity", -70.0f } }),
        };

        presetManager = std::make_unique<Presets> ("PhlyTransient", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}


//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyTransientProcessor();
}
