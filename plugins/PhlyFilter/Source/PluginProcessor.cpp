#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyFilterProcessor::PhlyFilterProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    cutoffParam    = parameters.getRawParameterValue ("cutoff");
    resonanceParam = parameters.getRawParameterValue ("resonance");
    modeParam      = parameters.getRawParameterValue ("mode");
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyFilterProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar (Aşama 7a).
    return phly::core::createParameterLayout (phly::core::FilterModule::getStaticType());
}

void PhlyFilterProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün içindeki
    // 20 ms yumuşatıcılardan geçer (tık yok).
    filterModule.setParam (phly::core::FilterModule::cutoff, cutoffParam->load());
    filterModule.setParam (phly::core::FilterModule::resonance, resonanceParam->load());
    filterModule.setParam (phly::core::FilterModule::mode, modeParam->load());
}

void PhlyFilterProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    filterModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyFilterProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyFilterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyFilterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    filterModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyFilterProcessor::createEditor()
{
    return new PhlyFilterEditor (*this);
}

void PhlyFilterProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyFilterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyFilterProcessor::getPresetManager()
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

            // Low-pass: tizleri yumuşatma / kapatma.
            factory ("Low-pass 12 kHz", { { "cutoff", 12000.0f }, { "mode", 0.0f } }),
            factory ("Low-pass 8 kHz", { { "cutoff", 8000.0f }, { "mode", 0.0f } }),
            factory ("Low-pass 5 kHz", { { "cutoff", 5000.0f }, { "mode", 0.0f } }),
            factory ("Low-pass 3 kHz", { { "cutoff", 3000.0f }, { "mode", 0.0f } }),
            factory ("Low-pass 2 kHz", { { "cutoff", 2000.0f }, { "mode", 0.0f } }),
            factory ("Low-pass 1 kHz", { { "cutoff", 1000.0f }, { "mode", 0.0f } }),
            factory ("Low-pass 500 Hz", { { "cutoff", 500.0f }, { "mode", 0.0f } }),
            factory ("Low-pass 250 Hz", { { "cutoff", 250.0f }, { "mode", 0.0f } }),
            factory ("Low-pass 120 Hz", { { "cutoff", 120.0f }, { "mode", 0.0f } }),
            factory ("Low-pass 60 Hz", { { "cutoff", 60.0f }, { "mode", 0.0f } }),
            factory ("Bass Focus 200 Hz", { { "cutoff", 200.0f }, { "resonance", 25.0f }, { "mode", 0.0f } }),

            // High-pass: bas / gürültü temizleme.
            factory ("High-pass 20 Hz", { { "cutoff", 20.0f }, { "mode", 1.0f } }),
            factory ("High-pass 35 Hz", { { "cutoff", 35.0f }, { "mode", 1.0f } }),
            factory ("High-pass 60 Hz", { { "cutoff", 60.0f }, { "mode", 1.0f } }),
            factory ("High-pass 100 Hz", { { "cutoff", 100.0f }, { "mode", 1.0f } }),
            factory ("High-pass 150 Hz", { { "cutoff", 150.0f }, { "mode", 1.0f } }),
            factory ("High-pass 250 Hz", { { "cutoff", 250.0f }, { "mode", 1.0f } }),
            factory ("High-pass 500 Hz", { { "cutoff", 500.0f }, { "mode", 1.0f } }),
            factory ("High-pass 1 kHz", { { "cutoff", 1000.0f }, { "mode", 1.0f } }),
            factory ("High-pass 2 kHz", { { "cutoff", 2000.0f }, { "mode", 1.0f } }),
            factory ("High-pass 5 kHz", { { "cutoff", 5000.0f }, { "mode", 1.0f } }),
            factory ("Telephone HP 300 Hz", { { "cutoff", 300.0f }, { "mode", 1.0f } }),
            factory ("Sub Cut 30 Hz", { { "cutoff", 30.0f }, { "resonance", 10.0f }, { "mode", 1.0f } }),

            // Rezonanslı karakterler.
            factory ("Resonant 400 Hz", { { "cutoff", 400.0f }, { "resonance", 75.0f }, { "mode", 0.0f } }),
            factory ("Resonant 800 Hz", { { "cutoff", 800.0f }, { "resonance", 45.0f } }),
            factory ("Resonant 1.2 kHz", { { "cutoff", 1200.0f }, { "resonance", 55.0f }, { "mode", 0.0f } }),
            factory ("Resonant 2.5 kHz", { { "cutoff", 2500.0f }, { "resonance", 50.0f }, { "mode", 0.0f } }),
            factory ("Acid 800 Hz", { { "cutoff", 800.0f }, { "resonance", 85.0f }, { "mode", 0.0f } }),
            factory ("Resonant HP 50 Hz", { { "cutoff", 50.0f }, { "resonance", 70.0f }, { "mode", 1.0f } }),
            factory ("Resonant HP 100 Hz", { { "cutoff", 100.0f }, { "resonance", 60.0f }, { "mode", 1.0f } }),
        };

        presetManager = std::make_unique<Presets> ("PhlyFilter", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}

//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyFilterProcessor();
}
