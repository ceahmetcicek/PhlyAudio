#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyTapeProcessor::PhlyTapeProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& params = phly::core::TapeModule::getStaticType().params;

    for (size_t i = 0; i < paramValues.size(); ++i)
        paramValues[i] = parameters.getRawParameterValue (params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyTapeProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::createParameterLayout (phly::core::TapeModule::getStaticType());
}

void PhlyTapeProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün
    // içindeki rampalardan geçer (tık yok).
    for (size_t i = 0; i < paramValues.size(); ++i)
        tapeModule.setParam ((int) i, paramValues[i]->load());
}

void PhlyTapeProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    tapeModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyTapeProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyTapeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyTapeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    tapeModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyTapeProcessor::createEditor()
{
    return new PhlyTapeEditor (*this);
}

void PhlyTapeProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyTapeProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyTapeProcessor::getPresetManager()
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
            factory ("Warm 3 dB", { { "drive", 3.0f }, { "tone", -15.0f } }),
            factory ("Warm 6 dB", { { "drive", 6.0f }, { "tone", -20.0f } }),
            factory ("Tape Drive", { { "drive", 9.0f }, { "tone", -15.0f }, { "wow", 15.0f }, { "flutter", 10.0f } }),
            factory ("Hot Tape", { { "drive", 12.0f }, { "tone", -10.0f }, { "wow", 20.0f }, { "flutter", 15.0f }, { "output", -2.0f } }),
            factory ("Saturate", { { "drive", 18.0f }, { "tone", -5.0f }, { "output", -4.0f } }),
            factory ("Lo-Fi", { { "drive", 15.0f }, { "tone", -40.0f }, { "wow", 50.0f }, { "flutter", 35.0f }, { "mix", 80.0f } }),
            factory ("Vintage", { { "drive", 4.0f }, { "tone", -25.0f }, { "wow", 35.0f }, { "flutter", 25.0f } }),
            factory ("Cassette", { { "drive", 6.0f }, { "tone", -35.0f }, { "wow", 70.0f }, { "flutter", 55.0f }, { "output", -1.0f } }),
            factory ("Studio", { { "drive", 2.0f }, { "tone", -5.0f } }),
            factory ("Drum Glue", { { "drive", 3.0f }, { "wow", 5.0f }, { "flutter", 5.0f }, { "mix", 60.0f } }),
            factory ("Bass Warmth", { { "drive", 4.0f }, { "tone", -30.0f }, { "mix", 80.0f } }),
            factory ("Vocal Warmth", { { "drive", 2.5f }, { "tone", -12.0f }, { "mix", 70.0f } }),
            factory ("Guitar Warmth", { { "drive", 5.0f }, { "tone", -8.0f }, { "mix", 85.0f } }),
            factory ("Mix Bus", { { "drive", 1.5f }, { "tone", -5.0f }, { "mix", 50.0f } }),
            factory ("Echo Tape", { { "drive", 8.0f }, { "tone", -15.0f }, { "wow", 30.0f }, { "flutter", 20.0f } }),
            factory ("Destroy", { { "drive", 24.0f }, { "tone", 40.0f }, { "wow", 100.0f }, { "flutter", 100.0f }, { "output", -6.0f } }),
        };

        presetManager = std::make_unique<Presets> ("PhlyTape", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}


//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyTapeProcessor();
}
