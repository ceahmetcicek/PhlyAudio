#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyGateProcessor::PhlyGateProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& params = phly::core::GateModule::getStaticType().params;

    for (size_t i = 0; i < paramValues.size(); ++i)
        paramValues[i] = parameters.getRawParameterValue (params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyGateProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::createParameterLayout (phly::core::GateModule::getStaticType());
}

void PhlyGateProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün
    // içindeki rampalardan geçer (tık yok).
    for (size_t i = 0; i < paramValues.size(); ++i)
        gateModule.setParam ((int) i, paramValues[i]->load());
}

void PhlyGateProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    gateModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyGateProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyGateProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyGateProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    gateModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyGateProcessor::createEditor()
{
    return new PhlyGateEditor (*this);
}

void PhlyGateProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyGateProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyGateProcessor::getPresetManager()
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

            //--- Genel amaçlı -----------------------------------------------------
            factory ("Gentle Gate", { { "threshold", -45.0f }, { "range", -12.0f },
                                      { "attack", 2.0f }, { "hold", 80.0f }, { "release", 250.0f } }),
            factory ("Noise Floor", { { "threshold", -55.0f }, { "range", -30.0f },
                                      { "attack", 2.0f }, { "hold", 120.0f }, { "release", 300.0f } }),
            factory ("Soft Expander", { { "threshold", -50.0f }, { "range", -12.0f },
                                        { "attack", 5.0f }, { "hold", 100.0f }, { "release", 400.0f } }),
            factory ("Pad Air", { { "threshold", -55.0f }, { "range", -15.0f },
                                  { "attack", 10.0f }, { "hold", 200.0f }, { "release", 600.0f },
                                  { "sidechain", 150.0f } }),

            //--- Davul ------------------------------------------------------------
            factory ("Drum Gate", { { "threshold", -30.0f }, { "range", -40.0f },
                                    { "attack", 0.2f }, { "hold", 30.0f }, { "release", 80.0f } }),
            factory ("Tight Drums", { { "threshold", -28.0f }, { "range", -60.0f },
                                      { "attack", 0.1f }, { "hold", 20.0f }, { "release", 60.0f } }),
            factory ("Snare Snap", { { "threshold", -32.0f }, { "range", -30.0f },
                                     { "attack", 0.1f }, { "hold", 40.0f }, { "release", 120.0f } }),
            factory ("Kick Clean", { { "threshold", -36.0f }, { "range", -24.0f },
                                     { "attack", 0.5f }, { "hold", 50.0f }, { "release", 150.0f },
                                     { "sidechain", 60.0f } }),
            factory ("Tom Gate", { { "threshold", -34.0f }, { "range", -40.0f },
                                   { "attack", 0.2f }, { "hold", 80.0f }, { "release", 200.0f } }),
            factory ("Room Chop", { { "threshold", -25.0f }, { "range", -80.0f },
                                    { "attack", 0.1f }, { "hold", 0.0f }, { "release", 20.0f } }),
            factory ("Hip Hop Chop", { { "threshold", -30.0f }, { "range", -80.0f },
                                       { "attack", 0.1f }, { "hold", 0.0f }, { "release", 40.0f } }),
            factory ("Breakbeat", { { "threshold", -32.0f }, { "range", -60.0f },
                                    { "attack", 0.1f }, { "hold", 20.0f }, { "release", 80.0f } }),
            factory ("Sidechain Kick", { { "threshold", -40.0f }, { "range", -24.0f },
                                         { "attack", 1.0f }, { "hold", 50.0f }, { "release", 120.0f },
                                         { "sidechain", 80.0f } }),

            //--- Enstrüman / vokal ------------------------------------------------
            factory ("Vocal Clean", { { "threshold", -38.0f }, { "range", -18.0f },
                                      { "attack", 0.5f }, { "hold", 60.0f }, { "release", 180.0f },
                                      { "sidechain", 120.0f } }),
            factory ("Guitar Clean", { { "threshold", -45.0f }, { "range", -40.0f },
                                       { "attack", 0.3f }, { "hold", 60.0f }, { "release", 150.0f },
                                       { "sidechain", 100.0f } }),
            factory ("Bass Tight", { { "threshold", -40.0f }, { "range", -30.0f },
                                     { "attack", 1.0f }, { "hold", 80.0f }, { "release", 200.0f },
                                     { "sidechain", 40.0f } }),
            factory ("Synth Pluck", { { "threshold", -38.0f }, { "range", -30.0f },
                                      { "attack", 0.2f }, { "hold", 30.0f }, { "release", 100.0f } }),

            //--- Ritmik / sert ----------------------------------------------------
            factory ("Stutter Gate", { { "threshold", -20.0f }, { "range", -80.0f },
                                       { "attack", 0.05f }, { "hold", 0.0f }, { "release", 10.0f } }),
            factory ("Hard Gate", { { "threshold", -35.0f }, { "range", -80.0f },
                                    { "attack", 0.05f }, { "hold", 0.0f }, { "release", 5.0f } }),
            factory ("Slow Swell Gate", { { "threshold", -45.0f }, { "range", -25.0f },
                                          { "attack", 30.0f }, { "hold", 100.0f }, { "release", 350.0f } }),
            factory ("Extreme Gate", { { "threshold", -30.0f }, { "range", -80.0f },
                                       { "attack", 0.05f }, { "hold", 10.0f }, { "release", 5.0f },
                                       { "output", -3.0f } })
        };

        presetManager = std::make_unique<Presets> ("PhlyGate", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}

//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyGateProcessor();
}
