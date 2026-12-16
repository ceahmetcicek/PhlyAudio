#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyDriveProcessor::PhlyDriveProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& params = phly::core::DriveModule::getStaticType().params;

    for (size_t i = 0; i < paramValues.size(); ++i)
        paramValues[i] = parameters.getRawParameterValue (params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyDriveProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::createParameterLayout (phly::core::DriveModule::getStaticType());
}

void PhlyDriveProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün
    // içindeki 20 ms yumuşatıcılardan geçer (tık yok).
    for (size_t i = 0; i < paramValues.size(); ++i)
        driveModule.setParam ((int) i, paramValues[i]->load());
}

void PhlyDriveProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    driveModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyDriveProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyDriveProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyDriveProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    driveModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyDriveProcessor::createEditor()
{
    return new PhlyDriveEditor (*this);
}

void PhlyDriveProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyDriveProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyDriveProcessor::getPresetManager()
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

            // Tube: sıcak, asimetrik.
            factory ("Warm Tube", { { "drive", 9.0f }, { "character", 0.0f }, { "tone", -20.0f } }),
            factory ("Clean Boost", { { "drive", 3.0f }, { "character", 0.0f }, { "tone", 0.0f }, { "output", 2.0f } }),
            factory ("Subtle Tube", { { "drive", 4.0f }, { "character", 0.0f }, { "tone", -10.0f } }),
            factory ("Tube Warmth", { { "drive", 6.0f }, { "character", 0.0f }, { "tone", -25.0f }, { "output", -1.0f } }),
            factory ("Tube Saturation", { { "drive", 10.0f }, { "character", 0.0f }, { "tone", -15.0f }, { "output", -2.0f } }),
            factory ("Tube Crunch", { { "drive", 16.0f }, { "character", 0.0f }, { "tone", 10.0f }, { "output", -4.0f } }),
            factory ("Tube Lead", { { "drive", 20.0f }, { "character", 0.0f }, { "tone", 15.0f }, { "output", -6.0f } }),

            // Tape: yumuşak, simetrik.
            factory ("Tape Glue", { { "drive", 6.0f }, { "character", 1.0f }, { "mix", 80.0f } }),
            factory ("Tape Warmth", { { "drive", 4.0f }, { "character", 1.0f }, { "tone", -20.0f } }),
            factory ("Tape Sat", { { "drive", 9.0f }, { "character", 1.0f }, { "tone", -5.0f }, { "output", -1.0f } }),
            factory ("Tape Crunch", { { "drive", 14.0f }, { "character", 1.0f }, { "tone", 10.0f }, { "output", -3.0f } }),
            factory ("Tape Slap", { { "drive", 12.0f }, { "character", 1.0f }, { "tone", 20.0f },
                { "mix", 60.0f }, { "output", -2.0f } }),
            factory ("Tape Parallel", { { "drive", 10.0f }, { "character", 1.0f }, { "tone", -5.0f }, { "mix", 40.0f } }),

            // Hard: agresif, keskin.
            factory ("Crunch", { { "drive", 15.0f }, { "character", 2.0f }, { "tone", 20.0f }, { "output", -3.0f } }),
            factory ("Hard Clip", { { "drive", 8.0f }, { "character", 2.0f }, { "tone", 0.0f }, { "output", -3.0f } }),
            factory ("Hard Crunch", { { "drive", 12.0f }, { "character", 2.0f }, { "tone", 10.0f }, { "output", -4.0f } }),
            factory ("Hard Distortion", { { "drive", 18.0f }, { "character", 2.0f }, { "tone", 0.0f }, { "output", -6.0f } }),
            factory ("Hard Lead", { { "drive", 22.0f }, { "character", 2.0f }, { "tone", 15.0f }, { "output", -8.0f } }),
            factory ("Fuzz Wall", { { "drive", 24.0f }, { "character", 2.0f }, { "tone", 0.0f }, { "output", -10.0f } }),

            // Enstrüman / bus odaklı.
            factory ("Bass Drive", { { "drive", 8.0f }, { "character", 0.0f }, { "tone", -35.0f },
                { "mix", 60.0f }, { "output", -1.0f } }),
            factory ("Bass Grit", { { "drive", 12.0f }, { "character", 1.0f }, { "tone", -20.0f },
                { "mix", 50.0f }, { "output", -2.0f } }),
            factory ("Drum Drive", { { "drive", 6.0f }, { "character", 1.0f }, { "tone", 10.0f }, { "mix", 40.0f } }),
            factory ("Drum Crush", { { "drive", 16.0f }, { "character", 2.0f }, { "tone", 20.0f },
                { "mix", 50.0f }, { "output", -5.0f } }),
            factory ("Vocal Edge", { { "drive", 5.0f }, { "character", 0.0f }, { "tone", 5.0f }, { "mix", 30.0f } }),
            factory ("Vocal Warmth", { { "drive", 3.0f }, { "character", 0.0f }, { "tone", -15.0f }, { "mix", 25.0f } }),
            factory ("Guitar Bite", { { "drive", 10.0f }, { "character", 1.0f }, { "tone", 25.0f }, { "output", -1.0f } }),
            factory ("Guitar Scream", { { "drive", 20.0f }, { "character", 0.0f }, { "tone", 20.0f }, { "output", -6.0f } }),
            factory ("Synth Thicken", { { "drive", 7.0f }, { "character", 0.0f }, { "tone", -10.0f },
                { "mix", 45.0f }, { "output", -1.0f } }),

            // Paralel / düşük mix.
            factory ("Parallel Grit", { { "drive", 18.0f }, { "character", 0.0f }, { "mix", 35.0f } }),
            factory ("Parallel Warmth", { { "drive", 12.0f }, { "character", 0.0f }, { "tone", -10.0f }, { "mix", 30.0f } }),
            factory ("Parallel Crush", { { "drive", 20.0f }, { "character", 2.0f }, { "mix", 35.0f }, { "output", -4.0f } }),
            factory ("Mix Bus Glue", { { "drive", 2.0f }, { "character", 1.0f }, { "tone", -5.0f }, { "mix", 20.0f } }),
            factory ("Master Warmth", { { "drive", 2.0f }, { "character", 0.0f }, { "tone", -10.0f }, { "mix", 15.0f } }),

            // Lo-fi / efekt.
            factory ("Lo-Fi Crush", { { "drive", 14.0f }, { "character", 2.0f }, { "tone", -20.0f },
                { "mix", 70.0f }, { "output", -4.0f } }),
            factory ("Radio Grit", { { "drive", 18.0f }, { "character", 2.0f }, { "tone", 35.0f },
                { "mix", 30.0f }, { "output", -2.0f } }),
        };

        presetManager = std::make_unique<Presets> ("PhlyDrive", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}

//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyDriveProcessor();
}
