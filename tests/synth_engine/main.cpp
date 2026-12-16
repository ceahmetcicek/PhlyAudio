// ==============================================================================
// synth_engine — PhlySynth ses motorunun (SynthEngine) başsız doğrulaması
//
// Motoru plugin paketlemesi olmadan örneklendirir: MIDI notaları üretir,
// çıkışı ölçer. Kanıtlananlar:
//   1) Parametre tanımları ve enum sırası tutarlı.
//   2) MIDI yokken sessizlik; nota ile ses; nota kapalıyken tam sönüm.
//   3) Akort doğru (A4 = 440 Hz, sıfır geçişi sayımıyla).
//   4) 8 ses polifoni + nota çalma (stealing) sınırı.
//   5) Nota başlangıcı/bitişi tık üretmez (örnek-örnek sıçrama ölçümü).
//   6) Filtre gerçekten çalışır (cutoff parlaklığı, LP/HP ayrımı).
//   7) Dört dalga biçimi de sonlu ve sesli.
//   8) Çıkış soft limiti |x| <= 1 garantisi.
//   9) Parametre kırpma; osiloskop tap'i veri taşır.
//  10) Arpeggiator (v0.4): desenler, oktav uzantısı, tempo/adım uzunluğu,
//      gate, HOLD, tuş bırakınca susma ve takılı nota bırakmama.
//  11) Analog davranış (v0.5): ses kartı toleransı (aynı nota farklı sesde
//      birebir aynı değil, sapma makul), filtre klavye takibi.
//  12) Analog zarf (v0.5): kademe süreleri, dışbükey (üstel) decay,
//      release sonunda kapanma.
//  13) Analog filtre (v0.5): doğrusal çekirdekle birebir geri dönüş,
//      küçük sinyalde şeffaflık, yüksek seviyede rezonans sıkışması,
//      maksimum rezonansta kararlılık.
//
// Çalıştırma: build\tests\synth_engine\SynthEngineTest_artefacts\Release\
//             SynthEngineTest.exe        (çıkış kodu 0 = tüm testler geçti)
// ==============================================================================

#include <cmath>
#include <cstdio>
#include <map>
#include <utility>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

#include "AnalogEnvelope.h"
#include "RandomExclusions.h"
#include "SynthArp.h"
#include "SynthFilterDsp.h"
#include "SynthEngine.h"
#include "SynthRandomizer.h"

namespace
{
constexpr double testSampleRate = 48000.0;
constexpr int    blockSize      = 512;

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
/** Tek nota için ortak "temiz sinüs" ayarı (ölçümler için). */
void setSinePatch (phly::core::SynthEngine& engine)
{
    using namespace phly::core;

    engine.setParam (SynthEngine::osc1Wave, 0.0f);
    engine.setParam (SynthEngine::osc1Level, 100.0f);
    engine.setParam (SynthEngine::osc2Level, 0.0f);
    engine.setParam (SynthEngine::osc3Level, 0.0f);
    engine.setParam (SynthEngine::subLevel, 0.0f);
    engine.setParam (SynthEngine::noiseLevel, 0.0f);
    engine.setParam (SynthEngine::cutoff, 20000.0f);
    engine.setParam (SynthEngine::resonance, 0.0f);
    engine.setParam (SynthEngine::filterEnvAmount, 0.0f);
    engine.setParam (SynthEngine::filterDrive, 0.0f);
    engine.setParam (SynthEngine::filterBOn, 0.0f);
    engine.setParam (SynthEngine::ampAttack, 1.0f);
    engine.setParam (SynthEngine::ampDecay, 5000.0f);
    engine.setParam (SynthEngine::ampSustain, 100.0f);
    engine.setParam (SynthEngine::ampRelease, 50.0f);
    engine.setParam (SynthEngine::output, 0.0f);
}

/** Notayı çalar, `seconds` boyunca mono (kanal 0) örnek toplar. */
std::vector<float> renderCollect (phly::core::SynthEngine& engine, double seconds,
                                  float velocity = 0.8f, int note = 69)
{
    const int totalSamples = juce::roundToInt (seconds * testSampleRate);
    std::vector<float> collected;
    collected.reserve (static_cast<size_t> (totalSamples));

    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::ScopedNoDenormals noDenormals;

    juce::MidiBuffer events;
    events.addEvent (juce::MidiMessage::noteOn (1, note, velocity), 0);

    int rendered = 0;

    while (rendered < totalSamples)
    {
        const int numSamples = juce::jmin (blockSize, totalSamples - rendered);

        engine.render (buffer, events, numSamples);
        events.clear(); // olaylar yalnızca ilk blokta işlenir

        const auto* samples = buffer.getReadPointer (0);

        for (int i = 0; i < numSamples; ++i)
            collected.push_back (samples[i]);

        rendered += numSamples;
    }

    return collected;
}

float rmsOf (const std::vector<float>& samples, size_t from = 0, size_t to = 0)
{
    if (samples.empty())
        return 0.0f;

    if (to == 0 || to > samples.size())
        to = samples.size();

    if (from >= to)
        return 0.0f;

    double sum = 0.0;

    for (size_t i = from; i < to; ++i)
        sum += static_cast<double> (samples[i]) * samples[i];

    return static_cast<float> (std::sqrt (sum / static_cast<double> (to - from)));
}

float maxAbs (const std::vector<float>& samples)
{
    float peak = 0.0f;

    for (const auto sample : samples)
        peak = juce::jmax (peak, std::abs (sample));

    return peak;
}

float maxStep (const std::vector<float>& samples)
{
    float step = 0.0f;

    for (size_t i = 1; i < samples.size(); ++i)
        step = juce::jmax (step, std::abs (samples[i] - samples[i - 1]));

    return step;
}

/** Yükselen sıfır geçişlerinden frekans kestirimi (Hz).

    Geçişler arasındaki süre, ilk ve son geçişin kesirli konumuyla ölçülür;
    böylece pencere kenarındaki yarım çevrimler sonucu saptırmaz. */
float estimatedFrequency (const std::vector<float>& samples, size_t from, size_t to)
{
    if (to <= from || to > samples.size())
        return 0.0f;

    int crossings = 0;
    double firstCrossing = 0.0;
    double lastCrossing = 0.0;

    for (size_t i = from + 1; i < to; ++i)
    {
        if (samples[i - 1] <= 0.0f && samples[i] > 0.0f)
        {
            const auto denominator = samples[i - 1] - samples[i];
            const auto fraction = denominator != 0.0f
                                      ? static_cast<double> (samples[i - 1] / denominator)
                                      : 0.0;
            const auto position = static_cast<double> (i - 1) + fraction;

            if (crossings == 0)
                firstCrossing = position;

            lastCrossing = position;
            ++crossings;
        }
    }

    if (crossings < 2 || lastCrossing <= firstCrossing)
        return 0.0f;

    return static_cast<float> ((crossings - 1) * testSampleRate
                               / (lastCrossing - firstCrossing));
}

bool allFinite (const std::vector<float>& samples)
{
    for (const auto sample : samples)
        if (! std::isfinite (sample))
            return false;

    return true;
}
} // namespace

