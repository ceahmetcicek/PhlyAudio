// ==============================================================================
// wave_presets — PhlyWave fabrika presetlerinin başsız doğrulaması
//
// Kanıtlananlar:
//   1) Fabrika listesi beklenen sayıda ve ilk preset "Init".
//   2) Adlar benzersiz; kategoriler tanımlı gruplardan.
//   3) Init, motorun varsayılan değerleriyle birebir aynı.
//   4) Her preset bir nota ile sonlu ve duyulabilir çıkış üretiyor.
//   5) Çıkış soft limiti tüm presetlerde |x| <= 1.
//
// Çalıştırma: build\tests\wave_presets\WavePresetTest_artefacts\Release\
//             WavePresetTest.exe        (çıkış kodu 0 = tüm testler geçti)
// ==============================================================================

#include <cmath>
#include <cstdio>
#include <set>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "PhlyWavePresets.h"
#include "WaveEngine.h"

namespace
{
constexpr double testSampleRate  = 48000.0;
constexpr int    blockSize       = 512;
constexpr double renderSeconds   = 2.0;
constexpr int    expectedPresets = 24;

int checkCount = 0;
int failCount  = 0;

void check (bool ok, const juce::String& what)
{
    ++checkCount;
    std::printf ("  [%s] %s\n", ok ? "OK  " : "FAIL", what.toRawUTF8());

    if (! ok)
    {
        ++failCount;
        std::fflush (stdout);
    }
}

//==============================================================================
/** APVTS'nin ihtiyaç duyduğu iskelet işlemci (ses üretmez). */
class DummyProcessor final : public juce::AudioProcessor
{
public:
    DummyProcessor()
        : AudioProcessor (BusesProperties().withOutput ("Output",
                                                         juce::AudioChannelSet::stereo(),
                                                         true))
    {
    }

    const juce::String getName() const override { return "WavePresetRig"; }

    void prepareToPlay (double, int) override {}
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout&) const override { return true; }

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}

    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }

    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
};

//==============================================================================
/** Preset durumunu APVTS'ye yükleyip motor parametrelerine eşleyen düzenek. */
struct Rig
{
    DummyProcessor processor;
    juce::AudioProcessorValueTreeState state { processor, nullptr, "PARAMETERS",
                                               phly::core::WaveEngine::createParameterLayout() };
    phly::core::WaveEngine engine;
    std::vector<phly::core::PresetManager::Factory> factory;

    Rig() : factory (createWaveFactoryPresets (state)) {}

    void load (const phly::core::PresetManager::Factory& preset)
    {
        state.replaceState (preset.build());

        const auto& type = phly::core::WaveEngine::getParamType();

        for (int i = 0; i < phly::core::WaveEngine::numParams; ++i)
        {
            const auto& descriptor = type.params[(size_t) i];
            const auto* raw = state.getRawParameterValue (descriptor.id);

            engine.setParam (i, raw != nullptr ? raw->load() : descriptor.defaultValue);
        }
    }
};

struct RenderResult
{
    float peak = 0.0f;
    float rms = 0.0f;
    bool finite = true;
};

/** Tek nota basıp `renderSeconds` çalar (kanal 0 ölçülür). */
RenderResult renderNote (phly::core::WaveEngine& engine)
{
    engine.prepare (testSampleRate, blockSize);

    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.85f), 0);

    RenderResult result;

    const auto totalBlocks = (int) std::ceil (renderSeconds * testSampleRate / blockSize);
    double sum = 0.0;
    int count = 0;

    for (int block = 0; block < totalBlocks; ++block)
    {
        engine.render (buffer, midi, blockSize);
        midi.clear(); // nota yalnızca ilk blokta başlar, sonra sürer

        for (int i = 0; i < blockSize; ++i)
        {
            const auto sample = buffer.getSample (0, i);

            if (! std::isfinite (sample))
                result.finite = false;

            sum += (double) sample * sample;
            ++count;
        }

        result.peak = juce::jmax (result.peak, buffer.getMagnitude (0, blockSize));
    }

    result.rms = (float) std::sqrt (sum / (double) juce::jmax (1, count));
    return result;
}
} // namespace

//==============================================================================
int main()
{
    using namespace phly::core;

    juce::ScopedNoDenormals noDenormals;

    std::printf ("=== WavePresetTest (PhlyWave fabrika presetleri) ===\n");

    Rig rig;
    const auto& type = WaveEngine::getParamType();

    //--- 1) Fabrika listesi ------------------------------------------------
    check ((int) rig.factory.size() == expectedPresets,
           "fabrika preseti sayisi " + juce::String (expectedPresets)
               + " (bulunan: " + juce::String ((int) rig.factory.size()) + ")");
    check (! rig.factory.empty() && rig.factory.front().name == "Init", "ilk preset Init");

    std::set<juce::String> names;
    bool uniqueNames = true;

    for (const auto& preset : rig.factory)
        if (! names.insert (preset.name).second)
            uniqueNames = false;

    check (uniqueNames, "preset adlari tekil");

    const juce::StringArray allowedCategories { "Pad", "Keys", "Bass", "Lead", "Pluck", "FX" };
    bool categoriesValid = true;

    for (const auto& preset : rig.factory)
        if (preset.category.isNotEmpty() && ! allowedCategories.contains (preset.category))
            categoriesValid = false;

    check (categoriesValid, "kategoriler tanimli gruplardan");

    //--- 2) Init = motor varsayılanları ------------------------------------
    {
        rig.load (rig.factory.front());

        juce::StringArray mismatched;

        for (int i = 0; i < WaveEngine::numParams; ++i)
        {
            const auto& descriptor = type.params[(size_t) i];
            const auto expected = descriptor.defaultValue;
            const auto actual = rig.engine.getParam (i);

            // APVTS değeri 0..1 aralığından geri çevirdiği için çok küçük
            // yuvarlama farkları normaldir; tolerans değere göre ölçeklenir.
            const auto tolerance = juce::jmax (1.0e-3f, std::abs (expected) * 1.0e-4f);

            if (std::abs (actual - expected) > tolerance)
                mismatched.add (descriptor.id + "=" + juce::String (actual, 4)
                                + " (beklenen " + juce::String (expected, 4) + ")");
        }

        check (mismatched.isEmpty(),
               "Init motor varsayilanlariyla ayni"
                   + (mismatched.isEmpty() ? juce::String()
                                           : " (" + mismatched.joinIntoString (", ") + ")"));
    }

    //--- 3) Her preset ses üretiyor ---------------------------------------
    {
        bool allFinite = true;
        bool allAudible = true;
        bool allWithinLimit = true;
        juce::StringArray silent, loud;

        for (const auto& preset : rig.factory)
        {
            rig.load (preset);

            const auto result = renderNote (rig.engine);

            if (! result.finite)
                allFinite = false;

            if (result.rms < 0.001f)
            {
                allAudible = false;
                silent.add (preset.name);
            }

            if (result.peak > 1.0f + 1.0e-5f)
            {
                allWithinLimit = false;
                loud.add (preset.name);
            }
        }

        check (allFinite, "tum preset cikislari sonlu");
        check (allAudible,
               "tum presetler duyulur"
                   + (silent.isEmpty() ? juce::String()
                                       : " (sessiz: " + silent.joinIntoString (", ") + ")"));
        check (allWithinLimit,
               "cikis soft limiti |x| <= 1"
                   + (loud.isEmpty() ? juce::String()
                                     : " (asan: " + loud.joinIntoString (", ") + ")"));
    }

    std::printf ("\n%d kontrol, %d basarisiz\n", checkCount, failCount);
    return failCount == 0 ? 0 : 1;
}
