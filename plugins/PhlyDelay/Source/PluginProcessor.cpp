#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyDelayProcessor::PhlyDelayProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& params = phly::core::DelayModule::getStaticType().params;

    for (size_t i = 0; i < paramValues.size(); ++i)
        paramValues[i] = parameters.getRawParameterValue (params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyDelayProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::createParameterLayout (phly::core::DelayModule::getStaticType());
}

void PhlyDelayProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün
    // içindeki 20 ms yumuşatıcılardan geçer (tık yok).
    for (size_t i = 0; i < paramValues.size(); ++i)
        delayModule.setParam ((int) i, paramValues[i]->load());
}

void PhlyDelayProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    delayModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyDelayProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyDelayProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyDelayProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    delayModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyDelayProcessor::createEditor()
{
    return new PhlyDelayEditor (*this);
}

void PhlyDelayProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyDelayProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyDelayProcessor::getPresetManager()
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

            // Tempo / ritim odaklı.
            factory ("Quarter Note", { { "time", 500.0f }, { "feedback", 25.0f }, { "mix", 25.0f },
                { "lowcut", 80.0f }, { "highcut", 12000.0f } }),
            factory ("Eighth Note", { { "time", 250.0f }, { "feedback", 25.0f }, { "mix", 25.0f },
                { "lowcut", 100.0f }, { "highcut", 12000.0f } }),
            factory ("Dotted Eighth", { { "time", 375.0f }, { "feedback", 30.0f }, { "mix", 25.0f },
                { "lowcut", 100.0f }, { "highcut", 12000.0f } }),
            factory ("Sixteenth", { { "time", 125.0f }, { "feedback", 20.0f }, { "mix", 20.0f },
                { "lowcut", 120.0f }, { "highcut", 12000.0f } }),
            factory ("Double Time", { { "time", 62.0f }, { "feedback", 15.0f }, { "mix", 18.0f },
                { "lowcut", 150.0f }, { "highcut", 10000.0f } }),
            factory ("Long Quarter", { { "time", 1000.0f }, { "feedback", 35.0f }, { "mix", 25.0f },
                { "lowcut", 100.0f }, { "highcut", 10000.0f } }),

            // Slap / kısa gecikmeler.
            factory ("Short Slap", { { "time", 60.0f }, { "feedback", 0.0f }, { "mix", 20.0f },
                { "lowcut", 150.0f }, { "highcut", 6000.0f } }),
            factory ("Slapback", { { "time", 110.0f }, { "feedback", 10.0f }, { "mix", 25.0f },
                { "highcut", 6000.0f } }),
            factory ("Rockabilly Slap", { { "time", 90.0f }, { "feedback", 5.0f }, { "mix", 25.0f },
                { "lowcut", 120.0f }, { "highcut", 5000.0f } }),

            // Analog / tape karakterleri.
            factory ("Tape Echo", { { "time", 380.0f }, { "feedback", 45.0f }, { "mix", 30.0f },
                { "lowcut", 180.0f }, { "highcut", 3500.0f } }),
            factory ("Tape Warmth", { { "time", 400.0f }, { "feedback", 35.0f }, { "mix", 25.0f },
                { "lowcut", 100.0f }, { "highcut", 4000.0f } }),
            factory ("Tape Dark", { { "time", 450.0f }, { "feedback", 45.0f }, { "mix", 30.0f },
                { "lowcut", 150.0f }, { "highcut", 2500.0f } }),
            factory ("Analog BBD", { { "time", 320.0f }, { "feedback", 40.0f }, { "mix", 30.0f },
                { "lowcut", 120.0f }, { "highcut", 6000.0f } }),
            factory ("Digital Clean", { { "time", 375.0f }, { "feedback", 30.0f }, { "mix", 30.0f },
                { "lowcut", 20.0f }, { "highcut", 20000.0f } }),

            // Ping-pong.
            factory ("Ping Pong", { { "time", 300.0f }, { "feedback", 50.0f }, { "mix", 35.0f },
                { "pingpong", 1.0f }, { "highcut", 8000.0f } }),
            factory ("Ping Pong Wide", { { "time", 300.0f }, { "feedback", 50.0f }, { "mix", 40.0f },
                { "lowcut", 100.0f }, { "highcut", 8000.0f }, { "pingpong", 1.0f } }),
            factory ("Ping Pong Dotted", { { "time", 375.0f }, { "feedback", 45.0f }, { "mix", 35.0f },
                { "lowcut", 100.0f }, { "highcut", 8000.0f }, { "pingpong", 1.0f } }),
            factory ("Ping Pong Dark", { { "time", 500.0f }, { "feedback", 55.0f }, { "mix", 35.0f },
                { "lowcut", 200.0f }, { "highcut", 4000.0f }, { "pingpong", 1.0f } }),

            // Dub / ambient.
            factory ("Dub Echo", { { "time", 600.0f }, { "feedback", 80.0f }, { "mix", 45.0f },
                { "lowcut", 200.0f }, { "highcut", 5000.0f } }),
            factory ("Dub Throw", { { "time", 750.0f }, { "feedback", 85.0f }, { "mix", 60.0f },
                { "lowcut", 250.0f }, { "highcut", 3500.0f } }),
            factory ("Ambient Wash", { { "time", 700.0f }, { "feedback", 75.0f }, { "mix", 45.0f },
                { "lowcut", 300.0f }, { "highcut", 2500.0f }, { "pingpong", 1.0f } }),
            factory ("Ambient Long", { { "time", 1200.0f }, { "feedback", 75.0f }, { "mix", 50.0f },
                { "lowcut", 300.0f }, { "highcut", 2000.0f }, { "pingpong", 1.0f } }),
            factory ("Ambient Haze", { { "time", 1600.0f }, { "feedback", 88.0f }, { "mix", 45.0f },
                { "lowcut", 400.0f }, { "highcut", 1800.0f }, { "pingpong", 1.0f } }),
            factory ("Infinite-ish", { { "time", 1000.0f }, { "feedback", 95.0f }, { "mix", 35.0f },
                { "lowcut", 300.0f }, { "highcut", 3000.0f }, { "pingpong", 1.0f } }),

            // Enstrüman odaklı.
            factory ("Vocal Doubler", { { "time", 35.0f }, { "feedback", 0.0f }, { "mix", 15.0f },
                { "lowcut", 80.0f }, { "highcut", 10000.0f } }),
            factory ("Vocal Slap", { { "time", 120.0f }, { "feedback", 8.0f }, { "mix", 18.0f },
                { "lowcut", 200.0f }, { "highcut", 7000.0f } }),
            factory ("Guitar Echo", { { "time", 420.0f }, { "feedback", 40.0f }, { "mix", 28.0f },
                { "lowcut", 150.0f }, { "highcut", 5000.0f } }),
            factory ("Lead Throw", { { "time", 500.0f }, { "feedback", 60.0f }, { "mix", 40.0f },
                { "lowcut", 250.0f }, { "highcut", 6000.0f }, { "pingpong", 1.0f } }),
            factory ("Drum Echo", { { "time", 250.0f }, { "feedback", 35.0f }, { "mix", 20.0f },
                { "lowcut", 200.0f }, { "highcut", 8000.0f } }),
            factory ("Percussion Ping", { { "time", 180.0f }, { "feedback", 30.0f }, { "mix", 25.0f },
                { "lowcut", 150.0f }, { "highcut", 9000.0f }, { "pingpong", 1.0f } }),

            // Lo-fi / radyo.
            factory ("Lo-Fi Echo", { { "time", 380.0f }, { "feedback", 55.0f }, { "mix", 35.0f },
                { "lowcut", 500.0f }, { "highcut", 2000.0f } }),
            factory ("Radio Delay", { { "time", 250.0f }, { "feedback", 40.0f }, { "mix", 25.0f },
                { "lowcut", 800.0f }, { "highcut", 3000.0f } }),
        };

        presetManager = std::make_unique<Presets> ("PhlyDelay", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}

//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyDelayProcessor();
}
