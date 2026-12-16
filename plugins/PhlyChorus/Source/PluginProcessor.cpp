#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyChorusProcessor::PhlyChorusProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& params = phly::core::ChorusModule::getStaticType().params;

    for (size_t i = 0; i < paramValues.size(); ++i)
        paramValues[i] = parameters.getRawParameterValue (params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyChorusProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::createParameterLayout (phly::core::ChorusModule::getStaticType());
}

void PhlyChorusProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün
    // içindeki 20 ms yumuşatıcılardan geçer (tık yok).
    for (size_t i = 0; i < paramValues.size(); ++i)
        chorusModule.setParam ((int) i, paramValues[i]->load());
}

void PhlyChorusProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    chorusModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyChorusProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyChorusProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyChorusProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    chorusModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyChorusProcessor::createEditor()
{
    return new PhlyChorusEditor (*this);
}

void PhlyChorusProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyChorusProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyChorusProcessor::getPresetManager()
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

            //--- Klasik koro ---------------------------------------------------
            factory ("Classic Chorus", { { "rate", 0.6f }, { "depth", 45.0f }, { "mix", 50.0f } }),
            factory ("Subtle Thicken", { { "rate", 0.35f }, { "depth", 25.0f }, { "mix", 30.0f } }),
            factory ("Rich Chorus", { { "rate", 0.8f }, { "depth", 60.0f }, { "voices", 1.0f }, { "mix", 55.0f } }),
            factory ("Slow Drift", { { "rate", 0.12f }, { "depth", 70.0f }, { "mix", 45.0f } }),

            //--- Ensemble (cok ses) ---------------------------------------------
            factory ("Wide Ensemble", { { "rate", 0.5f }, { "depth", 55.0f }, { "voices", 2.0f },
                                        { "spread", 100.0f }, { "mix", 60.0f } }),
            factory ("String Machine", { { "rate", 0.9f }, { "depth", 65.0f }, { "voices", 2.0f },
                                         { "spread", 90.0f }, { "mix", 70.0f } }),
            factory ("Vintage Ensemble", { { "rate", 1.4f }, { "depth", 50.0f }, { "voices", 2.0f },
                                           { "spread", 80.0f }, { "mix", 55.0f } }),
            factory ("Huge Pad", { { "rate", 0.25f }, { "depth", 80.0f }, { "voices", 2.0f },
                                   { "spread", 100.0f }, { "mix", 65.0f } }),

            //--- Enstruman odakli ------------------------------------------------
            factory ("Clean Guitar", { { "rate", 0.7f }, { "depth", 35.0f }, { "spread", 60.0f }, { "mix", 40.0f } }),
            factory ("Jazz Chorus", { { "rate", 0.45f }, { "depth", 40.0f }, { "spread", 75.0f }, { "mix", 45.0f } }),
            factory ("Bass Widener", { { "rate", 0.3f }, { "depth", 20.0f }, { "spread", 45.0f }, { "mix", 25.0f } }),
            factory ("Rhodes Shimmer", { { "rate", 0.55f }, { "depth", 50.0f }, { "voices", 1.0f },
                                         { "spread", 85.0f }, { "mix", 50.0f } }),
            factory ("Vocal Double", { { "rate", 0.22f }, { "depth", 18.0f }, { "spread", 70.0f }, { "mix", 28.0f } }),
            factory ("Synth Lead Thick", { { "rate", 0.65f }, { "depth", 45.0f }, { "voices", 1.0f }, { "mix", 48.0f } }),

            //--- Hizli / karakterli ----------------------------------------------
            factory ("Leslie-ish", { { "rate", 5.5f }, { "depth", 35.0f }, { "spread", 90.0f }, { "mix", 50.0f } }),
            factory ("Fast Warble", { { "rate", 3.2f }, { "depth", 55.0f }, { "mix", 45.0f } }),
            factory ("Seasick", { { "rate", 1.8f }, { "depth", 100.0f }, { "mix", 60.0f } }),
            factory ("Detune Drift", { { "rate", 0.08f }, { "depth", 100.0f }, { "voices", 2.0f }, { "mix", 50.0f } }),

            //--- Mono uyumlu (yayilim kapali) -------------------------------------
            factory ("Mono Thicken", { { "rate", 0.5f }, { "depth", 40.0f }, { "spread", 0.0f }, { "mix", 40.0f } }),
            factory ("Mono Vintage", { { "rate", 1.1f }, { "depth", 50.0f }, { "spread", 0.0f }, { "mix", 50.0f } }),

            //--- Ince dokunus -------------------------------------------------------
            factory ("Air Movement", { { "rate", 0.18f }, { "depth", 30.0f }, { "spread", 100.0f }, { "mix", 20.0f } }),
            factory ("Stereo Glue", { { "rate", 0.4f }, { "depth", 22.0f }, { "voices", 2.0f },
                                      { "spread", 55.0f }, { "mix", 22.0f } }),
            factory ("Wash", { { "rate", 0.3f }, { "depth", 85.0f }, { "voices", 2.0f },
                               { "spread", 100.0f }, { "mix", 100.0f }, { "output", -2.0f } })
        };

        presetManager = std::make_unique<Presets> ("PhlyChorus", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}

//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyChorusProcessor();
}
