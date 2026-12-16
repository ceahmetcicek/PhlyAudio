#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyCompProcessor::PhlyCompProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& params = phly::core::CompModule::getStaticType().params;

    for (size_t i = 0; i < paramValues.size(); ++i)
        paramValues[i] = parameters.getRawParameterValue (params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyCompProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::createParameterLayout (phly::core::CompModule::getStaticType());
}

void PhlyCompProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Seviye geçişleri modülün
    // içindeki 20 ms yumuşatıcılardan geçer (tık yok).
    for (size_t i = 0; i < paramValues.size(); ++i)
        compModule.setParam ((int) i, paramValues[i]->load());
}

void PhlyCompProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    compModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyCompProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyCompProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyCompProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    compModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyCompProcessor::createEditor()
{
    return new PhlyCompEditor (*this);
}

void PhlyCompProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyCompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyCompProcessor::getPresetManager()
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

            // Vokal.
            factory ("Vocal Leveler", { { "threshold", -24.0f }, { "ratio", 3.0f }, { "attack", 5.0f },
                { "release", 120.0f }, { "makeup", 4.0f } }),
            factory ("Vocal Smooth", { { "threshold", -26.0f }, { "ratio", 2.5f }, { "attack", 15.0f },
                { "release", 180.0f }, { "makeup", 3.5f } }),
            factory ("Vocal Intimate", { { "threshold", -30.0f }, { "ratio", 3.5f }, { "attack", 4.0f },
                { "release", 140.0f }, { "makeup", 5.0f } }),
            factory ("Vocal Air", { { "threshold", -20.0f }, { "ratio", 2.0f }, { "attack", 8.0f },
                { "release", 100.0f }, { "makeup", 3.0f } }),
            factory ("Podcast Voice", { { "threshold", -28.0f }, { "ratio", 3.0f }, { "attack", 6.0f },
                { "release", 140.0f }, { "makeup", 5.0f } }),
            factory ("Voice Over", { { "threshold", -24.0f }, { "ratio", 4.0f }, { "attack", 3.0f },
                { "release", 90.0f }, { "makeup", 4.0f } }),

            // Davul / perküsyon.
            factory ("Punchy Drums", { { "threshold", -18.0f }, { "ratio", 4.0f }, { "attack", 25.0f },
                { "release", 80.0f }, { "makeup", 3.0f } }),
            factory ("Drum Smash", { { "threshold", -30.0f }, { "ratio", 8.0f }, { "attack", 1.0f },
                { "release", 70.0f }, { "makeup", 7.0f } }),
            factory ("Kick Control", { { "threshold", -20.0f }, { "ratio", 4.0f }, { "attack", 12.0f },
                { "release", 120.0f }, { "makeup", 2.0f } }),
            factory ("Snare Snap", { { "threshold", -22.0f }, { "ratio", 3.5f }, { "attack", 2.0f },
                { "release", 140.0f }, { "makeup", 3.0f } }),
            factory ("Room Crush", { { "threshold", -32.0f }, { "ratio", 12.0f }, { "attack", 0.5f },
                { "release", 60.0f }, { "makeup", 9.0f } }),
            factory ("Loop Glue", { { "threshold", -20.0f }, { "ratio", 3.0f }, { "attack", 15.0f },
                { "release", 140.0f }, { "makeup", 2.0f } }),

            // Bus / master.
            factory ("Gentle Bus Glue", { { "threshold", -20.0f }, { "ratio", 2.0f }, { "attack", 30.0f },
                { "release", 200.0f }, { "makeup", 2.0f } }),
            factory ("Mix Bus Glue", { { "threshold", -16.0f }, { "ratio", 2.0f }, { "attack", 30.0f },
                { "release", 250.0f }, { "makeup", 1.5f } }),
            factory ("Master Glue", { { "threshold", -12.0f }, { "ratio", 1.5f }, { "attack", 20.0f },
                { "release", 300.0f }, { "makeup", 1.0f } }),
            factory ("Console Glue", { { "threshold", -18.0f }, { "ratio", 2.5f }, { "attack", 10.0f },
                { "release", 180.0f }, { "makeup", 1.5f } }),

            // Bas.
            factory ("Bass Control", { { "threshold", -22.0f }, { "ratio", 4.0f }, { "attack", 20.0f },
                { "release", 160.0f }, { "makeup", 4.0f } }),
            factory ("Sub Tame", { { "threshold", -30.0f }, { "ratio", 6.0f }, { "attack", 30.0f },
                { "release", 220.0f }, { "makeup", 2.0f } }),
            factory ("Funk Bass", { { "threshold", -24.0f }, { "ratio", 5.0f }, { "attack", 2.0f },
                { "release", 80.0f }, { "makeup", 5.0f } }),

            // Gitar / akustik.
            factory ("Acoustic Glue", { { "threshold", -22.0f }, { "ratio", 2.0f }, { "attack", 25.0f },
                { "release", 200.0f }, { "makeup", 2.0f } }),
            factory ("Electric Bite", { { "threshold", -18.0f }, { "ratio", 4.0f }, { "attack", 5.0f },
                { "release", 100.0f }, { "makeup", 3.0f } }),

            // Tuşlı / yaylı.
            factory ("Piano Balance", { { "threshold", -20.0f }, { "ratio", 2.5f }, { "attack", 20.0f },
                { "release", 220.0f }, { "makeup", 2.0f } }),
            factory ("String Bed", { { "threshold", -18.0f }, { "ratio", 2.0f }, { "attack", 40.0f },
                { "release", 280.0f }, { "makeup", 1.5f } }),

            // Koruma / karakter.
            factory ("Peak Catcher", { { "threshold", -6.0f }, { "ratio", 20.0f }, { "attack", 0.5f },
                { "release", 60.0f }, { "makeup", 0.0f } }),
            factory ("Safety Net", { { "threshold", -8.0f }, { "ratio", 20.0f }, { "attack", 0.2f },
                { "release", 40.0f }, { "makeup", 0.0f } }),
            factory ("Transient Tamer", { { "threshold", -15.0f }, { "ratio", 6.0f }, { "attack", 0.5f },
                { "release", 90.0f }, { "makeup", 2.0f } }),
            factory ("Gentle Touch", { { "threshold", -10.0f }, { "ratio", 1.5f }, { "attack", 50.0f },
                { "release", 400.0f }, { "makeup", 0.0f } }),
            factory ("Wall of Sound", { { "threshold", -35.0f }, { "ratio", 15.0f }, { "attack", 1.0f },
                { "release", 120.0f }, { "makeup", 10.0f } }),
            factory ("Pump It", { { "threshold", -28.0f }, { "ratio", 10.0f }, { "attack", 30.0f },
                { "release", 60.0f }, { "makeup", 6.0f } }),
        };

        presetManager = std::make_unique<Presets> ("PhlyComp", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}

//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyCompProcessor();
}
