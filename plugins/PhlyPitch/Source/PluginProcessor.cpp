#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyPitchProcessor::PhlyPitchProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& params = phly::core::PitchModule::getStaticType().params;

    for (size_t i = 0; i < paramValues.size(); ++i)
        paramValues[i] = parameters.getRawParameterValue (params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyPitchProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::createParameterLayout (phly::core::PitchModule::getStaticType());
}

void PhlyPitchProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün
    // içindeki rampalardan geçer (tık yok).
    for (size_t i = 0; i < paramValues.size(); ++i)
        pitchModule.setParam ((int) i, paramValues[i]->load());
}

void PhlyPitchProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    pitchModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyPitchProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyPitchProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyPitchProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    pitchModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyPitchProcessor::createEditor()
{
    return new PhlyPitchEditor (*this);
}

void PhlyPitchProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyPitchProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyPitchProcessor::getPresetManager()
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
            factory ("Octave Up", { { "semitones", 12.0f }, { "window", 40.0f } }),
            factory ("Octave Down", { { "semitones", -12.0f }, { "window", 60.0f }, { "tone", 12000.0f } }),
            factory ("Fifth Up", { { "semitones", 7.0f }, { "window", 50.0f } }),
            factory ("Fourth Down", { { "semitones", -5.0f }, { "window", 60.0f } }),
            factory ("Chorus Wide", { { "cents", 12.0f }, { "window", 30.0f }, { "mix", 50.0f } }),
            factory ("Detune Subtle", { { "cents", 8.0f }, { "window", 40.0f }, { "mix", 30.0f } }),
            factory ("Detune Wide", { { "cents", 20.0f }, { "window", 30.0f }, { "mix", 50.0f } }),
            factory ("Harmony 3rd", { { "semitones", 4.0f }, { "window", 45.0f }, { "mix", 40.0f } }),
            factory ("Harmony 5th", { { "semitones", 7.0f }, { "window", 45.0f }, { "mix", 40.0f } }),
            factory ("Bass Octave", { { "semitones", -12.0f }, { "window", 80.0f }, { "tone", 8000.0f }, { "mix", 60.0f } }),
            factory ("Vocal Double", { { "cents", -9.0f }, { "window", 25.0f }, { "mix", 35.0f } }),
            factory ("Formant Shift", { { "semitones", 12.0f }, { "tone", 8000.0f }, { "window", 30.0f } }),
            factory ("Lo-Fi Pitch", { { "semitones", -7.0f }, { "window", 15.0f }, { "tone", 4000.0f }, { "mix", 80.0f } }),
            factory ("Clean Octave", { { "semitones", 12.0f }, { "window", 80.0f }, { "tone", 20000.0f } }),
            factory ("Extreme", { { "semitones", 24.0f }, { "window", 20.0f } }),
            factory ("Whisper Shift", { { "semitones", -24.0f }, { "window", 90.0f }, { "tone", 6000.0f }, { "mix", 70.0f } }),
        };

        presetManager = std::make_unique<Presets> ("PhlyPitch", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}


//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyPitchProcessor();
}
