#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyEQ3Processor::PhlyEQ3Processor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& params = phly::core::Eq3Module::getStaticType().params;

    for (size_t i = 0; i < paramValues.size(); ++i)
        paramValues[i] = parameters.getRawParameterValue (params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyEQ3Processor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::createParameterLayout (phly::core::Eq3Module::getStaticType());
}

void PhlyEQ3Processor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün
    // içindeki 20 ms yumuşatıcılardan geçer (tık yok).
    for (size_t i = 0; i < paramValues.size(); ++i)
        eqModule.setParam ((int) i, paramValues[i]->load());
}

void PhlyEQ3Processor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    eqModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyEQ3Processor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyEQ3Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyEQ3Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    eqModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyEQ3Processor::createEditor()
{
    return new PhlyEQ3Editor (*this);
}

void PhlyEQ3Processor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyEQ3Processor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyEQ3Processor::getPresetManager()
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

            // Klasik tonlar.
            factory ("Smile", { { "low", 3.0f }, { "mid", -2.0f }, { "high", 3.0f } }),
            factory ("Warmth", { { "low", 2.0f }, { "lowfreq", 150.0f }, { "high", -1.5f } }),
            factory ("Presence", { { "mid", 3.0f }, { "midfreq", 3000.0f } }),

            // Bas / davul.
            factory ("Low End Lift", { { "low", 4.0f }, { "lowfreq", 60.0f },
                { "mid", -1.0f }, { "midfreq", 500.0f }, { "high", 0.0f } }),
            factory ("Sub Lift", { { "low", 5.0f }, { "lowfreq", 40.0f },
                { "mid", -2.0f }, { "midfreq", 300.0f }, { "high", -0.5f } }),
            factory ("Bass Tight", { { "low", 3.0f }, { "lowfreq", 80.0f },
                { "mid", -3.0f }, { "midfreq", 300.0f }, { "high", -1.0f } }),
            factory ("Kick Punch", { { "low", 4.0f }, { "lowfreq", 60.0f },
                { "mid", -2.0f }, { "midfreq", 400.0f }, { "high", 1.0f }, { "highfreq", 8000.0f } }),
            factory ("Snare Body", { { "low", 2.0f }, { "lowfreq", 150.0f },
                { "mid", 2.0f }, { "midfreq", 600.0f }, { "high", 3.0f }, { "highfreq", 10000.0f } }),
            factory ("Drum Air", { { "low", 0.0f }, { "lowfreq", 120.0f },
                { "mid", -1.0f }, { "midfreq", 500.0f }, { "high", 4.0f }, { "highfreq", 12000.0f } }),

            // Vokal.
            factory ("Vocal Warmth", { { "low", 2.0f }, { "lowfreq", 150.0f },
                { "mid", 1.0f }, { "midfreq", 300.0f }, { "high", -1.5f }, { "highfreq", 8000.0f } }),
            factory ("Vocal Presence", { { "low", 0.0f }, { "lowfreq", 120.0f },
                { "mid", 3.0f }, { "midfreq", 3000.0f }, { "high", 1.0f }, { "highfreq", 10000.0f } }),
            factory ("Vocal Air", { { "low", -1.0f }, { "lowfreq", 120.0f },
                { "mid", 1.0f }, { "midfreq", 2000.0f }, { "high", 4.0f }, { "highfreq", 12000.0f } }),
            factory ("Vocal De-Mud", { { "low", 1.0f }, { "lowfreq", 100.0f },
                { "mid", -4.0f }, { "midfreq", 300.0f }, { "high", 2.0f }, { "highfreq", 10000.0f } }),

            // Gitar / akustik.
            factory ("Guitar Bite", { { "low", -1.0f }, { "lowfreq", 100.0f },
                { "mid", 3.0f }, { "midfreq", 2000.0f }, { "high", 2.0f }, { "highfreq", 8000.0f } }),
            factory ("Guitar Warm", { { "low", 2.0f }, { "lowfreq", 120.0f },
                { "mid", 1.0f }, { "midfreq", 800.0f }, { "high", -2.0f }, { "highfreq", 10000.0f } }),
            factory ("Acoustic Open", { { "low", -1.0f }, { "lowfreq", 80.0f },
                { "mid", -2.0f }, { "midfreq", 300.0f }, { "high", 3.0f }, { "highfreq", 10000.0f } }),

            // Tuşlı / yaylı.
            factory ("Piano Balance", { { "low", 1.0f }, { "lowfreq", 100.0f },
                { "mid", -1.5f }, { "midfreq", 500.0f }, { "high", 2.0f }, { "highfreq", 8000.0f } }),
            factory ("String Sweet", { { "low", 2.0f }, { "lowfreq", 200.0f },
                { "mid", -1.0f }, { "midfreq", 800.0f }, { "high", 2.5f }, { "highfreq", 10000.0f } }),

            // Efekt / radyo / lo-fi.
            factory ("Lo-Fi Telephone", { { "low", -12.0f }, { "lowfreq", 100.0f },
                { "mid", 4.0f }, { "midfreq", 2000.0f }, { "high", -12.0f }, { "highfreq", 8000.0f } }),
            factory ("Radio Voice", { { "low", -9.0f }, { "lowfreq", 120.0f },
                { "mid", 3.0f }, { "midfreq", 2000.0f }, { "high", -5.0f }, { "highfreq", 8000.0f } }),

            // Şekil / tilt.
            factory ("Smiley Face", { { "low", 5.0f }, { "lowfreq", 80.0f },
                { "mid", -3.0f }, { "midfreq", 1000.0f }, { "high", 5.0f }, { "highfreq", 10000.0f } }),
            factory ("Frown", { { "low", -5.0f }, { "lowfreq", 100.0f },
                { "mid", 4.0f }, { "midfreq", 1000.0f }, { "high", -5.0f }, { "highfreq", 8000.0f } }),
            factory ("Disco Smile", { { "low", 3.0f }, { "lowfreq", 80.0f },
                { "mid", -2.0f }, { "midfreq", 1000.0f }, { "high", 4.0f }, { "highfreq", 10000.0f } }),
            factory ("Jazz Warm", { { "low", 2.0f }, { "lowfreq", 120.0f },
                { "mid", 0.0f }, { "midfreq", 1000.0f }, { "high", -1.0f }, { "highfreq", 8000.0f } }),
            factory ("Rock Scoop", { { "low", 3.0f }, { "lowfreq", 100.0f },
                { "mid", -4.0f }, { "midfreq", 500.0f }, { "high", 3.0f }, { "highfreq", 8000.0f } }),
            factory ("Metal Scoop", { { "low", 2.0f }, { "lowfreq", 80.0f },
                { "mid", -6.0f }, { "midfreq", 800.0f }, { "high", 4.0f }, { "highfreq", 10000.0f } }),
            factory ("Hip-Hop Low", { { "low", 5.0f }, { "lowfreq", 60.0f },
                { "mid", -2.0f }, { "midfreq", 500.0f }, { "high", 1.0f }, { "highfreq", 8000.0f } }),

            // Sorun giderme.
            factory ("Mud Clean", { { "low", 0.0f }, { "lowfreq", 120.0f },
                { "mid", -5.0f }, { "midfreq", 300.0f }, { "high", 1.0f }, { "highfreq", 8000.0f } }),
            factory ("Boxiness Cut", { { "low", 0.0f }, { "lowfreq", 120.0f },
                { "mid", -5.0f }, { "midfreq", 500.0f }, { "high", 0.0f }, { "highfreq", 8000.0f } }),
            factory ("Top Tame", { { "low", 0.0f }, { "lowfreq", 120.0f },
                { "mid", 0.0f }, { "midfreq", 1000.0f }, { "high", -4.0f }, { "highfreq", 8000.0f } }),
            factory ("Air Lift", { { "low", 0.0f }, { "lowfreq", 120.0f },
                { "mid", 0.0f }, { "midfreq", 1000.0f }, { "high", 5.0f }, { "highfreq", 12000.0f } }),
        };

        presetManager = std::make_unique<Presets> ("PhlyEQ3", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}

//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyEQ3Processor();
}
