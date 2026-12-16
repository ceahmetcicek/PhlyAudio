#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyConvolveProcessor::PhlyConvolveProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& params = phly::core::ConvolveModule::getStaticType().params;

    for (size_t i = 0; i < paramValues.size(); ++i)
        paramValues[i] = parameters.getRawParameterValue (params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyConvolveProcessor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::createParameterLayout (phly::core::ConvolveModule::getStaticType());
}

void PhlyConvolveProcessor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün
    // içindeki rampalardan geçer (tık yok).
    for (size_t i = 0; i < paramValues.size(); ++i)
        convolveModule.setParam ((int) i, paramValues[i]->load());
}

void PhlyConvolveProcessor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    syncParamsToModule();
    convolveModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyConvolveProcessor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyConvolveProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyConvolveProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();
    convolveModule.process (buffer);
}

juce::AudioProcessorEditor* PhlyConvolveProcessor::createEditor()
{
    return new PhlyConvolveEditor (*this);
}

void PhlyConvolveProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyConvolveProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyConvolveProcessor::getPresetManager()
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
            factory ("Room", { { "predelay", 10.0f }, { "lowcut", 80.0f }, { "highcut", 12000.0f } }),
            factory ("Studio Room", { { "lowcut", 40.0f }, { "highcut", 16000.0f } }),
            factory ("Hall Wide", { { "predelay", 40.0f }, { "lowcut", 100.0f }, { "highcut", 10000.0f }, { "width", 140.0f } }),
            factory ("Plate", { { "lowcut", 200.0f }, { "highcut", 9000.0f }, { "width", 120.0f } }),
            factory ("Cathedral", { { "predelay", 60.0f }, { "lowcut", 60.0f }, { "highcut", 8000.0f }, { "width", 160.0f } }),
            factory ("Tight Room", { { "lowcut", 120.0f }, { "highcut", 14000.0f }, { "width", 90.0f } }),
            factory ("Chamber", { { "predelay", 20.0f }, { "lowcut", 80.0f }, { "highcut", 11000.0f }, { "width", 110.0f } }),
            factory ("Dark Space", { { "predelay", 30.0f }, { "lowcut", 200.0f }, { "highcut", 5000.0f }, { "width", 130.0f } }),
            factory ("Bright Space", { { "predelay", 15.0f }, { "lowcut", 40.0f }, { "highcut", 18000.0f }, { "width", 140.0f } }),
            factory ("Mono Room", { { "lowcut", 60.0f }, { "highcut", 12000.0f }, { "width", 0.0f } }),
            factory ("Wide Room", { { "predelay", 10.0f }, { "lowcut", 60.0f }, { "width", 200.0f } }),
            factory ("Vocal Plate", { { "predelay", 20.0f }, { "lowcut", 250.0f }, { "highcut", 10000.0f }, { "mix", 30.0f } }),
            factory ("Drum Room", { { "lowcut", 100.0f }, { "highcut", 8000.0f }, { "mix", 25.0f } }),
            factory ("Ambient Wash", { { "predelay", 100.0f }, { "lowcut", 150.0f }, { "highcut", 7000.0f }, { "mix", 80.0f }, { "width", 160.0f } }),
            factory ("Slap Room", { { "predelay", 80.0f }, { "lowcut", 100.0f }, { "highcut", 12000.0f }, { "mix", 40.0f } }),
            factory ("Infinite", { { "predelay", 250.0f }, { "lowcut", 300.0f }, { "highcut", 4000.0f }, { "width", 180.0f } }),
        };

        presetManager = std::make_unique<Presets> ("PhlyConvolve", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}


void PhlyConvolveEditor::chooseIrFile()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        "Load impulse response", juce::File(), "*.wav;*.aif;*.aiff;*.flac");

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                  | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& chooser)
                              {
                                  const auto file = chooser.getResult();

                                  if (file.existsAsFile())
                                  {
                                      processor.loadCustomIr (file);
                                      updateIrLabel();
                                  }
                              });
}

void PhlyConvolveEditor::updateIrLabel()
{
    irLabel.setText ("IR: " + processor.getIrName(), juce::dontSendNotification);
}

//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyConvolveProcessor();
}
