#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
PhlyEQ8Processor::PhlyEQ8Processor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    const auto& params = phly::core::Eq8Module::getStaticType().params;
    jassert (params.size() == paramValues.size()); // tanım ile köprü aynı boyda olmalı

    for (size_t i = 0; i < paramValues.size(); ++i)
        paramValues[i] = parameters.getRawParameterValue (params[i].id);
}

juce::AudioProcessorValueTreeState::ParameterLayout PhlyEQ8Processor::createParameterLayout()
{
    // Düzen modül tanımından üretilir: aralıklar, skew, metin biçimleri ve
    // varsayılanlar phly_core'daki tek doğruluk kaynağında yaşar.
    return phly::core::createParameterLayout (phly::core::Eq8Module::getStaticType());
}

void PhlyEQ8Processor::syncParamsToModule()
{
    // APVTS -> modül köprüsü: blok başında bir kez. Geçişler modülün
    // içindeki 20 ms yumuşatıcılardan geçer (tık yok).
    for (size_t i = 0; i < paramValues.size(); ++i)
        eqModule.setParam ((int) i, paramValues[i]->load());
}

void PhlyEQ8Processor::prepareToPlay (double sampleRate, int samplesPerBlockExpected)
{
    preparedSampleRate.store (sampleRate);
    syncParamsToModule();
    eqModule.prepare (sampleRate, samplesPerBlockExpected);
}

void PhlyEQ8Processor::releaseResources()
{
    // Temizlenecek özel kaynak yok.
}

bool PhlyEQ8Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Giriş ve çıkış aynı olmalı; mono-mono veya stereo-stereo kabul edilir.
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainIn != mainOut)
        return false;

    return mainIn == juce::AudioChannelSet::mono()
        || mainIn == juce::AudioChannelSet::stereo();
}

void PhlyEQ8Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages); // MIDI kullanmıyoruz.

    // Denormal sayılar CPU'yu yorabilir; işlem boyunca bastırılır.
    juce::ScopedNoDenormals noDenormals;

    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    // Sesi modül çekirdeği işler (PhlyNest de aynı çekirdeği kullanır).
    syncParamsToModule();

    inputTap.push (buffer);   // ekran spektrumu: giriş
    eqModule.process (buffer);
    outputTap.push (buffer);  // ... ve çıkış
}

juce::AudioProcessorEditor* PhlyEQ8Processor::createEditor()
{
    return new PhlyEQ8Editor (*this);
}

