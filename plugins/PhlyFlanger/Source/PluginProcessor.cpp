#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyFlangerProcessor::PhlyFlangerProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& params = phly::core::FlangerModule::getStaticType().params;

    for (size_t i = 0; i < paramValues.size(); ++i)
        paramValues[i] = parameters.getRawParameterValue (params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyFlangerProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::createParameterLayout (phly::core::FlangerModule::getStaticType());
}

void PhlyFlangerProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün
    // içindeki 20 ms yumuşatıcılardan geçer (tık yok).
    for (size_t i = 0; i < paramValues.size(); ++i)
        flangerModule.setParam ((int) i, paramValues[i]->load());
}

void PhlyFlangerProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    flangerModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyFlangerProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyFlangerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyFlangerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    flangerModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyFlangerProcessor::createEditor()
{
    return new PhlyFlangerEditor (*this);
}

void PhlyFlangerProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyFlangerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyFlangerProcessor::getPresetManager()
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

            //--- Klasik flanger -------------------------------------------------
            factory ("Classic Flange", { { "rate", 0.25f }, { "depth", 80.0f }, { "delay", 2.5f },
                                         { "feedback", 60.0f } }),
            factory ("Jet Sweep", { { "rate", 0.12f }, { "depth", 100.0f }, { "delay", 4.0f },
                                    { "feedback", 90.0f }, { "spread", 70.0f } }),
            factory ("Slow Jet", { { "rate", 0.05f }, { "depth", 100.0f }, { "delay", 6.0f },
                                   { "feedback", 85.0f } }),
            factory ("Tight Flange", { { "rate", 0.4f }, { "depth", 60.0f }, { "delay", 1.2f },
                                       { "feedback", 50.0f } }),

            //--- Negatif geri besleme (ici bos / hollow) --------------------------
            factory ("Hollow Sweep", { { "rate", 0.2f }, { "depth", 85.0f }, { "delay", 3.0f },
                                       { "feedback", -75.0f } }),
            factory ("Inverted Jet", { { "rate", 0.3f }, { "depth", 100.0f }, { "delay", 5.0f },
                                       { "feedback", -90.0f }, { "spread", 80.0f } }),
            factory ("Thin Metal", { { "rate", 0.6f }, { "depth", 70.0f }, { "delay", 0.8f },
                                     { "feedback", -60.0f } }),

            //--- Enstruman -------------------------------------------------------
            factory ("Guitar Flange", { { "rate", 0.35f }, { "depth", 75.0f }, { "delay", 2.0f },
                                        { "feedback", 55.0f }, { "mix", 45.0f } }),
            factory ("Bass Flange", { { "rate", 0.2f }, { "depth", 50.0f }, { "delay", 4.5f },
                                      { "feedback", 40.0f }, { "mix", 35.0f } }),
            factory ("Drum Whoosh", { { "rate", 0.08f }, { "depth", 100.0f }, { "delay", 7.0f },
                                      { "feedback", 70.0f }, { "mix", 55.0f } }),
            factory ("Synth Sweep", { { "rate", 0.15f }, { "depth", 95.0f }, { "delay", 3.5f },
                                      { "feedback", 80.0f }, { "spread", 90.0f } }),

            //--- Hizli / titresim --------------------------------------------------
            factory ("Fast Warble", { { "rate", 4.0f }, { "depth", 45.0f }, { "delay", 1.5f },
                                      { "feedback", 35.0f } }),
            factory ("Chorus-ish", { { "rate", 0.8f }, { "depth", 40.0f }, { "delay", 8.0f },
                                     { "feedback", 15.0f }, { "mix", 40.0f } }),
            factory ("Vibrato Edge", { { "rate", 5.5f }, { "depth", 35.0f }, { "delay", 2.0f },
                                       { "feedback", 0.0f }, { "mix", 100.0f } }),

            //--- Ince dokunus --------------------------------------------------------
            factory ("Subtle Motion", { { "rate", 0.1f }, { "depth", 35.0f }, { "delay", 5.0f },
                                        { "feedback", 25.0f }, { "mix", 25.0f } }),
            factory ("Stereo Air", { { "rate", 0.18f }, { "depth", 55.0f }, { "delay", 6.5f },
                                     { "feedback", 20.0f }, { "spread", 100.0f }, { "mix", 30.0f } }),
            factory ("Glue Flange", { { "rate", 0.07f }, { "depth", 30.0f }, { "delay", 9.0f },
                                      { "feedback", 30.0f }, { "mix", 22.0f } }),

            //--- Mono uyumlu ----------------------------------------------------------
            factory ("Mono Classic", { { "rate", 0.25f }, { "depth", 80.0f }, { "delay", 2.5f },
                                       { "feedback", 60.0f }, { "spread", 0.0f } }),
            factory ("Mono Hollow", { { "rate", 0.2f }, { "depth", 85.0f }, { "delay", 3.0f },
                                      { "feedback", -75.0f }, { "spread", 0.0f } }),

            //--- Ozel -------------------------------------------------------------------
            factory ("Static Comb", { { "rate", 0.02f }, { "depth", 0.0f }, { "delay", 1.0f },
                                      { "feedback", 85.0f }, { "mix", 50.0f } }),
            factory ("Extreme Jet", { { "rate", 0.3f }, { "depth", 100.0f }, { "delay", 2.0f },
                                      { "feedback", 95.0f }, { "spread", 100.0f },
                                      { "mix", 60.0f }, { "output", -3.0f } })
        };

        presetManager = std::make_unique<Presets> ("PhlyFlanger", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}

//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyFlangerProcessor();
}
