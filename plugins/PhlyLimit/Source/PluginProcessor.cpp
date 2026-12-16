#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyLimitProcessor::PhlyLimitProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& params = phly::core::LimiterModule::getStaticType().params;

    for (size_t i = 0; i < paramValues.size(); ++i)
        paramValues[i] = parameters.getRawParameterValue (params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyLimitProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::createParameterLayout (phly::core::LimiterModule::getStaticType());
}

void PhlyLimitProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Seviye geçişleri modülün
    // içindeki 20 ms yumuşatıcılardan geçer (tık yok).
    for (size_t i = 0; i < paramValues.size(); ++i)
        limiterModule.setParam ((int) i, paramValues[i]->load());
}

void PhlyLimitProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    limiterModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyLimitProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyLimitProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyLimitProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    limiterModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyLimitProcessor::createEditor()
{
    return new PhlyLimitEditor (*this);
}

void PhlyLimitProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyLimitProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyLimitProcessor::getPresetManager()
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

            // Güvenli / şeffaf.
            factory ("Master Safety", { { "ceiling", -0.3f }, { "release", 120.0f } }),
            factory ("Safety -1 dB", { { "ceiling", -1.0f }, { "release", 150.0f } }),
            factory ("Safety -0.1 dB", { { "ceiling", -0.1f }, { "release", 100.0f } }),
            factory ("Transparent Catch", { { "ceiling", -1.0f }, { "release", 250.0f } }),
            factory ("Transparent -3 dB", { { "ceiling", -3.0f }, { "release", 400.0f } }),
            factory ("Gentle Tame", { { "input", 1.0f }, { "ceiling", -4.0f }, { "release", 500.0f } }),
            factory ("Final Safety", { { "ceiling", -0.3f }, { "release", 200.0f } }),
            factory ("Parallel Safety", { { "ceiling", -3.0f }, { "release", 300.0f } }),

            // Master hedefleri.
            factory ("Streaming Master", { { "input", 3.0f }, { "ceiling", -1.0f }, { "release", 100.0f } }),
            factory ("Club Master", { { "input", 6.0f }, { "ceiling", -0.3f }, { "release", 50.0f } }),
            factory ("EDM Master", { { "input", 8.0f }, { "ceiling", -0.5f }, { "release", 40.0f },
                { "character", 1.0f } }),
            factory ("Hip-Hop Master", { { "input", 5.0f }, { "ceiling", -0.8f }, { "release", 80.0f },
                { "character", 1.0f } }),
            factory ("Rock Master", { { "input", 4.0f }, { "ceiling", -0.5f }, { "release", 70.0f },
                { "character", 1.0f } }),
            factory ("Acoustic Master", { { "input", 2.0f }, { "ceiling", -1.0f }, { "release", 200.0f } }),
            factory ("Podcast Master", { { "input", 6.0f }, { "ceiling", -1.0f }, { "release", 120.0f } }),
            factory ("Voice Over", { { "input", 8.0f }, { "ceiling", -1.0f }, { "release", 80.0f } }),
            factory ("Loud Master", { { "input", 6.0f }, { "ceiling", -0.5f }, { "release", 60.0f },
                { "character", 1.0f } }),
            factory ("Loud -3 dB", { { "input", 12.0f }, { "ceiling", -3.0f }, { "release", 30.0f },
                { "character", 1.0f } }),
            factory ("Extreme Loud", { { "input", 18.0f }, { "ceiling", -0.5f }, { "release", 20.0f },
                { "character", 1.0f } }),

            // Bus / enstrüman.
            factory ("Drum Bus", { { "input", 6.0f }, { "ceiling", -1.0f }, { "release", 25.0f },
                { "character", 1.0f } }),
            factory ("Drum Bus Clip", { { "input", 4.0f }, { "ceiling", -1.0f }, { "release", 30.0f },
                { "character", 1.0f } }),
            factory ("Drum Smash", { { "input", 10.0f }, { "ceiling", -0.5f }, { "release", 15.0f },
                { "character", 1.0f } }),
            factory ("Bass Control", { { "input", 4.0f }, { "ceiling", -1.5f }, { "release", 150.0f } }),
            factory ("Synth Bus", { { "input", 4.0f }, { "ceiling", -1.0f }, { "release", 60.0f },
                { "character", 1.0f } }),
            factory ("Mix Bus Warm", { { "input", 2.0f }, { "ceiling", -0.7f }, { "release", 180.0f },
                { "character", 1.0f } }),
            factory ("Mix Bus Clean", { { "input", 2.0f }, { "ceiling", -0.7f }, { "release", 180.0f } }),
            factory ("Catch Peaks", { { "input", 3.0f }, { "ceiling", -2.0f }, { "release", 60.0f } }),
            factory ("Lo-Fi Limiter", { { "input", 8.0f }, { "ceiling", -4.0f }, { "release", 100.0f },
                { "character", 1.0f } }),
        };

        presetManager = std::make_unique<Presets> ("PhlyLimit", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}

//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyLimitProcessor();
}