void PhlyEQ8Processor::getStateInformation (juce::MemoryBlock& destData)
{
    // DAW projeyi kaydettiğinde parametre durumunu XML olarak sakla.
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PhlyEQ8Processor::setStateInformation (const void* data, int sizeInBytes)
{
    // DAW projeyi geri yüklediğinde durumu XML'den geri oku.
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
phly::core::PresetManager& PhlyEQ8Processor::getPresetManager()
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

            // Tipler: 0 Low Cut, 1 Low Shelf, 2 Bell, 3 Notch, 4 High Shelf, 5 High Cut;
            // eğim: 1 = 24 dB/oct; stereo: 1 = Mid, 2 = Side.
            // Klasikler.
            factory ("Vocal Clarity", { { "b1on", 1.0f }, { "b1freq", 90.0f }, { "b1slope", 1.0f },
                { "b3on", 1.0f }, { "b3freq", 300.0f }, { "b3gain", -3.0f }, { "b3q", 1.2f },
                { "b6on", 1.0f }, { "b6freq", 3000.0f }, { "b6gain", 2.5f },
                { "b7on", 1.0f }, { "b7freq", 10000.0f }, { "b7gain", 2.0f } }),
            factory ("Kick Tight", { { "b1on", 1.0f }, { "b1freq", 30.0f }, { "b1slope", 1.0f },
                { "b3on", 1.0f }, { "b3freq", 60.0f }, { "b3gain", 3.0f }, { "b3q", 1.5f },
                { "b4on", 1.0f }, { "b4freq", 350.0f }, { "b4gain", -4.0f }, { "b4q", 1.6f },
                { "b6on", 1.0f }, { "b6freq", 3500.0f }, { "b6gain", 2.0f } }),
            factory ("Mud Cut", { { "b3on", 1.0f }, { "b3freq", 250.0f }, { "b3gain", -4.0f }, { "b3q", 1.0f } }),
            factory ("Air & Mono Bass", { { "b1on", 1.0f }, { "b1freq", 120.0f }, { "b1slope", 1.0f }, { "b1stereo", 2.0f },
                { "b7on", 1.0f }, { "b7freq", 8000.0f }, { "b7gain", 3.0f }, { "b7stereo", 2.0f } }),

            // Vokal.
            factory ("Vocal Air", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 90.0f }, { "b1slope", 1.0f },
                { "b3on", 1.0f }, { "b3type", 2.0f }, { "b3freq", 250.0f }, { "b3gain", -2.0f }, { "b3q", 1.2f },
                { "b6on", 1.0f }, { "b6type", 2.0f }, { "b6freq", 3000.0f }, { "b6gain", 2.0f }, { "b6q", 1.0f },
                { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 12000.0f }, { "b7gain", 3.0f } }),
            factory ("Vocal Warmth", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 70.0f }, { "b1slope", 1.0f },
                { "b2on", 1.0f }, { "b2type", 1.0f }, { "b2freq", 150.0f }, { "b2gain", 2.0f },
                { "b4on", 1.0f }, { "b4type", 2.0f }, { "b4freq", 400.0f }, { "b4gain", -1.5f }, { "b4q", 1.1f },
                { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 12000.0f }, { "b7gain", -1.0f } }),
            factory ("Podcast Voice", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 90.0f }, { "b1slope", 1.0f },
                { "b3on", 1.0f }, { "b3type", 2.0f }, { "b3freq", 300.0f }, { "b3gain", -3.0f }, { "b3q", 1.4f },
                { "b6on", 1.0f }, { "b6type", 2.0f }, { "b6freq", 3000.0f }, { "b6gain", 2.5f }, { "b6q", 1.0f },
                { "b8on", 1.0f }, { "b8type", 5.0f }, { "b8freq", 16000.0f }, { "b8slope", 1.0f } }),
            factory ("Backing Vocal", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 120.0f }, { "b1slope", 1.0f },
                { "b4on", 1.0f }, { "b4type", 2.0f }, { "b4freq", 500.0f }, { "b4gain", -2.0f }, { "b4q", 1.2f },
                { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 10000.0f }, { "b7gain", 2.0f } }),

            // Davul / perküsyon.
            factory ("Kick Punch", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 25.0f }, { "b1slope", 1.0f },
                { "b3on", 1.0f }, { "b3type", 2.0f }, { "b3freq", 60.0f }, { "b3gain", 4.0f }, { "b3q", 1.4f },
                { "b4on", 1.0f }, { "b4type", 2.0f }, { "b4freq", 300.0f }, { "b4gain", -3.0f }, { "b4q", 1.4f },
                { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 8000.0f }, { "b7gain", 1.5f } }),
            factory ("Snare Body", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 80.0f }, { "b1slope", 1.0f },
                { "b2on", 1.0f }, { "b2type", 1.0f }, { "b2freq", 180.0f }, { "b2gain", 2.0f },
                { "b4on", 1.0f }, { "b4type", 2.0f }, { "b4freq", 500.0f }, { "b4gain", 3.0f }, { "b4q", 1.2f },
                { "b5on", 1.0f }, { "b5type", 2.0f }, { "b5freq", 1200.0f }, { "b5gain", -2.0f }, { "b5q", 1.5f },
                { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 10000.0f }, { "b7gain", 2.0f } }),
            factory ("Hi-Hat Shine", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 300.0f }, { "b1slope", 1.0f },
                { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 9000.0f }, { "b7gain", 3.0f },
                { "b8on", 1.0f }, { "b8type", 5.0f }, { "b8freq", 18000.0f } }),
            factory ("Drum Bus Glue", { { "b2on", 1.0f }, { "b2type", 1.0f }, { "b2freq", 80.0f }, { "b2gain", 1.5f },
                { "b4on", 1.0f }, { "b4type", 2.0f }, { "b4freq", 400.0f }, { "b4gain", -2.0f }, { "b4q", 1.0f },
                { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 10000.0f }, { "b7gain", 1.0f },
                { "output", -0.5f } }),

            // Bas.
            factory ("Bass Warmth", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 25.0f }, { "b1slope", 1.0f },
                { "b2on", 1.0f }, { "b2type", 1.0f }, { "b2freq", 70.0f }, { "b2gain", 3.0f },
                { "b3on", 1.0f }, { "b3type", 2.0f }, { "b3freq", 250.0f }, { "b3gain", -1.5f }, { "b3q", 1.2f },
                { "b8on", 1.0f }, { "b8type", 5.0f }, { "b8freq", 8000.0f }, { "b8slope", 1.0f } }),
            factory ("Sub Tight", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 30.0f }, { "b1slope", 1.0f },
                { "b3on", 1.0f }, { "b3type", 2.0f }, { "b3freq", 50.0f }, { "b3gain", 2.0f }, { "b3q", 1.5f },
                { "b4on", 1.0f }, { "b4type", 2.0f }, { "b4freq", 200.0f }, { "b4gain", -2.0f }, { "b4q", 1.2f },
                { "b8on", 1.0f }, { "b8type", 5.0f }, { "b8freq", 4000.0f }, { "b8slope", 1.0f } }),
            factory ("Bass Growl", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 35.0f }, { "b1slope", 1.0f },
                { "b4on", 1.0f }, { "b4type", 2.0f }, { "b4freq", 700.0f }, { "b4gain", 4.0f }, { "b4q", 1.5f },
                { "b6on", 1.0f }, { "b6type", 2.0f }, { "b6freq", 2500.0f }, { "b6gain", 1.0f }, { "b6q", 1.0f },
                { "b8on", 1.0f }, { "b8type", 5.0f }, { "b8freq", 6000.0f } }),

            // Gitar.
            factory ("Acoustic Guitar", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 70.0f }, { "b1slope", 1.0f },
                { "b3on", 1.0f }, { "b3type", 2.0f }, { "b3freq", 200.0f }, { "b3gain", -2.0f }, { "b3q", 1.2f },
                { "b6on", 1.0f }, { "b6type", 2.0f }, { "b6freq", 3000.0f }, { "b6gain", 2.0f }, { "b6q", 1.0f },
                { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 10000.0f }, { "b7gain", 1.5f } }),
            factory ("Electric Guitar", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 90.0f }, { "b1slope", 1.0f },
                { "b5on", 1.0f }, { "b5type", 2.0f }, { "b5freq", 1500.0f }, { "b5gain", 2.0f }, { "b5q", 1.0f },
                { "b6on", 1.0f }, { "b6type", 2.0f }, { "b6freq", 4000.0f }, { "b6gain", -2.0f }, { "b6q", 1.2f },
                { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 8000.0f }, { "b7gain", 1.0f } }),
            factory ("Guitar Warmth", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 80.0f }, { "b1slope", 1.0f },
                { "b2on", 1.0f }, { "b2type", 1.0f }, { "b2freq", 120.0f }, { "b2gain", 2.0f },
                { "b4on", 1.0f }, { "b4type", 2.0f }, { "b4freq", 500.0f }, { "b4gain", -1.5f }, { "b4q", 1.0f },
                { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 10000.0f }, { "b7gain", -2.0f } }),

            // Tuşlı / yaylı.
            factory ("Piano Clear", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 40.0f }, { "b1slope", 1.0f },
                { "b4on", 1.0f }, { "b4type", 2.0f }, { "b4freq", 300.0f }, { "b4gain", -2.0f }, { "b4q", 1.2f },
                { "b6on", 1.0f }, { "b6type", 2.0f }, { "b6freq", 2500.0f }, { "b6gain", 2.0f }, { "b6q", 1.0f },
                { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 10000.0f }, { "b7gain", 2.0f } }),
            factory ("Piano Warm", { { "b2on", 1.0f }, { "b2type", 1.0f }, { "b2freq", 100.0f }, { "b2gain", 2.0f },
                { "b4on", 1.0f }, { "b4type", 2.0f }, { "b4freq", 500.0f }, { "b4gain", -1.0f }, { "b4q", 1.0f },
                { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 12000.0f }, { "b7gain", -1.0f } }),
            factory ("String Air", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 100.0f }, { "b1slope", 1.0f },
                { "b4on", 1.0f }, { "b4type", 2.0f }, { "b4freq", 400.0f }, { "b4gain", -1.5f }, { "b4q", 1.2f },
                { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 10000.0f }, { "b7gain", 3.0f } }),
            factory ("Synth Pad Open", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 50.0f }, { "b1slope", 1.0f },
                { "b4on", 1.0f }, { "b4type", 2.0f }, { "b4freq", 800.0f }, { "b4gain", -2.0f }, { "b4q", 1.2f },
                { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 12000.0f }, { "b7gain", 2.0f },
                { "b8on", 1.0f }, { "b8type", 5.0f }, { "b8freq", 19000.0f } }),

            // Lo-fi / radyo.
            factory ("Lo-Fi Radio", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 300.0f }, { "b1slope", 1.0f },
                { "b6on", 1.0f }, { "b6type", 2.0f }, { "b6freq", 1500.0f }, { "b6gain", 3.0f }, { "b6q", 0.8f },
                { "b8on", 1.0f }, { "b8type", 5.0f }, { "b8freq", 3500.0f }, { "b8slope", 1.0f } }),
            factory ("Telephone", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 300.0f }, { "b1slope", 1.0f },
                { "b6on", 1.0f }, { "b6type", 2.0f }, { "b6freq", 1000.0f }, { "b6gain", 4.0f }, { "b6q", 1.0f },
                { "b8on", 1.0f }, { "b8type", 5.0f }, { "b8freq", 3000.0f }, { "b8slope", 1.0f } }),
            factory ("Old Tape", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 50.0f }, { "b1slope", 1.0f },
                { "b2on", 1.0f }, { "b2type", 1.0f }, { "b2freq", 100.0f }, { "b2gain", 1.0f },
                { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 8000.0f }, { "b7gain", -2.0f },
                { "b8on", 1.0f }, { "b8type", 5.0f }, { "b8freq", 12000.0f }, { "b8slope", 1.0f } }),

            // Sorun giderme / şekillendirme.
            factory ("Air Lift", { { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 12000.0f }, { "b7gain", 4.0f } }),
            factory ("Top End Tame", { { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 8000.0f }, { "b7gain", -4.0f },
                { "b8on", 1.0f }, { "b8type", 5.0f }, { "b8freq", 16000.0f }, { "b8slope", 1.0f } }),
            factory ("Boxiness Cut", { { "b4on", 1.0f }, { "b4type", 2.0f }, { "b4freq", 500.0f },
                { "b4gain", -5.0f }, { "b4q", 1.4f } }),
            factory ("Harshness Cut", { { "b6on", 1.0f }, { "b6type", 2.0f }, { "b6freq", 3500.0f },
                { "b6gain", -4.0f }, { "b6q", 2.0f } }),
            factory ("Sibilance Cut", { { "b7on", 1.0f }, { "b7type", 2.0f }, { "b7freq", 7000.0f },
                { "b7gain", -4.0f }, { "b7q", 3.0f } }),
            factory ("Low End Control", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 35.0f }, { "b1slope", 1.0f },
                { "b2on", 1.0f }, { "b2type", 1.0f }, { "b2freq", 80.0f }, { "b2gain", 1.0f },
                { "b3on", 1.0f }, { "b3type", 2.0f }, { "b3freq", 120.0f }, { "b3gain", -3.0f }, { "b3q", 1.4f } }),

            // Stereo / mid-side.
            factory ("Mono Bass, Airy Top", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 120.0f },
                { "b1slope", 1.0f }, { "b1stereo", 2.0f },
                { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 8000.0f }, { "b7gain", 3.0f }, { "b7stereo", 2.0f } }),
            factory ("Side Air", { { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 10000.0f },
                { "b7gain", 3.0f }, { "b7stereo", 2.0f } }),
            factory ("Mid Focus", { { "b4on", 1.0f }, { "b4type", 2.0f }, { "b4freq", 1000.0f },
                { "b4gain", 3.0f }, { "b4q", 1.0f }, { "b4stereo", 1.0f },
                { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 8000.0f }, { "b7gain", -2.0f }, { "b7stereo", 2.0f } }),

            // Master / efekt.
            factory ("Master Polish", { { "b2on", 1.0f }, { "b2type", 1.0f }, { "b2freq", 80.0f }, { "b2gain", 0.5f },
                { "b4on", 1.0f }, { "b4type", 2.0f }, { "b4freq", 300.0f }, { "b4gain", -1.0f }, { "b4q", 1.0f },
                { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 12000.0f }, { "b7gain", 1.0f },
                { "output", -1.0f } }),
            factory ("DJ Filter Sweep", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 500.0f }, { "b1slope", 1.0f },
                { "b8on", 1.0f }, { "b8type", 5.0f }, { "b8freq", 5000.0f }, { "b8slope", 1.0f } }),
        };

        presetManager = std::make_unique<Presets> ("PhlyEQ8", Presets::apvtsCallbacks (parameters),
                                                   std::move (factories));
    }

    return *presetManager;
}

//==============================================================================
// JUCE'nin yeni bir plugin örneği oluştururken çağırdığı "fabrika" fonksiyonu.
// Her plugin'de bulunmak zorundadır; eksik olursa linkleme aşaması başarısız olur.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PhlyEQ8Processor();
}
