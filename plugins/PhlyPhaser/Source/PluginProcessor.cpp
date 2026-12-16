#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyPhaserProcessor::PhlyPhaserProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& params = phly::core::PhaserModule::getStaticType().params;

    for (size_t i = 0; i < paramValues.size(); ++i)
        paramValues[i] = parameters.getRawParameterValue (params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyPhaserProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::createParameterLayout (phly::core::PhaserModule::getStaticType());
}

void PhlyPhaserProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün
    // içindeki 20 ms yumuşatıcılardan geçer (tık yok).
    for (size_t i = 0; i < paramValues.size(); ++i)
        phaserModule.setParam ((int) i, paramValues[i]->load());
}

void PhlyPhaserProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    phaserModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyPhaserProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyPhaserProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyPhaserProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    phaserModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyPhaserProcessor::createEditor()
{
    return new PhlyPhaserEditor (*this);
}

void PhlyPhaserProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyPhaserProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyPhaserProcessor::getPresetManager()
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

            //--- Klasik faz ----------------------------------------------------
            factory ("Classic Phaser", { { "rate", 0.4f }, { "depth", 70.0f }, { "feedback", 40.0f } }),
            factory ("Slow Sweep", { { "rate", 0.1f }, { "depth", 85.0f }, { "feedback", 45.0f } }),
            factory ("Deep Sweep", { { "rate", 0.25f }, { "depth", 100.0f }, { "stages", 2.0f },
                                     { "feedback", 60.0f }, { "spread", 80.0f } }),
            factory ("Four Stage", { { "stages", 0.0f }, { "rate", 0.5f }, { "depth", 60.0f },
                                     { "feedback", 30.0f } }),

            //--- Gitar / klavye -------------------------------------------------
            factory ("Guitar Phase", { { "rate", 0.45f }, { "depth", 65.0f }, { "centre", 900.0f },
                                       { "feedback", 50.0f }, { "mix", 45.0f } }),
            factory ("Rhodes Swirl", { { "rate", 0.3f }, { "depth", 55.0f }, { "centre", 600.0f },
                                       { "spread", 85.0f }, { "mix", 50.0f } }),
            factory ("Clav Funk", { { "rate", 1.6f }, { "depth", 75.0f }, { "centre", 1200.0f },
                                    { "feedback", 65.0f }, { "mix", 55.0f } }),
            factory ("Warm Wash", { { "rate", 0.12f }, { "depth", 90.0f }, { "centre", 500.0f },
                                    { "stages", 2.0f }, { "mix", 50.0f } }),

            //--- Hizli / ritmik --------------------------------------------------
            factory ("Fast Swirl", { { "rate", 3.5f }, { "depth", 60.0f }, { "feedback", 55.0f } }),
            factory ("Vibrato-ish", { { "rate", 5.0f }, { "depth", 40.0f }, { "mix", 100.0f } }),
            factory ("Jet Flange", { { "rate", 0.2f }, { "depth", 100.0f }, { "stages", 2.0f },
                                     { "feedback", 95.0f }, { "centre", 400.0f }, { "mix", 50.0f } }),
            factory ("Pulse Phase", { { "rate", 2.2f }, { "depth", 80.0f }, { "feedback", 70.0f },
                                      { "spread", 100.0f } }),

            //--- Ince dokunus ------------------------------------------------------
            factory ("Subtle Motion", { { "rate", 0.18f }, { "depth", 35.0f }, { "feedback", 20.0f },
                                        { "mix", 30.0f } }),
            factory ("Stereo Shimmer", { { "rate", 0.22f }, { "depth", 50.0f }, { "spread", 100.0f },
                                         { "mix", 35.0f } }),
            factory ("Bass Phase", { { "rate", 0.35f }, { "depth", 45.0f }, { "centre", 250.0f },
                                     { "feedback", 35.0f }, { "mix", 35.0f } }),
            factory ("Air Phase", { { "rate", 0.28f }, { "depth", 55.0f }, { "centre", 3000.0f },
                                    { "mix", 40.0f } }),

            //--- Mono uyumlu --------------------------------------------------------
            factory ("Mono Classic", { { "rate", 0.4f }, { "depth", 70.0f }, { "spread", 0.0f },
                                       { "feedback", 45.0f } }),
            factory ("Mono Deep", { { "rate", 0.15f }, { "depth", 95.0f }, { "spread", 0.0f },
                                    { "stages", 2.0f }, { "feedback", 60.0f } }),

            //--- Karakterli ----------------------------------------------------------
            factory ("Resonant Peak", { { "feedback", 90.0f }, { "depth", 70.0f }, { "centre", 800.0f },
                                        { "rate", 0.3f }, { "mix", 55.0f } }),
            factory ("Static Notch", { { "rate", 0.02f }, { "depth", 0.0f }, { "feedback", 75.0f },
                                       { "centre", 1000.0f }, { "mix", 50.0f } }),
            factory ("Wide Drift", { { "rate", 0.07f }, { "depth", 100.0f }, { "spread", 100.0f },
                                     { "stages", 2.0f }, { "mix", 45.0f } })
        };

        presetManager = std::make_unique<Presets> ("PhlyPhaser", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}

//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyPhaserProcessor();
}
