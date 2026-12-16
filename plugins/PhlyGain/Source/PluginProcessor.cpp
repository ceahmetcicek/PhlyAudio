#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyGainProcessor::PhlyGainProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    // Ham parametre değerlerine işaretçiler: audio thread'de kilit/kopya olmadan okunur.
    gainDb      = parameters.getRawParameterValue ("gain");
    invertParam = parameters.getRawParameterValue ("invert");
    muteParam   = parameters.getRawParameterValue ("mute");
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyGainProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, metin biçimleri ve varsayılanlar
    // phly_core'daki tek doğruluk kaynağında yaşar (Aşama 7a).
    return phly::core::createParameterLayout (phly::core::GainModule::getStaticType());
}

void PhlyGainProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün içindeki
    // 20 ms yumuşatıcıdan geçer (tık yok).
    gainModule.setParam (phly::core::GainModule::gain, gainDb->load());
    gainModule.setParam (phly::core::GainModule::invert, invertParam->load() > 0.5f ? 1.0f : 0.0f);
    gainModule.setParam (phly::core::GainModule::mute, muteParam->load() > 0.5f ? 1.0f : 0.0f);
}

void PhlyGainProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    gainModule.prepare (sampleRate, samplesPerBlockExpected);
    outputPeak.store (0.0f, std::memory_order_relaxed);
}

void PhlyGainProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok: tamponlar ve örnek frekansı değişimleri
    // prepareToPlay() içinde zaten ele alınıyor.
}

bool PhlyGainProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyGainProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz (henüz).

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    const auto numSamples = buffer.getNumSamples();

    if (numSamples <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    gainModule.process (buffer);

    // Seviye göstergesi için bloğun çıkış tepe değeri (mesaj thread'i okur).
    outputPeak.store (buffer.getMagnitude (0, numSamples), std::memory_order_relaxed);
}

juce::AudioProcessorEditor* PhlyGainProcessor::createEditor()
{
    // v0.4: özel PhlyAudio arayüzü (Phly Carbon + Ember), İngilizce metinlerle.
    return new PhlyGainEditor (*this);
}

void PhlyGainProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyGainProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyGainProcessor::getPresetManager()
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

            // Seviye: trim / boost.
            factory ("Trim -3 dB", { { "gain", -3.0f } }),
            factory ("Trim -6 dB", { { "gain", -6.0f } }),
            factory ("Trim -9 dB", { { "gain", -9.0f } }),
            factory ("Trim -12 dB", { { "gain", -12.0f } }),
            factory ("Trim -18 dB", { { "gain", -18.0f } }),
            factory ("Console Trim -20 dB", { { "gain", -20.0f } }),
            factory ("Trim -24 dB", { { "gain", -24.0f } }),
            factory ("Trim -36 dB", { { "gain", -36.0f } }),
            factory ("Trim -60 dB", { { "gain", -60.0f } }),
            factory ("Boost +3 dB", { { "gain", 3.0f } }),
            factory ("Boost +4.5 dB", { { "gain", 4.5f } }),
            factory ("Boost +6 dB", { { "gain", 6.0f } }),
            factory ("Boost +9 dB", { { "gain", 9.0f } }),
            factory ("Boost +12 dB", { { "gain", 12.0f } }),
            factory ("Boost +18 dB", { { "gain", 18.0f } }),
            factory ("Boost +24 dB", { { "gain", 24.0f } }),

            // Polarite ve mute.
            factory ("Polarity Flip", { { "invert", 1.0f } }),
            factory ("Invert +6 dB", { { "gain", 6.0f }, { "invert", 1.0f } }),
            factory ("Invert -6 dB", { { "gain", -6.0f }, { "invert", 1.0f } }),
            factory ("Mute", { { "mute", 1.0f } }),
        };

        presetManager = std::make_unique<Presets> ("PhlyGain", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}

//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyGainProcessor();
}
