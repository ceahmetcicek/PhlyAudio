#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyCrushProcessor::PhlyCrushProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& params = phly::core::CrushModule::getStaticType().params;

    for (size_t i = 0; i < paramValues.size(); ++i)
        paramValues[i] = parameters.getRawParameterValue (params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyCrushProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::createParameterLayout (phly::core::CrushModule::getStaticType());
}

void PhlyCrushProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün
    // içindeki 20 ms yumuşatıcılardan geçer (tık yok).
    for (size_t i = 0; i < paramValues.size(); ++i)
        crushModule.setParam ((int) i, paramValues[i]->load());
}

void PhlyCrushProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    crushModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyCrushProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyCrushProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyCrushProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    crushModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyCrushProcessor::createEditor()
{
    return new PhlyCrushEditor (*this);
}

void PhlyCrushProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyCrushProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyCrushProcessor::getPresetManager()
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

            //--- Hafif: renk katar, bozmaz ------------------------------------
            factory ("Vintage Sheen", { { "bits", 12.0f }, { "rate", 32000.0f }, { "mix", 60.0f } }),
            factory ("Tape Hiss Bed", { { "bits", 11.0f }, { "rate", 24000.0f }, { "tone", 9000.0f }, { "mix", 45.0f } }),
            factory ("Soft Digital", { { "bits", 13.0f }, { "rate", 28000.0f }, { "mix", 50.0f } }),
            factory ("Subtle Grit", { { "drive", 4.0f }, { "bits", 12.0f }, { "mix", 35.0f } }),

            //--- Klasik sampler oranları --------------------------------------
            factory ("12 Bit Sampler", { { "bits", 12.0f }, { "rate", 26040.0f }, { "tone", 12000.0f } }),
            factory ("8 Bit Sampler", { { "bits", 8.0f }, { "rate", 22050.0f }, { "tone", 8000.0f } }),
            factory ("Phone Line", { { "bits", 8.0f }, { "rate", 8000.0f }, { "tone", 3400.0f } }),
            factory ("AM Radio", { { "bits", 7.0f }, { "rate", 11025.0f }, { "tone", 4500.0f }, { "output", 1.0f } }),
            factory ("Answering Machine", { { "bits", 6.0f }, { "rate", 8000.0f }, { "tone", 2800.0f }, { "drive", 6.0f } }),

            //--- Lo-fi beat --------------------------------------------------
            factory ("Dusty Drums", { { "bits", 9.0f }, { "rate", 16000.0f }, { "tone", 7000.0f }, { "mix", 80.0f } }),
            factory ("Crunchy Loop", { { "drive", 6.0f }, { "bits", 7.0f }, { "rate", 14000.0f }, { "tone", 6000.0f } }),
            factory ("Boom Bap", { { "bits", 10.0f }, { "rate", 20000.0f }, { "tone", 9500.0f }, { "mix", 70.0f } }),
            factory ("Cassette Bus", { { "drive", 3.0f }, { "bits", 11.0f }, { "rate", 18000.0f }, { "tone", 8500.0f }, { "mix", 55.0f } }),

            //--- Sert: ses tasarimi -------------------------------------------
            factory ("Hard Crush", { { "drive", 10.0f }, { "bits", 4.0f }, { "rate", 9000.0f }, { "output", -3.0f } }),
            factory ("Bit Ruin", { { "drive", 14.0f }, { "bits", 3.0f }, { "rate", 6000.0f }, { "tone", 6000.0f }, { "output", -5.0f } }),
            factory ("Alias Scream", { { "drive", 8.0f }, { "bits", 6.0f }, { "rate", 3500.0f }, { "output", -3.0f } }),
            factory ("One Bit", { { "drive", 6.0f }, { "bits", 1.0f }, { "rate", 12000.0f }, { "tone", 5000.0f }, { "output", -9.0f } }),
            factory ("Ring Mod Rate", { { "bits", 10.0f }, { "rate", 1200.0f }, { "tone", 7000.0f }, { "output", -2.0f } }),
            factory ("Sub Rate Growl", { { "drive", 9.0f }, { "bits", 5.0f }, { "rate", 700.0f }, { "tone", 4000.0f }, { "output", -4.0f } }),

            //--- Paralel kullanim ---------------------------------------------
            factory ("Parallel Dirt", { { "drive", 12.0f }, { "bits", 5.0f }, { "rate", 10000.0f }, { "mix", 30.0f } }),
            factory ("Parallel Sparkle", { { "bits", 9.0f }, { "rate", 30000.0f }, { "mix", 25.0f }, { "output", 1.0f } }),
            factory ("Glue Crush", { { "drive", 5.0f }, { "bits", 10.0f }, { "rate", 22000.0f }, { "mix", 40.0f } }),

            //--- Ton odakli ----------------------------------------------------
            factory ("Dark Lo-Fi", { { "bits", 9.0f }, { "rate", 15000.0f }, { "tone", 2500.0f }, { "mix", 75.0f } }),
            factory ("Bright Bits", { { "bits", 8.0f }, { "rate", 20000.0f }, { "tone", 20000.0f }, { "output", -2.0f } }),
            factory ("Muffled Memory", { { "bits", 7.0f }, { "rate", 12000.0f }, { "tone", 1800.0f }, { "drive", 4.0f } }),
            factory ("Telephone Vox", { { "bits", 9.0f }, { "rate", 8000.0f }, { "tone", 3000.0f }, { "mix", 90.0f } }),

            //--- Ritmik / ozel --------------------------------------------------
            factory ("Stepped Pad", { { "bits", 11.0f }, { "rate", 2400.0f }, { "tone", 6000.0f }, { "mix", 60.0f } }),
            factory ("Console Error", { { "drive", 16.0f }, { "bits", 2.0f }, { "rate", 5000.0f }, { "tone", 7000.0f }, { "output", -7.0f } }),
            factory ("Lo-Fi Keys", { { "bits", 10.0f }, { "rate", 17000.0f }, { "tone", 7500.0f }, { "mix", 65.0f } })
        };

        presetManager = std::make_unique<Presets> ("PhlyCrush", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}

//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyCrushProcessor();
}