//==============================================================================
int main()
{
    using namespace phly::core;

    std::printf ("PhlySynth SynthEngine testi\n\n");

    //--- 1) Parametre tanımları ----------------------------------------------
    {
        const auto& type = SynthEngine::getParamType();

        check (static_cast<int> (type.params.size()) == SynthEngine::numParams,
               "Parametre sayisi enum ile ayni (" + juce::String (SynthEngine::numParams) + ")");

        bool unique = true;

        for (size_t i = 0; i < type.params.size(); ++i)
            for (size_t j = i + 1; j < type.params.size(); ++j)
                if (type.params[i].id == type.params[j].id)
                    unique = false;

        check (unique, "Parametre kimlikleri benzersiz");

        bool inRange = true;

        for (const auto& descriptor : type.params)
        {
            if (descriptor.kind == ParamKind::Selector)
            {
                if (descriptor.defaultValue < 0.0f
                    || descriptor.defaultValue > static_cast<float> (descriptor.choices.size() - 1))
                    inRange = false;
            }
            else if (descriptor.defaultValue < descriptor.range.start
                     || descriptor.defaultValue > descriptor.range.end)
            {
                inRange = false;
            }
        }

        check (inRange, "Varsayilan degerler gecerli aralikta");

        check (type.indexOf ("cutoff") == SynthEngine::cutoff
               && type.indexOf ("ampRelease") == SynthEngine::ampRelease
               && type.indexOf ("output") == SynthEngine::output,
               "Enum sirasi tanim sirasiyla ayni");
    }

    //--- 2) Sessizlik + nota + akort -----------------------------------------
    {
        SynthEngine engine;
        engine.prepare (testSampleRate, blockSize);

        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::MidiBuffer empty;
        juce::ScopedNoDenormals noDenormals;

        float silencePeak = 0.0f;

        for (int block = 0; block < 4; ++block)
        {
            engine.render (buffer, empty, blockSize);

            for (int channel = 0; channel < 2; ++channel)
                for (int i = 0; i < blockSize; ++i)
                    silencePeak = juce::jmax (silencePeak, std::abs (buffer.getReadPointer (channel)[i]));
        }

        check (silencePeak < 1.0e-7f, "MIDI yokken cikis sessiz");
    }

    {
        SynthEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);

        const auto samples = renderCollect (engine, 0.5);

        check (rmsOf (samples) > 0.01f, "Nota ses uretir");
        check (allFinite (samples), "Ornekler sonlu (NaN/sonsuz yok)");

        // A4 = 440 Hz (nota 69).
        const auto frequency = estimatedFrequency (samples,
                                                   static_cast<size_t> (testSampleRate * 0.2),
                                                   static_cast<size_t> (testSampleRate * 0.45));
        check (std::abs (frequency - 440.0f) < 2.0f,
               "A4 akordu 440 Hz (olculen: " + juce::String (frequency, 1) + " Hz)");
    }

    //--- 3) Nota kapalıyken sönüm -------------------------------------------
    {
        SynthEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);

        juce::MidiBuffer events;
        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::ScopedNoDenormals noDenormals;

        events.addEvent (juce::MidiMessage::noteOn (1, 69, 0.8f), 0);
        engine.render (buffer, events, blockSize);
        events.clear();

        events.addEvent (juce::MidiMessage::noteOff (1, 69), 0);
        engine.render (buffer, events, blockSize);
        events.clear();

        // Release 50 ms sürer; 100 ms sonrasında (blok ~10) çıkış tamamen
        // sönmüş olmalıdır. Release rampasının kendisi ölçüme dahil edilmez.
        float tailPeak = 0.0f;

        for (int block = 0; block < 100; ++block)
        {
            engine.render (buffer, events, blockSize);

            if (block < 10)
                continue;

            for (int i = 0; i < blockSize; ++i)
                tailPeak = juce::jmax (tailPeak, std::abs (buffer.getReadPointer (0)[i]));
        }

        check (engine.getActiveVoiceCount() == 0, "Nota kapaliyken ses serbest birakilir");
        check (tailPeak < 1.0e-5f, "Kuyruk tamamen soner (tepe: "
                                      + juce::String (tailPeak, 8) + ")");
    }

    //--- 4) Polifoni + stealing ----------------------------------------------
    {
        SynthEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);

        juce::MidiBuffer events;
        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::ScopedNoDenormals noDenormals;

        for (int i = 0; i < SynthEngine::numVoices; ++i)
            events.addEvent (juce::MidiMessage::noteOn (1, 48 + i * 2, 0.8f), 0);

        engine.render (buffer, events, blockSize);

        check (engine.getActiveVoiceCount() == SynthEngine::numVoices,
               "8 eszamanli nota 8 ses kullanir");

        events.addEvent (juce::MidiMessage::noteOn (1, 80, 0.8f), 0);
        engine.render (buffer, events, blockSize);

        check (engine.getActiveVoiceCount() == SynthEngine::numVoices,
               "9. nota ses calar (stealing), ses sayisi 8 kalir");

        float peak = 0.0f;
        bool finite = true;

        for (int i = 0; i < blockSize; ++i)
        {
            const auto sample = buffer.getReadPointer (0)[i];
            peak = juce::jmax (peak, std::abs (sample));
            finite = finite && std::isfinite (sample);
        }

        check (finite, "Akor ornekleri sonlu");
        check (peak > 0.001f, "Akor calarken cikis sesli");
    }

    //--- 5) Tik yok (nota başı + bitişi) -------------------------------------
    {
        SynthEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);
        engine.setParam (SynthEngine::ampRelease, 100.0f);

        juce::MidiBuffer events;
        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::ScopedNoDenormals noDenormals;

        std::vector<float> samples;

        events.addEvent (juce::MidiMessage::noteOn (1, 69, 0.8f), 0);

        for (int block = 0; block < 60; ++block) // ~0.64 s
        {
            engine.render (buffer, events, blockSize);
            events.clear();

            for (int i = 0; i < blockSize; ++i)
                samples.push_back (buffer.getReadPointer (0)[i]);
        }

        events.addEvent (juce::MidiMessage::noteOff (1, 69), 0);

        for (int block = 0; block < 60; ++block)
        {
            engine.render (buffer, events, blockSize);
            events.clear();

            for (int i = 0; i < blockSize; ++i)
                samples.push_back (buffer.getReadPointer (0)[i]);
        }

        // 440 Hz sinüsün doğal örnek-adımı ~0.016; tık ise kat kat büyük olur.
        check (maxStep (samples) < 0.06f,
               "Nota baslangici/bitisi tik uretmez (adim: "
                   + juce::String (maxStep (samples), 4) + ")");
    }

    //--- 6) Filtre: parlaklık + LP/HP ---------------------------------------
    {
        auto renderSaw = [] (float cutoff, float resonance, float mode, float seconds)
        {
            SynthEngine engine;
            engine.prepare (testSampleRate, blockSize);

            engine.setParam (SynthEngine::osc1Wave, 2.0f); // saw
            engine.setParam (SynthEngine::osc1Level, 100.0f);
            engine.setParam (SynthEngine::osc2Level, 0.0f);
            engine.setParam (SynthEngine::osc3Level, 0.0f);
            engine.setParam (SynthEngine::subLevel, 0.0f);
            engine.setParam (SynthEngine::noiseLevel, 0.0f);
            engine.setParam (SynthEngine::cutoff, cutoff);
            engine.setParam (SynthEngine::resonance, resonance);
            engine.setParam (SynthEngine::filterMode, mode);
            engine.setParam (SynthEngine::filterEnvAmount, 0.0f);
            engine.setParam (SynthEngine::filterDrive, 0.0f);
            engine.setParam (SynthEngine::filterBOn, 0.0f);
            engine.setParam (SynthEngine::ampAttack, 1.0f);
            engine.setParam (SynthEngine::ampDecay, 5000.0f);
            engine.setParam (SynthEngine::ampSustain, 100.0f);
            engine.setParam (SynthEngine::ampRelease, 50.0f);
            engine.setParam (SynthEngine::output, 0.0f);

            return renderCollect (engine, seconds, 0.8f, 45); // A2 ~110 Hz
        };

        const auto dark     = renderSaw (400.0f, 10.0f, 0.0f, 0.5);
        const auto bright   = renderSaw (12000.0f, 10.0f, 0.0f, 0.5);
        const auto highPass = renderSaw (5000.0f, 10.0f, 1.0f, 0.5);

        const auto diffEnergy = [] (const std::vector<float>& samples)
        {
            double sum = 0.0;
            const size_t from = static_cast<size_t> (testSampleRate * 0.1);

            for (size_t i = from + 1; i < samples.size(); ++i)
            {
                const auto difference = samples[i] - samples[i - 1];
                sum += static_cast<double> (difference) * difference;
            }

            return static_cast<float> (std::sqrt (sum / static_cast<double> (samples.size() - from)));
        };

        check (diffEnergy (bright) > diffEnergy (dark) * 2.0f,
               "Cutoff artinca tiz enerji artar (LP calisiyor)");
        check (rmsOf (highPass) < rmsOf (bright) * 0.2f,
               "HP modu dusuk frekansi keser");
    }

    //--- 7) Dört dalga biçimi -------------------------------------------------
    {
        bool allWavesOk = true;

        for (int wave = 0; wave < 4; ++wave)
        {
            SynthEngine engine;
            engine.prepare (testSampleRate, blockSize);
            setSinePatch (engine);
            engine.setParam (SynthEngine::osc1Wave, static_cast<float> (wave));

            const auto samples = renderCollect (engine, 0.2);

            if (! allFinite (samples) || rmsOf (samples) < 0.001f)
                allWavesOk = false;
        }

        check (allWavesOk, "Sine/Triangle/Saw/Pulse: hepsi sesli ve sonlu");
    }

    //--- 7b) Üçüncü osilatör + sub ------------------------------------------
    {
        SynthEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);
        engine.setParam (SynthEngine::osc1Level, 0.0f);
        engine.setParam (SynthEngine::osc3Level, 100.0f);
        engine.setParam (SynthEngine::osc3Wave, 0.0f); // sine

        const auto samples = renderCollect (engine, 0.5);
        const auto frequency = estimatedFrequency (samples,
                                                   static_cast<size_t> (testSampleRate * 0.2),
                                                   static_cast<size_t> (testSampleRate * 0.45));

        check (rmsOf (samples) > 0.01f, "OSC3 ses uretir");
        check (std::abs (frequency - 440.0f) < 2.0f,
               "OSC3 A4 akordu 440 Hz (olculen: " + juce::String (frequency, 1) + " Hz)");
    }

    {
        SynthEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);
        engine.setParam (SynthEngine::osc1Level, 0.0f);
        engine.setParam (SynthEngine::subLevel, 100.0f);
        engine.setParam (SynthEngine::subWave, 1.0f); // sine
        engine.setParam (SynthEngine::subOctave, 0.0f); // -1 oct

        const auto samples = renderCollect (engine, 0.5);
        const auto frequency = estimatedFrequency (samples,
                                                   static_cast<size_t> (testSampleRate * 0.2),
                                                   static_cast<size_t> (testSampleRate * 0.45));

        check (rmsOf (samples) > 0.01f, "Sub osilator ses uretir");
        check (std::abs (frequency - 220.0f) < 2.0f,
               "Sub -1 oktav A3 ~220 Hz (olculen: " + juce::String (frequency, 1) + " Hz)");

        engine.setParam (SynthEngine::subOctave, 1.0f); // -2 oct
        const auto samples2 = renderCollect (engine, 0.5);
        const auto frequency2 = estimatedFrequency (samples2,
                                                    static_cast<size_t> (testSampleRate * 0.2),
                                                    static_cast<size_t> (testSampleRate * 0.45));

        check (std::abs (frequency2 - 110.0f) < 2.0f,
               "Sub -2 oktav A2 ~110 Hz (olculen: " + juce::String (frequency2, 1) + " Hz)");
    }

    //--- 7c) Çift filtre: B kapalı / seri / paralel --------------------------
    {
        auto renderFilterB = [] (bool bOn, float routing, float cutoffB, float modeB)
        {
            SynthEngine engine;
            engine.prepare (testSampleRate, blockSize);

            engine.setParam (SynthEngine::osc1Wave, 2.0f); // saw
            engine.setParam (SynthEngine::osc1Level, 100.0f);
            engine.setParam (SynthEngine::osc2Level, 0.0f);
            engine.setParam (SynthEngine::osc3Level, 0.0f);
            engine.setParam (SynthEngine::subLevel, 0.0f);
            engine.setParam (SynthEngine::noiseLevel, 0.0f);
            engine.setParam (SynthEngine::cutoff, 12000.0f);
            engine.setParam (SynthEngine::resonance, 0.0f);
            engine.setParam (SynthEngine::filterMode, 0.0f);
            engine.setParam (SynthEngine::filterEnvAmount, 0.0f);
            engine.setParam (SynthEngine::filterDrive, 0.0f);
            engine.setParam (SynthEngine::filterBOn, bOn ? 1.0f : 0.0f);
            engine.setParam (SynthEngine::filterBCutoff, cutoffB);
            engine.setParam (SynthEngine::filterBResonance, 0.0f);
            engine.setParam (SynthEngine::filterBMode, modeB);
            engine.setParam (SynthEngine::filterBEnvAmount, 0.0f);
            engine.setParam (SynthEngine::filterRouting, routing);
            engine.setParam (SynthEngine::ampAttack, 1.0f);
            engine.setParam (SynthEngine::ampDecay, 5000.0f);
            engine.setParam (SynthEngine::ampSustain, 100.0f);
            engine.setParam (SynthEngine::ampRelease, 50.0f);
            engine.setParam (SynthEngine::output, 0.0f);

            return renderCollect (engine, 0.5, 0.8f, 45); // A2 ~110 Hz
        };

        const auto diffEnergy = [] (const std::vector<float>& samples)
        {
            double sum = 0.0;
            const size_t from = static_cast<size_t> (testSampleRate * 0.1);

            for (size_t i = from + 1; i < samples.size(); ++i)
            {
                const auto difference = samples[i] - samples[i - 1];
                sum += static_cast<double> (difference) * difference;
            }

            return static_cast<float> (std::sqrt (sum / static_cast<double> (samples.size() - from)));
        };

        const auto aOnly    = renderFilterB (false, 0.0f, 400.0f, 0.0f);
        const auto serial   = renderFilterB (true,  0.0f, 400.0f, 0.0f);
        const auto parallel = renderFilterB (true,  1.0f, 400.0f, 0.0f);

        check (diffEnergy (serial) < diffEnergy (aOnly) * 0.5f,
               "Filtre B seri modda tiz enerjiyi keser");
        check (diffEnergy (parallel) > diffEnergy (serial),
               "Paralel yonlendirme seriden daha parlak");
        check (allFinite (serial) && allFinite (parallel),
               "Cift filtre cikislari sonlu");
    }

    //--- 7d) Filtre B: BP ve Notch modlari ----------------------------------
    {
        bool modesOk = true;

        for (int mode = 0; mode < 4; ++mode)
        {
            SynthEngine engine;
            engine.prepare (testSampleRate, blockSize);
            setSinePatch (engine);
            engine.setParam (SynthEngine::osc1Wave, 2.0f); // saw
            engine.setParam (SynthEngine::filterBOn, 1.0f);
            engine.setParam (SynthEngine::filterBCutoff, 1800.0f);
            engine.setParam (SynthEngine::filterBMode, static_cast<float> (mode));
            engine.setParam (SynthEngine::filterBEnvAmount, 0.0f);

            const auto samples = renderCollect (engine, 0.25);

            if (! allFinite (samples) || rmsOf (samples) < 0.001f)
                modesOk = false;
        }

        check (modesOk, "Filtre B LP/HP/BP/Notch modlari sesli ve sonlu");
    }

    //--- 8) Soft limit --------------------------------------------------------
    {
        SynthEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);
        engine.setParam (SynthEngine::output, 12.0f);

        juce::MidiBuffer events;
        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::ScopedNoDenormals noDenormals;

        for (int i = 0; i < SynthEngine::numVoices; ++i)
            events.addEvent (juce::MidiMessage::noteOn (1, 45 + i * 3, 1.0f), 0);

        float peak = 0.0f;

        for (int block = 0; block < 20; ++block)
        {
            engine.render (buffer, events, blockSize);
            events.clear();

            for (int channel = 0; channel < 2; ++channel)
                for (int i = 0; i < blockSize; ++i)
                    peak = juce::jmax (peak, std::abs (buffer.getReadPointer (channel)[i]));
        }

        check (peak <= 1.0001f, "Soft limit |cikis| <= 1 (tepe: "
                                   + juce::String (peak, 4) + ")");
    }

    //--- 9) Parametre kırpma + osiloskop tap --------------------------------
    {
        SynthEngine engine;
        engine.prepare (testSampleRate, blockSize);

        engine.setParam (SynthEngine::cutoff, 1.0f);
        check (engine.getParam (SynthEngine::cutoff) == 20.0f, "Cutoff alt sinirda kirpilir");

        engine.setParam (SynthEngine::cutoff, 99999.0f);
        check (engine.getParam (SynthEngine::cutoff) == 20000.0f, "Cutoff ust sinirda kirpilir");

        engine.setParam (SynthEngine::osc1Wave, 99.0f);
        check (engine.getParam (SynthEngine::osc1Wave) == 3.0f, "Dalga secimi gecerli aralikta kirpilir");

        engine.setParam (SynthEngine::lfoRate, -5.0f);
        check (engine.getParam (SynthEngine::lfoRate) == 0.05f, "LFO hizi alt sinirda kirpilir");

        setSinePatch (engine);
        juce::ignoreUnused (renderCollect (engine, 0.1));

        std::vector<float> tapped (1024, 0.0f);
        const int numTapped = engine.getScopeTap().pull (tapped.data(), static_cast<int> (tapped.size()));

        check (numTapped > 0, "Osiloskop tap'i ornek tasir");
        check (maxAbs (tapped) > 0.0f, "Tap'teki ornekler sifir degil");
    }

    //--- 10) Mod matrisi: velocity -> pitch ----------------------------------
    {
        auto renderAtVelocity = [] (float velocity)
        {
            SynthEngine engine;
            engine.prepare (testSampleRate, blockSize);
            setSinePatch (engine);
            engine.setParam (SynthEngine::mod1Source, 6.0f); // Velocity
            engine.setParam (SynthEngine::mod1Dest, 1.0f);   // Pitch
            engine.setParam (SynthEngine::mod1Amount, 100.0f);

            return renderCollect (engine, 0.5, velocity, 69);
        };

        const auto quiet = renderAtVelocity (0.25f);
        const auto loud  = renderAtVelocity (1.0f);

        const auto quietFrequency = estimatedFrequency (quiet,
                                                        static_cast<size_t> (testSampleRate * 0.2),
                                                        static_cast<size_t> (testSampleRate * 0.45));
        const auto loudFrequency  = estimatedFrequency (loud,
                                                        static_cast<size_t> (testSampleRate * 0.2),
                                                        static_cast<size_t> (testSampleRate * 0.45));

        check (loudFrequency > quietFrequency * 1.4f,
               "Mod matrisi velocity -> pitch ("
                   + juce::String (quietFrequency, 1) + " Hz / "
                   + juce::String (loudFrequency, 1) + " Hz)");
    }

    //--- 11) LFO 2: altı dalga biçimi ---------------------------------------
    {
        bool allLfo2Ok = true;

        for (int shape = 0; shape < 6; ++shape)
        {
            SynthEngine engine;
            engine.prepare (testSampleRate, blockSize);
            setSinePatch (engine);
            engine.setParam (SynthEngine::lfo2Wave, static_cast<float> (shape));
            engine.setParam (SynthEngine::lfo2Rate, 6.0f);
            engine.setParam (SynthEngine::lfo2Fade, 0.0f);
            engine.setParam (SynthEngine::mod1Source, 2.0f);  // LFO 2
            engine.setParam (SynthEngine::mod1Dest, 15.0f);   // Amp Level
            engine.setParam (SynthEngine::mod1Amount, 80.0f);

            const auto samples = renderCollect (engine, 0.3);

            if (! allFinite (samples) || rmsOf (samples) < 0.001f)
                allLfo2Ok = false;
        }

        check (allLfo2Ok, "LFO 2 alti dalga bicimi sesli ve sonlu");
    }

    //--- 12) Mod zarfı: yavaş açılış -> pitch ---------------------------------
    {
        SynthEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);
        engine.setParam (SynthEngine::mod1Source, 5.0f);  // Mod Env
        engine.setParam (SynthEngine::mod1Dest, 1.0f);    // Pitch
        engine.setParam (SynthEngine::mod1Amount, 50.0f);
        engine.setParam (SynthEngine::modAttack, 200.0f);
        engine.setParam (SynthEngine::modDecay, 5000.0f);
        engine.setParam (SynthEngine::modSustain, 100.0f);

        const auto samples = renderCollect (engine, 0.5);
        const auto early = estimatedFrequency (samples,
                                               static_cast<size_t> (testSampleRate * 0.02),
                                               static_cast<size_t> (testSampleRate * 0.10));
        const auto late  = estimatedFrequency (samples,
                                               static_cast<size_t> (testSampleRate * 0.35),
                                               static_cast<size_t> (testSampleRate * 0.45));

        check (late > early * 1.1f,
               "Mod zarfı pitch'i zamanla açar ("
                   + juce::String (early, 1) + " Hz / "
                   + juce::String (late, 1) + " Hz)");
    }

    //--- 13) Unison: 4 katman, tek nota --------------------------------------
    {
        SynthEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);
        engine.setParam (SynthEngine::unisonCount, 3.0f); // 4 katman
        engine.setParam (SynthEngine::unisonDetune, 25.0f);

        const auto samples = renderCollect (engine, 0.5);

        check (engine.getActiveVoiceCount() == 1, "Unison 4 tek nota tek ses kullanir");
        check (allFinite (samples) && rmsOf (samples) > 0.01f,
               "Unison 4 sesli ve sonlu");
    }

    //--- 14) Mono / legato nota yığını --------------------------------------
    {
        auto runMonoMode = [] (float mode)
        {
            SynthEngine engine;
            engine.prepare (testSampleRate, blockSize);
            setSinePatch (engine);
            engine.setParam (SynthEngine::voiceMode, mode);
            engine.setParam (SynthEngine::glide, 100.0f);

            juce::MidiBuffer events;
            juce::AudioBuffer<float> buffer (2, blockSize);
            juce::ScopedNoDenormals noDenormals;

            std::vector<float> samples;
            int activeDuringOverride = 0;

            auto renderBlocks = [&] (int blocks)
            {
                for (int block = 0; block < blocks; ++block)
                {
                    engine.render (buffer, events, blockSize);
                    events.clear();

                    for (int i = 0; i < blockSize; ++i)
                        samples.push_back (buffer.getReadPointer (0)[i]);
                }
            };

            events.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
            renderBlocks (20);

            events.addEvent (juce::MidiMessage::noteOn (1, 67, 0.8f), 0);
            renderBlocks (20);
            activeDuringOverride = engine.getActiveVoiceCount();

            events.addEvent (juce::MidiMessage::noteOff (1, 67), 0);
            renderBlocks (20);

            events.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
            renderBlocks (60);

            return std::make_pair (samples, activeDuringOverride);
        };

        for (const auto mode : { 1.0f, 2.0f })
        {
            const auto result = runMonoMode (mode);
            const auto& samples = result.first;

            check (result.second == 1,
                   juce::String (mode == 1.0f ? "Mono" : "Legato")
                       + " modunda tek ses aktif");
            check (allFinite (samples) && rmsOf (samples) > 0.01f,
                   juce::String (mode == 1.0f ? "Mono" : "Legato")
                       + " cikisi sesli ve sonlu");
        }
    }

    //--- 15) Ring mod + hard sync -------------------------------------------
    {
        SynthEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);
        engine.setParam (SynthEngine::osc1Level, 0.0f);
        engine.setParam (SynthEngine::osc2Level, 0.0f);
        engine.setParam (SynthEngine::ringMod, 100.0f);

        const auto ring = renderCollect (engine, 0.3);

        check (allFinite (ring) && rmsOf (ring) > 0.001f,
               "Ring mod osilator seviyeleri kapaliyken duyulur");

        SynthEngine syncEngine;
        syncEngine.prepare (testSampleRate, blockSize);
        setSinePatch (syncEngine);
        syncEngine.setParam (SynthEngine::osc1Wave, 2.0f);
        syncEngine.setParam (SynthEngine::osc2Wave, 2.0f);
        syncEngine.setParam (SynthEngine::osc2Level, 100.0f);
        syncEngine.setParam (SynthEngine::osc2Tune, 7.0f);
        syncEngine.setParam (SynthEngine::syncOsc2, 1.0f);

        const auto synced = renderCollect (syncEngine, 0.3);

        check (allFinite (synced) && rmsOf (synced) > 0.001f,
               "Hard sync sesli ve sonlu");
    }

    //--- 16) Analog drift ----------------------------------------------------
    {
        SynthEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);
        engine.setParam (SynthEngine::drift, 100.0f);

        const auto samples = renderCollect (engine, 2.0);
        const auto first = estimatedFrequency (samples,
                                               static_cast<size_t> (testSampleRate * 0.25),
                                               static_cast<size_t> (testSampleRate * 0.45));
        const auto second = estimatedFrequency (samples,
                                                static_cast<size_t> (testSampleRate * 1.35),
                                                static_cast<size_t> (testSampleRate * 1.55));

        check (allFinite (samples) && std::abs (first - second) > 0.05f,
               "Analog drift frekansi hafifce kaydirir ("
                   + juce::String (first, 2) + " Hz / "
                   + juce::String (second, 2) + " Hz)");
    }

    //--- 17) Unison canli gecisi tik uretmez ---------------------------------
    {
        SynthEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);

        juce::MidiBuffer events;
        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::ScopedNoDenormals noDenormals;

        std::vector<float> samples;

        auto renderBlocks = [&] (int blocks)
        {
            for (int block = 0; block < blocks; ++block)
            {
                engine.render (buffer, events, blockSize);
                events.clear();

                for (int i = 0; i < blockSize; ++i)
                    samples.push_back (buffer.getReadPointer (0)[i]);
            }
        };

        events.addEvent (juce::MidiMessage::noteOn (1, 69, 0.8f), 0);
        renderBlocks (20);

        engine.setParam (SynthEngine::unisonCount, 3.0f); // 1 -> 4 katman
        engine.setParam (SynthEngine::unisonDetune, 20.0f);
        renderBlocks (40);

        check (maxStep (samples) < 0.06f,
               "Unison canli gecisi tik uretmez (adim: "
                   + juce::String (maxStep (samples), 4) + ")");
    }

    //--- 18) Mono yeniden tetikleme tik uretmez ------------------------------
    {
        SynthEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);
        engine.setParam (SynthEngine::voiceMode, 1.0f);

        juce::MidiBuffer events;
        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::ScopedNoDenormals noDenormals;

        std::vector<float> samples;

        auto renderBlocks = [&] (int blocks)
        {
            for (int block = 0; block < blocks; ++block)
            {
                engine.render (buffer, events, blockSize);
                events.clear();

                for (int i = 0; i < blockSize; ++i)
                    samples.push_back (buffer.getReadPointer (0)[i]);
            }
        };

        events.addEvent (juce::MidiMessage::noteOn (1, 69, 0.8f), 0);
        renderBlocks (20);

        events.addEvent (juce::MidiMessage::noteOn (1, 72, 0.8f), 0);
        renderBlocks (20);

        events.addEvent (juce::MidiMessage::noteOff (1, 72), 0);
        renderBlocks (20);

        events.addEvent (juce::MidiMessage::noteOff (1, 69), 0);
        renderBlocks (40);

        check (maxStep (samples) < 0.06f,
               "Mono yeniden tetikleme tik uretmez (adim: "
                   + juce::String (maxStep (samples), 4) + ")");
    }

    //==========================================================================
    // Ses karti toleransi + klavye takibi (v0.5)
    //==========================================================================
    //==========================================================================
    // LFO tempo kilidi ve kutupluluk (v0.8)
    //==========================================================================
    std::printf ("\nRandom kapsami\n");
    {
        using Randomizer = phly::core::SynthRandomizer;
        const auto& type = phly::core::SynthEngine::getParamType();

        // 1) Yalnizca desen: sese HIC dokunulmaz.
        {
            juce::Random seed (11);
            Randomizer::Scope scope;
            scope.sound = false;
            scope.sequencer = true;

            const auto values = Randomizer::generate (type, {}, Randomizer::Mode::randomize,
                                                      1.0f, seed, scope);

            bool onlySequencer = true;

            for (const auto& [id, value] : values)
            {
                juce::ignoreUnused (value);

                if (! (id == "seqOn" || id == "seqLength"
                       || id.startsWith ("seqNote") || id.startsWith ("seqStepOn")))
                    onlySequencer = false;
            }

            check (onlySequencer, "kapsam: ses kapaliyken yalnizca desen yazilir");
            check (values.count ("seqOn") == 1 && values.at ("seqOn") > 0.5f,
                   "kapsam: desen istenince SEQ acilir");
        }

        // 2) Desen MUZIKAL: notalar bir gamin dereceleri (+/- oktav).
        {
            bool allInScale = true;
            int playingSteps = 0;

            for (int attempt = 0; attempt < 12; ++attempt)
            {
                juce::Random seed (200 + attempt);
                Randomizer::Scope scope;
                scope.sound = false;
                scope.sequencer = true;

                const auto values = Randomizer::generate (type, {}, Randomizer::Mode::randomize,
                                                          1.0f, seed, scope);

                for (int step = 1; step <= 16; ++step)
                {
                    const auto note = (int) values.at ("seqNote" + juce::String (step));
                    auto degree = ((note % 12) + 12) % 12;

                    // Uc gamin birlesimi: 0,2,3,4,5,7,8,9,10,11 (1 ve 6 yok).
                    if (degree == 1 || degree == 6)
                        allInScale = false;

                    if (values.at ("seqStepOn" + juce::String (step)) > 0.5f)
                        ++playingSteps;
                }
            }

            check (allInScale, "kapsam: desen notalari gam derecelerinden");
            check (playingSteps > 12 * 16 / 2,
                   "kapsam: adimlarin cogu calar (" + juce::String (playingSteps) + "/192)");
        }

        // 3) Yalnizca ses: desene dokunulmaz (varsayilan kapsam).
        {
            juce::Random seed (33);
            const auto values = Randomizer::generate (type, {}, Randomizer::Mode::randomize,
                                                      1.0f, seed);

            bool touchesSequencer = false;

            for (const auto& [id, value] : values)
            {
                juce::ignoreUnused (value);

                if (id.startsWith ("seq"))
                    touchesSequencer = true;
            }

            check (! touchesSequencer, "kapsam: varsayilan kapsam desene dokunmaz");
        }
    }

    std::printf ("\nLFO tempo kilidi\n");
    {
        using Engine = phly::core::SynthEngine;

        // LFO1 -> amp seviyesi (kare dalga): cikisin kac kez acilip
        // kapandigini sayarak LFO frekansini ol?eriz.
        const auto cyclesPerSecond = [] (bool synced, float freeRate, int division)
        {
            Engine engine;
            engine.prepare (testSampleRate, blockSize);

            engine.setParam (Engine::lfoWave, 3.0f);        // kare
            engine.setParam (Engine::lfoSync, synced ? 1.0f : 0.0f);
            engine.setParam (Engine::lfoDivision, (float) division);
            engine.setParam (Engine::lfoRate, freeRate);
            engine.setParam (Engine::ampSustain, 100.0f);
            engine.setParam (Engine::ampAttack, 1.0f);

            // Mod slot 1: LFO1 -> Amp Level, tam miktar.
            engine.setParam (Engine::mod1Source, 1.0f);     // LFO 1
            engine.setParam (Engine::mod1Dest, 15.0f);      // Amp Level
            engine.setParam (Engine::mod1Amount, 100.0f);

            juce::AudioBuffer<float> buffer (2, blockSize);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 0);

            double ppq = 0.0;
            const auto quartersPerBlock = 120.0 / 60.0 * blockSize / testSampleRate;

            std::vector<float> levels;

            for (int block = 0; block < (int) (3.0 * testSampleRate / blockSize); ++block)
            {
                engine.setTransport (120.0, ppq, true);
                engine.render (buffer, midi, blockSize);
                midi.clear();
                ppq += quartersPerBlock;

                levels.push_back (buffer.getMagnitude (0, blockSize));
            }

            // Son iki saniyede (zarf oturmusken) esik gecislerini say; kenar
            // sayimi pencere sinirinda bir dongu kaybedebilir, bu yuzden
            // uzun pencere + frekansa cevirme kullanilir.
            const auto start = levels.size() / 3;
            float peak = 0.0f;

            for (size_t i = start; i < levels.size(); ++i)
                peak = juce::jmax (peak, levels[i]);

            const auto threshold = peak * 0.5f;
            int risingEdges = 0;

            for (size_t i = start + 1; i < levels.size(); ++i)
                if (levels[i - 1] <= threshold && levels[i] > threshold)
                    ++risingEdges;

            return (float) risingEdges / 2.0f; // dongu / saniye
        };

        // 120 BPM'de 1/4 = saniyede 2 dongu (division indeksi 2 = "1/4").
        const auto synced = cyclesPerSecond (true, 0.5f, 2);
        check (std::abs (synced - 2.0f) < 0.6f,
               "LFO: 120 BPM / 1-4 kilidi -> saniyede 2 dongu ("
                   + juce::String (synced, 1) + ")");

        // Serbest kipte hiz knob'u gecerlidir (5 Hz -> 5 dongu).
        const auto free = cyclesPerSecond (false, 5.0f, 2);
        check (std::abs (free - 5.0f) < 0.6f,
               "LFO: serbest kipte hiz knob'u gecerli ("
                   + juce::String (free, 1) + " dongu/sn)");

        // Kilitli kipte RATE knob'u artik etkisizdir.
        const auto syncedIgnoresRate = cyclesPerSecond (true, 9.0f, 2);
        check (std::abs (syncedIgnoresRate - 2.0f) < 0.6f,
               "LFO: kilitliyken RATE knob'u etkisiz ("
                   + juce::String (syncedIgnoresRate, 1) + ")");

        // Kutupluluk: unipolar LFO yalnizca YUKARI module eder, yani ayni
        // derinlikte ortalama parlaklik bipolar'dan yuksektir.
        const auto brightness = [] (bool unipolar)
        {
            Engine engine;
            engine.prepare (testSampleRate, blockSize);

            engine.setParam (Engine::cutoff, 700.0f);
            engine.setParam (Engine::lfoWave, 3.0f);
            engine.setParam (Engine::lfoPolarity, unipolar ? 1.0f : 0.0f);
            engine.setParam (Engine::lfoRate, 6.0f);
            engine.setParam (Engine::lfoToCutoff, 1.5f);
            engine.setParam (Engine::ampSustain, 100.0f);

            juce::AudioBuffer<float> buffer (2, blockSize);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 48, 0.9f), 0);

            double sum = 0.0;
            int counted = 0;

            for (int block = 0; block < (int) (1.5 * testSampleRate / blockSize); ++block)
            {
                engine.render (buffer, midi, blockSize);
                midi.clear();

                if (block < 20)
                    continue;

                sum += buffer.getRMSLevel (0, 0, blockSize);
                ++counted;
            }

            return counted > 0 ? (float) (sum / counted) : 0.0f;
        };

        const auto bipolarLevel = brightness (false);
        const auto unipolarLevel = brightness (true);

        check (unipolarLevel > bipolarLevel,
               "LFO: unipolar yalnizca yukari module eder ("
                   + juce::String (bipolarLevel, 4) + " -> "
                   + juce::String (unipolarLevel, 4) + ")");
    }

    std::printf ("\nAnalog davranis\n");
    {
        // Yardimci: tek nota calip belirli bir bandin enerjisini olcer.
        const auto renderNote = [] (phly::core::SynthEngine& engine, int note,
                                    int blocks, juce::AudioBuffer<float>& out)
        {
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.9f), 0);

            juce::AudioBuffer<float> block (2, blockSize);
            out.setSize (2, blocks * blockSize, false, true, true);
            out.clear();

            for (int i = 0; i < blocks; ++i)
            {
                engine.render (block, midi, blockSize);
                midi.clear();

                for (int channel = 0; channel < 2; ++channel)
                    out.copyFrom (channel, i * blockSize, block, channel, 0, blockSize);
            }
        };

        // 1) Ayni nota iki FARKLI ses kartinda calindiginda birebir ayni
        //    degildir (akorlarin canli duyulmasinin sebebi budur).
        {
            phly::core::SynthEngine engine;
            engine.prepare (testSampleRate, blockSize);
            engine.setParam (phly::core::SynthEngine::drift, 0.0f); // taban tolerans yeter

            juce::AudioBuffer<float> first, second;

            // Ilk nota 1. sesi, sonraki ayni anda calinan nota 2. sesi kullanir.
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 0);

            juce::AudioBuffer<float> block (2, blockSize);
            engine.render (block, midi, blockSize);   // ses 1 ayrildi
            first.makeCopyOf (block);

            // Ayni notayi serbest birak, yeni nota farkli bir ses kartina duser.
            juce::MidiBuffer off;
            off.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
            engine.render (block, off, blockSize);

            juce::MidiBuffer again;
            again.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 0);
            engine.render (block, again, blockSize);
            second.makeCopyOf (block);

            float maxDifference = 0.0f;

            for (int i = 0; i < blockSize; ++i)
                maxDifference = juce::jmax (maxDifference,
                                            std::abs (first.getSample (0, i) - second.getSample (0, i)));

            check (maxDifference > 1.0e-6f,
                   "analog: ayni nota farkli ses kartinda birebir ayni degil (fark "
                       + juce::String (maxDifference, 6) + ")");
        }

        // Not: sapmanin makullugu ayrica olculmuyor - yukaridaki A4 testi
        // (440 Hz +- 2 Hz = +-8 cent) zaten ses karti sapmasini da kapsiyor.

        // 3) Klavye takibi: %100'de bir oktav yukari nota, filtreyi de bir
        //    oktav yukari tasir -> yuksek notada parlaklik korunur.
        {
            const auto brightnessFor = [&] (float keyTrack, int note)
            {
                phly::core::SynthEngine engine;
                engine.prepare (testSampleRate, blockSize);
                engine.setParam (phly::core::SynthEngine::cutoff, 400.0f);
                engine.setParam (phly::core::SynthEngine::filterKeyTrack, keyTrack);
                engine.setParam (phly::core::SynthEngine::ampSustain, 100.0f);

                juce::AudioBuffer<float> rendered;
                renderNote (engine, note, 40, rendered);

                return rendered.getMagnitude (0, 20 * blockSize, 20 * blockSize);
            };

            // C5 (72) notasi, kesim 400 Hz: takip kapaliyken ciddi sonuk,
            // acikken filtre notayla birlikte yukari gider.
            const auto withoutTracking = brightnessFor (0.0f, 72);
            const auto withTracking    = brightnessFor (100.0f, 72);

            check (withTracking > withoutTracking * 1.3f,
                   "analog: klavye takibi yuksek notada parlakligi korur ("
                       + juce::String (withoutTracking, 4) + " -> "
                       + juce::String (withTracking, 4) + ")");

            // Referans nota (C4 = 60) takipten etkilenmemeli.
            const auto referenceOff = brightnessFor (0.0f, 60);
            const auto referenceOn  = brightnessFor (100.0f, 60);

            check (std::abs (referenceOn - referenceOff) < referenceOff * 0.1f + 0.001f,
                   "analog: referans notada (C4) takip etkisiz");
        }
    }

    //==========================================================================
    // Analog zarf (v0.5) — ustel kademeler, juce::ADSR yerine.
    //==========================================================================
    std::printf ("\nAnalog zarf\n");
    {
        using Envelope = phly::core::AnalogEnvelope;

        Envelope::Parameters parameters;
        parameters.attack  = 0.050f;  // 50 ms
        parameters.decay   = 0.200f;  // 200 ms
        parameters.sustain = 0.5f;
        parameters.release = 0.100f;  // 100 ms

        // 1) Attack gercekten verilen surede tepeye ulasir.
        {
            Envelope envelope;
            envelope.setSampleRate (testSampleRate);
            envelope.setParameters (parameters);
            envelope.reset();
            envelope.noteOn();

            int samplesToPeak = -1;

            for (int i = 0; i < (int) testSampleRate; ++i)
            {
                if (envelope.getNextSample() >= 0.999f)
                {
                    samplesToPeak = i;
                    break;
                }
            }

            const auto expected = (int) (0.050 * testSampleRate);
            check (samplesToPeak > 0 && std::abs (samplesToPeak - expected) < expected / 10,
                   "zarf: 50 ms attack tepeye 50 ms'de ulasir ("
                       + juce::String (samplesToPeak * 1000.0 / testSampleRate, 1) + " ms)");
        }

        // 2) Decay verilen surede sustain'e iner ve DISBUKEYDIR (ustel):
        //    yarim surede dogrusal orta noktanin ALTINDA olmalidir.
        {
            Envelope envelope;
            envelope.setSampleRate (testSampleRate);
            envelope.setParameters (parameters);
            envelope.reset();
            envelope.noteOn();

            // Attack'i bitir.
            while (envelope.getNextSample() < 0.999f) {}

            const auto decaySamples = (int) (0.200 * testSampleRate);
            float halfway = 0.0f;

            for (int i = 0; i < decaySamples; ++i)
            {
                const auto v = envelope.getNextSample();

                if (i == decaySamples / 2)
                    halfway = v;
            }

            const auto atEnd = envelope.getNextSample();
            const auto linearMidpoint = 0.5f * (1.0f + parameters.sustain); // 0.75

            check (std::abs (atEnd - parameters.sustain) < 0.02f,
                   "zarf: decay verilen surede sustain'e iner ("
                       + juce::String (atEnd, 3) + ")");

            check (halfway < linearMidpoint - 0.05f,
                   "zarf: decay DISBUKEY (ustel) - yarida " + juce::String (halfway, 3)
                       + " < dogrusal " + juce::String (linearMidpoint, 3));
        }

        // 3) Release sifira iner ve zarf kapanir (takili ses kalmaz).
        {
            Envelope envelope;
            envelope.setSampleRate (testSampleRate);
            envelope.setParameters (parameters);
            envelope.reset();
            envelope.noteOn();

            for (int i = 0; i < (int) (0.3 * testSampleRate); ++i)
                envelope.getNextSample();

            envelope.noteOff();

            int samplesToSilence = -1;

            for (int i = 0; i < (int) testSampleRate; ++i)
            {
                envelope.getNextSample();

                if (! envelope.isActive())
                {
                    samplesToSilence = i;
                    break;
                }
            }

            const auto expected = (int) (0.100 * testSampleRate);
            check (samplesToSilence > 0 && std::abs (samplesToSilence - expected) < expected / 5,
                   "zarf: 100 ms release sonunda kapanir ("
                       + juce::String (samplesToSilence * 1000.0 / testSampleRate, 1) + " ms)");
        }

        // 4) Cok kisa kademeler: NaN/Inf yok, deger sinirli.
        {
            Envelope envelope;
            envelope.setSampleRate (testSampleRate);

            Envelope::Parameters instant;
            instant.attack = 0.0f;
            instant.decay = 0.0f;
            instant.sustain = 0.0f;
            instant.release = 0.0f;

            envelope.setParameters (instant);
            envelope.reset();
            envelope.noteOn();

            bool finite = true;
            float peak = 0.0f;

            for (int i = 0; i < 1000; ++i)
            {
                const auto v = envelope.getNextSample();
                finite = finite && std::isfinite (v);
                peak = juce::jmax (peak, std::abs (v));
            }

            check (finite && peak <= 1.0f, "zarf: sifir sureli kademeler guvenli");
        }
    }

    //==========================================================================
    // Analog karakterli filtre (v0.5) — rezonans yolunda yumusak doyum.
    //==========================================================================
    std::printf ("\nAnalog filtre\n");
    {
        namespace sf = phly::core::synth_filter;

        const auto coefficients = phly::filter_dsp::makeCoefficients (
            1000.0f, phly::filter_dsp::resonanceToK (0.9f), testSampleRate);

        // 1) nonlinearity = 0 -> dogrusal cekirdekle ORNEK-ORNEK ayni.
        {
            phly::filter_dsp::Channel linearState;
            sf::Channel synthState;
            juce::Random rng (1234);
            float maxDifference = 0.0f;

            for (int i = 0; i < 4000; ++i)
            {
                const auto input = rng.nextFloat() * 2.0f - 1.0f;
                const auto a = phly::filter_dsp::process (input, linearState, coefficients).lp;
                const auto b = sf::process (input, synthState, coefficients, 0.0f).lp;
                maxDifference = juce::jmax (maxDifference, std::abs (a - b));
            }

            check (maxDifference == 0.0f,
                   "filtre: nonlinearity 0 -> dogrusal cekirdekle birebir ayni");
        }

        // 2) Kucuk sinyalde egri neredeyse dogrusal: sessiz pasajlar temiz.
        {
            phly::filter_dsp::Channel linearState;
            sf::Channel synthState;
            float maxDifference = 0.0f;

            for (int i = 0; i < 4000; ++i)
            {
                const auto input = 0.02f * std::sin (juce::MathConstants<float>::twoPi
                                                     * 300.0f * (float) i / (float) testSampleRate);
                const auto a = phly::filter_dsp::process (input, linearState, coefficients).lp;
                const auto b = sf::process (input, synthState, coefficients, 1.0f).lp;
                maxDifference = juce::jmax (maxDifference, std::abs (a - b));
            }

            check (maxDifference < 0.002f,
                   "filtre: kucuk sinyalde doyum neredeyse gorunmez (fark "
                       + juce::String (maxDifference, 5) + ")");
        }

        // 3) Yuksek seviyede rezonans tepesi SIKISIR (analog davranis):
        //    giris 10 kat artinca cikis 10 kattan az artar.
        {
            const auto peakFor = [&] (float amplitude)
            {
                sf::Channel state;
                float peak = 0.0f;

                for (int i = 0; i < 8000; ++i)
                {
                    const auto input = amplitude * std::sin (juce::MathConstants<float>::twoPi
                                                             * 1000.0f * (float) i / (float) testSampleRate);
                    const auto out = sf::process (input, state, coefficients, 1.0f).lp;

                    if (i > 4000)
                        peak = juce::jmax (peak, std::abs (out));
                }

                return peak;
            };

            const auto quiet = peakFor (0.05f);
            const auto loud  = peakFor (0.5f);
            const auto ratio = loud / juce::jmax (1.0e-9f, quiet);

            check (ratio < 9.0f && ratio > 1.0f,
                   "filtre: yuksek seviyede rezonans sikisir (10x giris -> "
                       + juce::String (ratio, 2) + "x cikis)");
        }

        // 4) Kararlilik: maksimum rezonans + cok yuksek giris -> sonlu ve sinirli.
        {
            const auto hot = phly::filter_dsp::makeCoefficients (
                200.0f, phly::filter_dsp::resonanceToK (1.0f), testSampleRate);

            sf::Channel state;
            float peak = 0.0f;
            bool finite = true;

            for (int i = 0; i < 48000; ++i)
            {
                const auto input = 4.0f * std::sin (juce::MathConstants<float>::twoPi
                                                    * 200.0f * (float) i / (float) testSampleRate);
                const auto out = sf::process (input, state, hot, 1.0f).lp;

                finite = finite && std::isfinite (out);
                peak = juce::jmax (peak, std::abs (out));
            }

            check (finite, "filtre: maksimum rezonans + 4.0 giris -> sonlu");
            check (peak < 40.0f, "filtre: patlamiyor (tepe " + juce::String (peak, 2) + ")");
        }
    }

    //==========================================================================
    // Arpeggiator (v0.4) — nota akisini donusturen katman.
    //==========================================================================
    std::printf ("\nArpeggiator\n");
    {
        using Arp = phly::core::Arpeggiator;

        // Yardimci: verilen ayarla N ornek calistirip uretilen nota-on
        // dizisini toplar (notalar sirayla).
        const auto collectNotes = [] (Arp& arp, const Arp::Settings& settings,
                                      const juce::MidiBuffer& input, int totalSamples)
        {
            std::vector<int> notes;
            juce::MidiBuffer output;
            juce::MidiBuffer blockInput;
            int done = 0;

            while (done < totalSamples)
            {
                const int thisBlock = juce::jmin (blockSize, totalSamples - done);

                blockInput.clear();
                blockInput.addEvents (input, done, thisBlock, -done);

                arp.process (blockInput, output, thisBlock, settings);

                for (const auto metadata : output)
                    if (metadata.getMessage().isNoteOn())
                        notes.push_back (metadata.getMessage().getNoteNumber());

                done += thisBlock;
            }

            return notes;
        };

        // C major akoru basili tutulur (60 / 64 / 67).
        juce::MidiBuffer chord;
        // Ayni ornekte basilir: arp ilk adimi tutulan TUM notalarla kurar.
        // (Gercek klavyede notalar ms arayla gelir; arp o zaman ilk gelen
        // notayla baslar - bilincli davranis, test bunu olcmuyor.)
        chord.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
        chord.addEvent (juce::MidiMessage::noteOn (1, 64, 0.8f), 0);
        chord.addEvent (juce::MidiMessage::noteOn (1, 67, 0.8f), 0);

        Arp::Settings settings;
        settings.on = true;
        settings.division = 6;   // 1/16
        settings.octaves = 1;
        settings.gate = 0.5f;
        settings.bpm = 120.0;
        settings.transportPlaying = false;

        // 120 BPM'de 1/16 = 0.125 s = 6000 ornek (48 kHz). 1 saniye -> 8 adim.
        const int oneSecond = (int) testSampleRate;

        {
            Arp arp;
            arp.prepare (testSampleRate);
            settings.mode = (int) Arp::Mode::up;

            const auto notes = collectNotes (arp, settings, chord, oneSecond);

            check ((int) notes.size() == 8,
                   "arp: 120 BPM / 1-16 -> saniyede 8 adim (" + juce::String ((int) notes.size()) + ")");

            const bool upPattern = notes.size() >= 6
                                   && notes[0] == 60 && notes[1] == 64 && notes[2] == 67
                                   && notes[3] == 60 && notes[4] == 64 && notes[5] == 67;
            check (upPattern, "arp: UP deseni 60-64-67 dongusu");
        }

        {
            Arp arp;
            arp.prepare (testSampleRate);
            settings.mode = (int) Arp::Mode::down;

            const auto notes = collectNotes (arp, settings, chord, oneSecond / 2);
            const bool downPattern = notes.size() >= 3 && notes[0] == 67 && notes[1] == 64 && notes[2] == 60;
            check (downPattern, "arp: DOWN deseni 67-64-60");
        }

        {
            Arp arp;
            arp.prepare (testSampleRate);
            settings.mode = (int) Arp::Mode::upDown;

            const auto notes = collectNotes (arp, settings, chord, oneSecond);
            // Uclar tekrarlanmaz: 60 64 67 64 60 64 ...
            const bool pattern = notes.size() >= 5
                                 && notes[0] == 60 && notes[1] == 64 && notes[2] == 67
                                 && notes[3] == 64 && notes[4] == 60;
            check (pattern, "arp: UP-DOWN uclari tekrarlamaz");
        }

        {
            Arp arp;
            arp.prepare (testSampleRate);
            settings.mode = (int) Arp::Mode::up;
            settings.octaves = 3;

            // 9 adim icin iki saniye gerekir (saniyede 8 adim).
            const auto notes = collectNotes (arp, settings, chord, oneSecond * 2);
            const bool pattern = notes.size() >= 9
                                 && notes[3] == 72 && notes[4] == 76 && notes[5] == 79
                                 && notes[6] == 84 && notes[7] == 88 && notes[8] == 91;
            check (pattern, "arp: 3 oktav yukari uzanir (+12 / +24)");
            settings.octaves = 1;
        }

        {
            // Gate: nota, adim boyunun ~yarisinda kapanir.
            Arp arp;
            arp.prepare (testSampleRate);
            settings.mode = (int) Arp::Mode::up;
            settings.gate = 0.5f;

            juce::MidiBuffer output;
            juce::MidiBuffer blockInput;
            blockInput.addEvents (chord, 0, 6000, 0);

            int noteOnAt = -1;
            int noteOffAt = -1;
            int consumed = 0;

            while (consumed < 6000 && noteOffAt < 0)
            {
                const int thisBlock = juce::jmin (blockSize, 6000 - consumed);
                arp.process (blockInput, output, thisBlock, settings);

                for (const auto metadata : output)
                {
                    const auto position = consumed + metadata.samplePosition;

                    if (metadata.getMessage().isNoteOn() && noteOnAt < 0)
                        noteOnAt = position;
                    else if (metadata.getMessage().isNoteOff() && noteOffAt < 0)
                        noteOffAt = position;
                }

                blockInput.clear();
                consumed += thisBlock;
            }

            const auto length = noteOffAt - noteOnAt;
            check (noteOnAt >= 0 && noteOffAt > noteOnAt && std::abs (length - 3000) < 600,
                   "arp: gate %50 -> nota adimin yarisi kadar surer ("
                       + juce::String (length) + " ornek)");
        }

        {
            // Tuslar birakilinca arp susar ve TAKILI NOTA BIRAKMAZ.
            Arp arp;
            arp.prepare (testSampleRate);
            settings.mode = (int) Arp::Mode::up;
            settings.hold = false;

            juce::MidiBuffer input;
            input.addEvents (chord, 0, 1000, 0);
            input.addEvent (juce::MidiMessage::noteOff (1, 60), 7000);
            input.addEvent (juce::MidiMessage::noteOff (1, 64), 7001);
            input.addEvent (juce::MidiMessage::noteOff (1, 67), 7002);

            juce::MidiBuffer output;
            juce::MidiBuffer blockInput;
            int consumed = 0;
            int openNotes = 0;
            int notesAfterRelease = 0;

            while (consumed < 24000)
            {
                const int thisBlock = juce::jmin (blockSize, 24000 - consumed);
                blockInput.clear();
                blockInput.addEvents (input, consumed, thisBlock, -consumed);

                arp.process (blockInput, output, thisBlock, settings);

                for (const auto metadata : output)
                {
                    const auto message = metadata.getMessage();

                    if (message.isNoteOn())
                    {
                        ++openNotes;

                        if (consumed > 8000)
                            ++notesAfterRelease;
                    }
                    else if (message.isNoteOff())
                    {
                        --openNotes;
                    }
                }

                consumed += thisBlock;
            }

            check (notesAfterRelease == 0, "arp: tuslar birakilinca susar");
            check (openNotes == 0, "arp: acik kalan (takili) nota yok");
        }

        {
            // HOLD: tuslar birakilsa da calmaya devam eder.
            Arp arp;
            arp.prepare (testSampleRate);
            settings.hold = true;

            juce::MidiBuffer input;
            input.addEvents (chord, 0, 1000, 0);
            input.addEvent (juce::MidiMessage::noteOff (1, 60), 7000);
            input.addEvent (juce::MidiMessage::noteOff (1, 64), 7001);
            input.addEvent (juce::MidiMessage::noteOff (1, 67), 7002);

            const auto notes = collectNotes (arp, settings, input, 24000);
            check ((int) notes.size() >= 4, "arp: HOLD tuslar birakilinca da calar ("
                                                + juce::String ((int) notes.size()) + " adim)");
            settings.hold = false;
        }

        {
            // Step sequencer: kok = tutulan en alcak nota (akorun dibi);
            // adim notalari yarim ton ekler ve desen uzunlugunda doner.
            Arp arp;
            arp.prepare (testSampleRate);
            settings.mode = (int) Arp::Mode::down;
            settings.sequencerOn = true;
            settings.sequencerLength = 4;
            settings.sequencerNotes = { 0, 7, 12, -12 };
            settings.sequencerGates.fill (true);

            const auto notes = collectNotes (arp, settings, chord, oneSecond);

            const bool pattern = notes.size() >= 8
                                 && notes[0] == 60 && notes[1] == 67
                                 && notes[2] == 72 && notes[3] == 48
                                 && notes[4] == 60 && notes[5] == 67;
            check (pattern, "seq: 0 +7 +12 -12 deseni kok notadan (60-67-72-48)");
            check (! notes.empty() && notes[0] == 60,
                   "seq: acikken arp modu yok sayilir, kok en alcak nota");
        }

        {
            // Kapali adim susar; zamanlama ilerlemeye devam eder.
            Arp arp;
            arp.prepare (testSampleRate);
            settings.sequencerOn = true;
            settings.sequencerLength = 4;
            settings.sequencerNotes = { 0, 7, 12, -12 };
            settings.sequencerGates = { true, false, true, true };

            const auto notes = collectNotes (arp, settings, chord, oneSecond);

            const bool rests = notes.size() >= 6
                               && notes[0] == 60 && notes[1] == 72
                               && notes[2] == 48 && notes[3] == 60;
            check (rests, "seq: kapali adim susar, desen kaymaz (60-72-48)");
            settings.sequencerOn = false;
        }

        {
            // Arp kapali: MIDI dokunulmadan gecer.
            Arp arp;
            arp.prepare (testSampleRate);
            settings.on = false;

            juce::MidiBuffer output;
            juce::MidiBuffer input;
            input.addEvents (chord, 0, 512, 0);
            input.addEvent (juce::MidiMessage::controllerEvent (1, 74, 64), 10);

            arp.process (input, output, blockSize, settings);

            check (output.getNumEvents() == input.getNumEvents(),
                   "arp: kapaliyken MIDI birebir gecer");
            settings.on = true;
        }

        {
            // Motor yolu: arp acikken tek tus basili tutmak ses uretir ve
            // nota tekrar tetiklenir (ses motoru arp'i goruyor).
            phly::core::SynthEngine engine;
            engine.prepare (testSampleRate, blockSize);
            engine.setParam (phly::core::SynthEngine::arpOn, 1.0f);
            engine.setParam (phly::core::SynthEngine::arpRate, 6.0f);
            engine.setTransport (120.0, 0.0, false);

            juce::AudioBuffer<float> buffer (2, blockSize);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 0);

            float peak = 0.0f;

            for (int block = 0; block < 90; ++block)
            {
                engine.render (buffer, midi, blockSize);
                midi.clear();
                peak = juce::jmax (peak, buffer.getMagnitude (0, blockSize));
            }

            check (peak > 0.001f, "arp: motor yolunda ses uretir (tepe "
                                      + juce::String (peak, 3) + ")");
            check (std::isfinite (peak), "arp: cikis sonlu");
        }

        {
            // Motor yolu: seq parametrelerinden nota gecmisine giden zincir.
            phly::core::SynthEngine engine;
            engine.prepare (testSampleRate, blockSize);
            engine.setParam (phly::core::SynthEngine::seqOn, 1.0f);
            engine.setParam (phly::core::SynthEngine::seqLength, 4.0f);
            engine.setParam (phly::core::SynthEngine::arpRate, 6.0f);
            engine.setParam (phly::core::SynthEngine::arpGate, 50.0f);

            constexpr int offsets[4] = { 0, 7, 12, -12 };

            for (int i = 0; i < 4; ++i)
            {
                engine.setParam (phly::core::SynthEngine::seqNote1 + i, (float) offsets[i]);
                engine.setParam (phly::core::SynthEngine::seqStepOn1 + i, 1.0f);
            }

            engine.setTransport (120.0, 0.0, false);

            juce::AudioBuffer<float> buffer (2, blockSize);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 0);

            for (int block = 0; block < 90; ++block)
            {
                engine.render (buffer, midi, blockSize);
                midi.clear();
            }

            const auto& arp = engine.getArpeggiator();
            const int write = arp.getPlayedNoteWritePos();
            std::vector<int> played;

            for (int i = 7; i >= 0; --i)
            {
                const int slot = (write - 1 - i + phly::core::Arpeggiator::uiHistorySize * 2)
                                 % phly::core::Arpeggiator::uiHistorySize;
                played.push_back (arp.getPlayedNoteAt (slot));
            }

            const bool pattern = played.size() >= 8
                                 && played[0] == 60 && played[1] == 67
                                 && played[2] == 72 && played[3] == 48;
            check (pattern, "seq: motor parametreleri nota gecmisine yansir (60-67-72-48)");
        }
    }

    //==========================================================================
    // SynthRandomizer: fikir üreteci sözleşmesi
    //==========================================================================
    {
        using phly::core::SynthRandomizer;

        const auto& type = phly::core::SynthEngine::getParamType();

        std::map<juce::String, const phly::core::ParamDescriptor*> descriptors;
        for (const auto& descriptor : type.params)
            descriptors[descriptor.id] = &descriptor;

        juce::Random seedA (424242), seedB (424242);
        const auto first = SynthRandomizer::generate (type, {}, SynthRandomizer::Mode::randomize,
                                                      1.0f, seedA);
        const auto second = SynthRandomizer::generate (type, {}, SynthRandomizer::Mode::randomize,
                                                       1.0f, seedB);

        check (! first.empty(), "randomizer: patch uretir");
        check (first == second, "randomizer: ayni tohum ayni patch");

        bool inRange = true, integralChoices = true, knownIds = true;

        for (const auto& [id, value] : first)
        {
            const auto found = descriptors.find (id);

            if (found == descriptors.end())
            {
                knownIds = false;
                continue;
            }

            const auto* descriptor = found->second;

            if (value < descriptor->range.start - 0.001f || value > descriptor->range.end + 0.001f)
                inRange = false;

            if ((descriptor->kind == phly::core::ParamKind::Selector
                 || descriptor->kind == phly::core::ParamKind::Toggle)
                && std::abs (value - std::round (value)) > 0.001f)
                integralChoices = false;
        }

        check (knownIds, "randomizer: yalnizca tanimli parametreler");
        check (inRange, "randomizer: degerler parametre araliginda");
        check (integralChoices, "randomizer: secici degerleri tam sayi");

        const auto untouched = [&first] (const char* id) { return first.find (id) == first.end(); };
        check (untouched ("output") && untouched ("arpOn"),
               "randomizer: output ve arp durumuna dokunmaz");

        const auto audible = [&first] (const char* id)
        {
            const auto found = first.find (id);
            return found != first.end() && found->second > 5.0f;
        };

        check (audible ("osc1Level") || audible ("osc2Level") || audible ("osc3Level")
                   || audible ("subLevel") || audible ("noiseLevel"),
               "randomizer: en az bir ses kaynagi duyulur");

        // vary: mevcut patch'in karakteri korunur (surekli degerler dar bantta).
        juce::Random varySeed (7);
        const auto varied = SynthRandomizer::generate (type, first, SynthRandomizer::Mode::vary,
                                                       0.2f, varySeed);

        bool withinSpread = true;

        for (const auto& [id, value] : varied)
        {
            const auto found = descriptors.find (id);

            if (found == descriptors.end())
                continue;

            const auto* descriptor = found->second;

            if (descriptor->kind != phly::core::ParamKind::Knob)
                continue; // seciciler kucuk olasilikla degisir; sapma siniri yok

            const auto base = first.at (id);
            const auto spread = (descriptor->range.end - descriptor->range.start) * 0.18f * 0.2f;

            if (std::abs (value - base) > spread + 0.01f)
                withinSpread = false;
        }

        check (! varied.empty(), "randomizer: vary patch uretir");
        check (withinSpread, "randomizer: vary dar sapmada kalir");

        //----------------------------------------------------------------------
        // Rastgelelikten çıkarma (v0.7.1): kullanıcının sabitlediği parametre
        // üreteç tarafından hiç yazılmamalı. Liste metin olarak saklanır;
        // boş/boşluklu/tekrar parçalar temizlenir, kodlama sıralıdır.
        //----------------------------------------------------------------------
        {
            namespace excl = phly::core::RandomExclusions;

            const auto parsed = excl::parse (" cutoffA, ,wave1 ,cutoffA");

            check (parsed.size() == 2 && parsed.count ("cutoffA") == 1 && parsed.count ("wave1") == 1,
                   "exclusions: metin ayristirilir (bos/tekrar temizlenir)");
            check (excl::encode (parsed) == "cutoffA,wave1",
                   "exclusions: kodlama sirali ve kararli");
            check (excl::parse (excl::encode (parsed)) == parsed,
                   "exclusions: kodla/ayristir turu ayni kume");
            check (excl::parse (", ,").empty(), "exclusions: bos metin bos kume");

            // Tohumlu üretecin ilk iki parametresi sabitlenir: yalnızca onlar
            // düşmeli, patch'in geri kalanı aynı kalmalı.
            auto cursor = first.cbegin();
            const auto fixedA = cursor->first;
            const auto fixedB = (++cursor)->first;

            auto patch = first;
            excl::removeExcluded (patch, { fixedA, "olmayanParametre", fixedB });

            check (patch.count (fixedA) == 0 && patch.count (fixedB) == 0,
                   "exclusions: cikarilan parametreler patch'ten silinir");
            check (patch.size() == first.size() - 2,
                   "exclusions: diger parametreler korunur");

            auto unchanged = first;
            excl::removeExcluded (unchanged, {});
            check (unchanged == first, "exclusions: bos liste patch'i degistirmez");
        }

        //----------------------------------------------------------------------
        // Asil soru: uretilen patch DUYULUYOR MU? Yapi testleri (id, aralik,
        // tohum) randomizer'in kullanisli oldugunu kanitlamaz; bir fikir
        // ureteci sessiz ya da cigirtkan patch'ler veriyorsa ise yaramaz.
        //----------------------------------------------------------------------
        struct RenderStats { float levelDb; float peak; bool finite; };

        // C-E-G akoru, 3 saniye: yavas attack'li patch'ler de yetissin.
        // Seviye, 0.3 saniyelik pencerelerin en yuksegi (sustain bolumu).
        const auto renderLevel = [&type] (const std::map<juce::String, float>& values)
        {
            phly::core::SynthEngine engine;
            engine.prepare (testSampleRate, blockSize);

            for (const auto& [id, value] : values)
            {
                const auto index = type.indexOf (id);

                if (index >= 0)
                    engine.setParam (index, value);
            }

            juce::AudioBuffer<float> buffer (2, blockSize);
            juce::MidiBuffer midi;

            for (const int note : { 60, 64, 67 })
                midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.85f), 0);

            const int windowSamples = (int) (0.3 * testSampleRate);
            double windowSum = 0.0;
            int windowCount = 0;
            double bestMeanSquare = 0.0;
            float peak = 0.0f;
            bool finite = true;

            for (int block = 0; block < (int) (3.0 * testSampleRate / blockSize); ++block)
            {
                engine.render (buffer, midi, blockSize);
                midi.clear();

                peak = juce::jmax (peak, buffer.getMagnitude (0, blockSize));
                finite = finite && std::isfinite (peak);

                for (int i = 0; i < blockSize; ++i)
                {
                    const auto sample = 0.5f * (buffer.getSample (0, i) + buffer.getSample (1, i));
                    windowSum += (double) sample * sample;

                    if (++windowCount >= windowSamples)
                    {
                        bestMeanSquare = juce::jmax (bestMeanSquare, windowSum / windowCount);
                        windowSum = 0.0;
                        windowCount = 0;
                    }
                }
            }

            return RenderStats {
                (float) juce::Decibels::gainToDecibels (std::sqrt (bestMeanSquare), -100.0),
                peak, finite };
        };

        {
            constexpr int numPatches = 40;

            int silent = 0, tooLoud = 0, limiterHit = 0, notFinite = 0;
            float quietest = 100.0f, loudest = -100.0f;

            for (int patch = 0; patch < numPatches; ++patch)
            {
                juce::Random seed (1000 + patch);
                const auto values = SynthRandomizer::generate (type, {},
                                                               SynthRandomizer::Mode::randomize,
                                                               1.0f, seed);

                const auto stats = renderLevel (values);
                const auto level = stats.levelDb;

                if (! stats.finite) ++notFinite;

                if (level < -45.0f)
                {
                    ++silent;

                    // Gerileme olursa sebebi gorunur olsun: sessiz patch'in
                    // kritik parametreleri yazdirilir.
                    const auto value = [&values] (const char* id)
                    {
                        const auto found = values.find (id);
                        return found != values.end() ? found->second : -1.0f;
                    };

                    std::printf ("    sessiz #%d: mode %.0f cut %.0f bMode %.0f bCut %.0f bOn %.0f "
                                 "rout %.0f drive %.0f env %.2f atk %.0f sus %.0f uni %.0f vmode %.0f\n",
                                 patch, value ("filterMode"), value ("cutoff"),
                                 value ("filterBMode"), value ("filterBCutoff"), value ("filterBOn"),
                                 value ("filterRouting"), value ("filterDrive"),
                                 value ("filterEnvAmount"), value ("ampAttack"),
                                 value ("ampSustain"), value ("unisonCount"), value ("voiceMode"));

                }
                if (level > -6.0f)  ++tooLoud;
                if (stats.peak > 0.98f)   ++limiterHit;

                quietest = juce::jmin (quietest, level);
                loudest  = juce::jmax (loudest, level);
            }

            std::printf ("  (40 patch: en sessiz %.1f dB, en gur %.1f dB, sessiz %d, "
                         "gur %d, limiter %d)\n", quietest, loudest, silent, tooLoud, limiterHit);

            check (notFinite == 0, "randomizer: uretilen patch'lerin hepsi sonlu");

            // Birkac sessiz patch kabul edilebilir (uzun attack, kapali filtre
            // bilincli bir sonuc olabilir); cogunlugun duyulmasi sart.
            // Tek bir sessiz patch bile kabul edilmez: RANDOM'a basip hic ses
            // gelmemesi, ozelligin kendisini ise yaramaz yapar.
            check (silent == 0,
                   "randomizer: her patch duyulur (sessiz "
                       + juce::String (silent) + "/" + juce::String (numPatches) + ")");

            check (tooLoud == 0,
                   "randomizer: hicbir patch asiri gur degil (gur "
                       + juce::String (tooLoud) + ")");

            check (limiterHit <= numPatches / 10,
                   "randomizer: patch'ler limiter'e yaslanmiyor ("
                       + juce::String (limiterHit) + "/" + juce::String (numPatches) + ")");
        }

        //----------------------------------------------------------------------
        // VARY da bir ses uretmeli: kullanicinin elindeki patch'in etrafinda
        // sapma yapar. Sapma iki tabandan olculur: rastgele bir patch ve
        // varsayilan (Init) patch. Init'ten sapma, "bos bir patch'ten yola
        // cikip ses kaybetme" durumunu yakalar.
        //----------------------------------------------------------------------
        {
            const float amounts[] { 0.2f, 0.5f, 1.0f };
            constexpr int seedsPerAmount = 8;
            const std::map<juce::String, float> empty {};

            int silent = 0, tooLoud = 0;
            float quietest = 100.0f, loudest = -100.0f;
            int total = 0;

            const std::map<juce::String, float>* bases[] { &first, nullptr };

            for (const auto* base : bases)
            {
                const auto& current = base != nullptr ? *base : empty;

                for (const auto amount : amounts)
                    for (int i = 0; i < seedsPerAmount; ++i)
                    {
                        juce::Random seed (7000 + i);
                        const auto values = SynthRandomizer::generate (
                            type, current, SynthRandomizer::Mode::vary, amount, seed);

                        const auto level = renderLevel (values).levelDb;
                        ++total;

                        if (level < -45.0f) ++silent;
                        if (level > -6.0f)  ++tooLoud;

                        quietest = juce::jmin (quietest, level);
                        loudest  = juce::jmax (loudest, level);
                    }
            }

            std::printf ("  (%d varyasyon: en sessiz %.1f dB, en gur %.1f dB, sessiz %d, gur %d)\n",
                         total, quietest, loudest, silent, tooLoud);

            check (silent == 0,
                   "randomizer: vary patch'leri de duyulur (sessiz "
                       + juce::String (silent) + "/" + juce::String (total) + ")");

            check (tooLoud == 0,
                   "randomizer: vary patch'leri asiri gur degil (gur "
                       + juce::String (tooLoud) + ")");
        }

        check (varied.find ("output") == varied.end() && varied.find ("arpOn") == varied.end(),
               "randomizer: vary output ve arp durumuna dokunmaz");
    }

    //--- 19) Cikis DC ofseti yok ---------------------------------------------
    {
        auto renderMean = [] (float pitchWidth)
        {
            SynthEngine engine;
            engine.prepare (testSampleRate, blockSize);
            setSinePatch (engine);
            engine.setParam (SynthEngine::osc1Wave, 3.0f); // pulse
            engine.setParam (SynthEngine::osc1Width, pitchWidth);
            engine.setParam (SynthEngine::ampAttack, 1.0f);
            engine.setParam (SynthEngine::ampSustain, 100.0f);

            juce::MidiBuffer events;
            juce::AudioBuffer<float> buffer (2, blockSize);
            juce::ScopedNoDenormals noDenormals;

            events.addEvent (juce::MidiMessage::noteOn (1, 57, 0.8f), 0);

            double sum = 0.0;
            int count = 0;

            for (int block = 0; block < 40; ++block)
            {
                engine.render (buffer, events, blockSize);
                events.clear();

                // Ilk 10 blogu (zarf acilisi) atla.
                if (block < 10)
                    continue;

                for (int i = 0; i < blockSize; ++i)
                {
                    sum += buffer.getReadPointer (0)[i];
                    ++count;
                }
            }

            return count > 0 ? static_cast<float> (sum / count) : 0.0f;
        };

        const auto narrowMean = renderMean (5.0f);
        check (std::abs (narrowMean) < 0.02f,
               "Dar pulse DC ofset uretmez (ortalama: "
                   + juce::String (narrowMean, 4) + ")");
    }

    //--- 20) Polifoni calintisi tik uretmez ----------------------------------
    {
        SynthEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);
        engine.setParam (SynthEngine::voiceMode, 0.0f);

        juce::MidiBuffer events;
        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::ScopedNoDenormals noDenormals;

        std::vector<float> samples;

        auto renderBlocks = [&] (int blocks)
        {
            for (int block = 0; block < blocks; ++block)
            {
                engine.render (buffer, events, blockSize);
                events.clear();

                for (int i = 0; i < blockSize; ++i)
                    samples.push_back (buffer.getReadPointer (0)[i]);
            }
        };

        // 8 ses dolu; 9. nota ses calintisina yol acar.
        for (int note = 48; note < 56; ++note)
            events.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), 0);

        renderBlocks (24);

        events.addEvent (juce::MidiMessage::noteOn (1, 56, 0.8f), 0);
        renderBlocks (24);

        check (maxStep (samples) < 0.06f,
               "Polifoni calintisi tik uretmez (adim: "
                   + juce::String (maxStep (samples), 4) + ")");
    }

    //--- 21) Stereo yayilim ---------------------------------------------------
    {
        struct Stereo
        {
            std::vector<float> left, right;
        };

        auto renderStereo = [] (float spreadPercent)
        {
            SynthEngine engine;
            engine.prepare (testSampleRate, blockSize);
            setSinePatch (engine);
            engine.setParam (SynthEngine::unisonCount, 3.0f); // 4 katman
            engine.setParam (SynthEngine::stereoSpread, spreadPercent);

            juce::MidiBuffer events;
            juce::AudioBuffer<float> buffer (2, blockSize);
            juce::ScopedNoDenormals noDenormals;

            events.addEvent (juce::MidiMessage::noteOn (1, 57, 0.8f), 0);

            Stereo result;

            for (int block = 0; block < 30; ++block)
            {
                engine.render (buffer, events, blockSize);
                events.clear();

                for (int i = 0; i < blockSize; ++i)
                {
                    result.left.push_back (buffer.getReadPointer (0)[i]);
                    result.right.push_back (buffer.getReadPointer (1)[i]);
                }
            }

            return result;
        };

        const auto centred = renderStereo (0.0f);

        float maxChannelDifference = 0.0f;
        for (size_t i = 0; i < centred.left.size(); ++i)
            maxChannelDifference = juce::jmax (maxChannelDifference,
                                               std::abs (centred.left[i] - centred.right[i]));

        check (maxChannelDifference < 1.0e-6f,
               "Stereo yayilim 0 iken sol/sag birebir ayni (fark: "
                   + juce::String (maxChannelDifference, 7) + ")");

        const auto wide = renderStereo (100.0f);

        std::vector<float> difference;
        difference.reserve (wide.left.size());
        for (size_t i = 0; i < wide.left.size(); ++i)
            difference.push_back (wide.left[i] - wide.right[i]);

        const auto differenceRms = rmsOf (difference);
        const auto leftRms = rmsOf (wide.left);
        const auto rightRms = rmsOf (wide.right);
        const auto balanceDb = 20.0f * std::log10 (juce::jmax (1.0e-6f, leftRms)
                                                   / juce::jmax (1.0e-6f, rightRms));

        check (differenceRms > 0.01f,
               "Stereo yayilim 100 iken kanallar ayrilir (fark RMS: "
                   + juce::String (differenceRms, 4) + ")");

        check (std::abs (balanceDb) < 3.0f,
               "Stereo yayilim kanallari dengeli tutar (denge: "
                   + juce::String (balanceDb, 2) + " dB)");
    }

    //==========================================================================
    std::printf ("\n%d kontrol, %d basarisiz\n", checkCount, failCount);
    std::printf (failCount == 0 ? "SONUC: GECTI\n" : "SONUC: BASARISIZ\n");

    return failCount == 0 ? 0 : 1;
}
