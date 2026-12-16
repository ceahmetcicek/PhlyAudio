#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyVerbProcessor::PhlyVerbProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& params = phly::core::ReverbModule::getStaticType().params;

    for (size_t i = 0; i < paramValues.size(); ++i)
        paramValues[i] = parameters.getRawParameterValue (params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyVerbProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::createParameterLayout (phly::core::ReverbModule::getStaticType());
}

void PhlyVerbProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün
    // içindeki 20 ms yumuşatıcılardan geçer (tık yok).
    for (size_t i = 0; i < paramValues.size(); ++i)
        reverbModule.setParam ((int) i, paramValues[i]->load());
}

void PhlyVerbProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    reverbModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyVerbProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyVerbProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyVerbProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    reverbModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyVerbProcessor::createEditor()
{
    return new PhlyVerbEditor (*this);
}

void PhlyVerbProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyVerbProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyVerbProcessor::getPresetManager()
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

            // Oda / stüdyo.
            factory ("Small Room", { { "size", 25.0f }, { "decay", 0.8f }, { "predelay", 8.0f },
                { "damping", 50.0f }, { "mix", 20.0f } }),
            factory ("Tight Room", { { "size", 15.0f }, { "decay", 0.5f }, { "predelay", 2.0f },
                { "damping", 70.0f }, { "lowcut", 100.0f }, { "mix", 15.0f } }),
            factory ("Studio Room", { { "size", 30.0f }, { "decay", 0.9f }, { "predelay", 10.0f },
                { "damping", 55.0f }, { "lowcut", 80.0f }, { "mix", 18.0f } }),
            factory ("Drum Room", { { "size", 35.0f }, { "decay", 0.7f }, { "predelay", 5.0f },
                { "damping", 60.0f }, { "lowcut", 100.0f }, { "mix", 22.0f } }),
            factory ("Bright Room", { { "size", 25.0f }, { "decay", 0.6f }, { "predelay", 5.0f },
                { "damping", 20.0f }, { "lowcut", 100.0f }, { "mix", 15.0f } }),
            factory ("Dark Room", { { "size", 40.0f }, { "decay", 1.2f }, { "predelay", 15.0f },
                { "damping", 80.0f }, { "lowcut", 150.0f }, { "mix", 25.0f } }),
            factory ("Vocal Room", { { "size", 35.0f }, { "decay", 1.0f }, { "predelay", 18.0f },
                { "damping", 45.0f }, { "lowcut", 120.0f }, { "mix", 20.0f } }),
            factory ("Room Ambience", { { "size", 40.0f }, { "decay", 1.5f }, { "predelay", 20.0f },
                { "damping", 50.0f }, { "lowcut", 80.0f }, { "mix", 20.0f } }),

            // Plate.
            factory ("Vocal Plate", { { "size", 55.0f }, { "decay", 2.2f }, { "predelay", 25.0f },
                { "damping", 30.0f }, { "lowcut", 150.0f }, { "mix", 28.0f } }),
            factory ("Vocal Plate Bright", { { "size", 50.0f }, { "decay", 2.0f }, { "predelay", 20.0f },
                { "damping", 20.0f }, { "lowcut", 150.0f }, { "mix", 25.0f } }),
            factory ("Vocal Plate Dark", { { "size", 60.0f }, { "decay", 3.0f }, { "predelay", 30.0f },
                { "damping", 65.0f }, { "lowcut", 200.0f }, { "mix", 28.0f } }),
            factory ("Drum Plate", { { "size", 55.0f }, { "decay", 1.5f }, { "predelay", 12.0f },
                { "damping", 30.0f }, { "lowcut", 100.0f }, { "mix", 22.0f } }),
            factory ("Plate Shimmer", { { "size", 70.0f }, { "decay", 6.0f }, { "predelay", 30.0f },
                { "damping", 15.0f }, { "lowcut", 300.0f }, { "mix", 30.0f } }),
            factory ("Wide Plate", { { "size", 60.0f }, { "decay", 3.5f }, { "predelay", 25.0f },
                { "damping", 25.0f }, { "lowcut", 150.0f }, { "width", 100.0f }, { "mix", 28.0f } }),

            // Hall / chamber.
            factory ("Chamber", { { "size", 50.0f }, { "decay", 1.8f }, { "predelay", 15.0f },
                { "damping", 50.0f }, { "lowcut", 100.0f }, { "mix", 25.0f } }),
            factory ("Small Hall", { { "size", 65.0f }, { "decay", 2.5f }, { "predelay", 25.0f },
                { "damping", 50.0f }, { "lowcut", 100.0f }, { "mix", 25.0f } }),
            factory ("Vocal Hall", { { "size", 75.0f }, { "decay", 4.0f }, { "predelay", 35.0f },
                { "damping", 40.0f }, { "lowcut", 120.0f }, { "mix", 28.0f } }),
            factory ("Big Hall", { { "size", 90.0f }, { "decay", 5.5f }, { "predelay", 40.0f },
                { "damping", 45.0f }, { "lowcut", 100.0f }, { "mix", 30.0f } }),
            factory ("Concert Hall", { { "size", 95.0f }, { "decay", 7.0f }, { "predelay", 45.0f },
                { "damping", 35.0f }, { "lowcut", 80.0f }, { "mix", 32.0f } }),
            factory ("Piano Hall", { { "size", 80.0f }, { "decay", 4.5f }, { "predelay", 30.0f },
                { "damping", 45.0f }, { "lowcut", 80.0f }, { "mix", 28.0f } }),
            factory ("String Hall", { { "size", 85.0f }, { "decay", 6.0f }, { "predelay", 40.0f },
                { "damping", 40.0f }, { "lowcut", 100.0f }, { "mix", 30.0f } }),

            // Katedral / ambient.
            factory ("Cathedral", { { "size", 100.0f }, { "decay", 12.0f }, { "predelay", 60.0f },
                { "damping", 55.0f }, { "lowcut", 200.0f }, { "mix", 35.0f } }),
            factory ("Church", { { "size", 85.0f }, { "decay", 8.0f }, { "predelay", 50.0f },
                { "damping", 60.0f }, { "lowcut", 120.0f }, { "mix", 30.0f } }),
            factory ("Choir Cathedral", { { "size", 100.0f }, { "decay", 10.0f }, { "predelay", 70.0f },
                { "damping", 50.0f }, { "lowcut", 150.0f }, { "mix", 35.0f } }),
            factory ("Ambient Bloom", { { "size", 100.0f }, { "decay", 12.0f }, { "predelay", 60.0f },
                { "damping", 60.0f }, { "lowcut", 220.0f }, { "mix", 45.0f } }),
            factory ("Dark Ambient", { { "size", 90.0f }, { "decay", 10.0f }, { "predelay", 80.0f },
                { "damping", 75.0f }, { "lowcut", 250.0f }, { "mix", 40.0f } }),
            factory ("Ambient Cloud", { { "size", 100.0f }, { "decay", 15.0f }, { "predelay", 100.0f },
                { "damping", 65.0f }, { "lowcut", 220.0f }, { "mix", 45.0f } }),
            factory ("Infinite Drone", { { "size", 100.0f }, { "decay", 20.0f }, { "predelay", 120.0f },
                { "damping", 50.0f }, { "lowcut", 200.0f }, { "mix", 50.0f } }),

            // Enstrüman / lo-fi.
            factory ("Snare Room", { { "size", 30.0f }, { "decay", 0.8f }, { "predelay", 5.0f },
                { "damping", 55.0f }, { "lowcut", 100.0f }, { "mix", 25.0f } }),
            factory ("Guitar Room", { { "size", 35.0f }, { "decay", 1.0f }, { "predelay", 10.0f },
                { "damping", 50.0f }, { "lowcut", 100.0f }, { "mix", 20.0f } }),
            factory ("Lo-Fi Verb", { { "size", 60.0f }, { "decay", 2.0f }, { "predelay", 30.0f },
                { "damping", 80.0f }, { "lowcut", 300.0f }, { "mix", 30.0f } }),
            factory ("Radio Verb", { { "size", 50.0f }, { "decay", 1.5f }, { "predelay", 20.0f },
                { "damping", 85.0f }, { "lowcut", 400.0f }, { "mix", 25.0f } }),
            factory ("Narrow Room", { { "size", 30.0f }, { "decay", 0.8f }, { "predelay", 10.0f },
                { "damping", 60.0f }, { "lowcut", 100.0f }, { "width", 70.0f }, { "mix", 18.0f } }),
            factory ("Mono Room", { { "size", 35.0f }, { "decay", 1.0f }, { "predelay", 10.0f },
                { "damping", 60.0f }, { "lowcut", 100.0f }, { "width", 0.0f }, { "mix", 18.0f } }),
        };

        presetManager = std::make_unique<Presets> ("PhlyVerb", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}

//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyVerbProcessor();
}
