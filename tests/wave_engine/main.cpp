// ==============================================================================
// wave_engine — PhlyWave ses motorunun (WaveEngine) başsız doğrulaması
//
// Motoru plugin paketlemesi olmadan örnekler: MIDI notaları üretir, çıkışı
// ölçer. Kanıtlananlar:
//   1) Parametre tanımları ve enum sırası tutarlı; değerler aralığa kırpılır.
//   2) MIDI yokken sessizlik; nota ile ses; nota kapalıyken tam sönüm.
//   3) Akort doğru (A4 = 440 Hz, sıfır geçişi sayımıyla).
//   4) Sekiz wavetable karesinin hepsi sonlu ve duyulur.
//   5) Filtre çalışır (LP parlaklığı azaltır, HP artırır).
//   6) 8 ses polifoni + nota çalma (stealing) sınırı.
//   7) Unison + stereo yayılım gerçekten stereo fark üretir.
//   8) Çıkış soft limiti |x| <= 1 garantisi.
//   9) Osiloskop tap'i veri taşır.
//
// Çalıştırma: build\tests\wave_engine\WaveEngineTest_artefacts\Release\
//             WaveEngineTest.exe        (çıkış kodu 0 = tüm testler geçti)
// ==============================================================================

#include <cmath>
#include <cstdio>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

#include "WaveEngine.h"
#include "WaveTable.h"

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
/** Ölçümler için nötr, tek osilatörlü ayar (sine karesi). */
void setSinePatch (phly::core::WaveEngine& engine)
{
    using namespace phly::core;

    engine.setParam (WaveEngine::osc1Position, 0.0f);   // Sine
    engine.setParam (WaveEngine::osc1Octave, 0.0f);
    engine.setParam (WaveEngine::osc1Fine, 0.0f);
    engine.setParam (WaveEngine::osc1Level, 100.0f);
    engine.setParam (WaveEngine::osc2Level, 0.0f);
    engine.setParam (WaveEngine::subLevel, 0.0f);
    engine.setParam (WaveEngine::noiseLevel, 0.0f);
    engine.setParam (WaveEngine::cutoff, 20000.0f);
    engine.setParam (WaveEngine::resonance, 0.0f);
    engine.setParam (WaveEngine::filterEnvAmount, 0.0f);
    engine.setParam (WaveEngine::filterDrive, 0.0f);
    engine.setParam (WaveEngine::filterKeyTrack, 0.0f);
    engine.setParam (WaveEngine::filterVelocity, 0.0f);
    engine.setParam (WaveEngine::ampAttack, 1.0f);
    engine.setParam (WaveEngine::ampDecay, 5000.0f);
    engine.setParam (WaveEngine::ampSustain, 100.0f);
    engine.setParam (WaveEngine::ampRelease, 50.0f);
    engine.setParam (WaveEngine::unisonCount, 1.0f);
    engine.setParam (WaveEngine::unisonDetune, 0.0f);
    engine.setParam (WaveEngine::stereoSpread, 0.0f);
    engine.setParam (WaveEngine::output, 0.0f);
}

/** Tek notayı `seconds` boyunca çalar; kanal 0 örneklerini döndürür. */
std::vector<float> renderNote (phly::core::WaveEngine& engine, double seconds,
                               int note = 69, float velocity = 0.8f)
{
    const int totalSamples = juce::roundToInt (seconds * testSampleRate);
    std::vector<float> collected;
    collected.reserve (static_cast<size_t> (totalSamples));

    juce::AudioBuffer<float> buffer (2, blockSize);

    juce::MidiBuffer events;
    events.addEvent (juce::MidiMessage::noteOn (1, note, velocity), 0);

    int rendered = 0;

    while (rendered < totalSamples)
    {
        const int numSamples = juce::jmin (blockSize, totalSamples - rendered);

        engine.render (buffer, events, numSamples);
        events.clear(); // olaylar yalnızca ilk blokta işlenir

        const auto* data = buffer.getReadPointer (0);

        for (int i = 0; i < numSamples; ++i)
            collected.push_back (data[i]);

        rendered += numSamples;
    }

    return collected;
}

/** Sessiz blokları çalar (var olan notaların kuyruğunu işler). */
void renderSilence (phly::core::WaveEngine& engine, double seconds)
{
    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer events;

    const int totalSamples = juce::roundToInt (seconds * testSampleRate);
    int rendered = 0;

    while (rendered < totalSamples)
    {
        const int numSamples = juce::jmin (blockSize, totalSamples - rendered);
        engine.render (buffer, events, numSamples);
        rendered += numSamples;
    }
}

float rms (const std::vector<float>& samples, size_t from = 0)
{
    if (samples.size() <= from)
        return 0.0f;

    double sum = 0.0;

    for (size_t i = from; i < samples.size(); ++i)
        sum += (double) samples[i] * (double) samples[i];

    return (float) std::sqrt (sum / (double) (samples.size() - from));
}

/** Örnek-örnek ortalama mutlak fark: yüksek frekans içeriğinin kaba ölçüsü. */
float meanAbsDifference (const std::vector<float>& samples, size_t from)
{
    if (samples.size() <= from + 1)
        return 0.0f;

    double sum = 0.0;

    for (size_t i = from + 1; i < samples.size(); ++i)
        sum += std::abs ((double) samples[i] - (double) samples[i - 1]);

    return (float) (sum / (double) (samples.size() - from - 1));
}

bool allFinite (const std::vector<float>& samples)
{
    for (const auto sample : samples)
        if (! std::isfinite (sample))
            return false;

    return true;
}

/** Yükselen sıfır geçişlerinden frekans (Hz). */
float estimateFrequency (const std::vector<float>& samples, size_t from)
{
    if (samples.size() <= from + 1)
        return 0.0f;

    int crossings = 0;

    for (size_t i = from + 1; i < samples.size(); ++i)
        if (samples[i - 1] <= 0.0f && samples[i] > 0.0f)
            ++crossings;

    const auto duration = (double) (samples.size() - from) / testSampleRate;
    return (float) ((double) crossings / duration);
}
} // namespace

//==============================================================================
int main()
{
    using namespace phly::core;

    juce::ScopedNoDenormals noDenormals;

    std::printf ("=== WaveEngineTest (PhlyWave motoru) ===\n");

    //--- 1) Parametre sözleşmesi ------------------------------------------
    {
        const auto& type = WaveEngine::getParamType();

        check ((int) type.params.size() == WaveEngine::numParams,
               "parametre sayisi numParams ile ayni");
        check (type.params[WaveEngine::osc1Position].id == "osc1Position",
               "enum sirasi tanim sirasiyla basliyor");
        check (type.params[WaveEngine::output].id == "output",
               "son parametre output");

        bool unique = true;

        for (size_t i = 0; i < type.params.size(); ++i)
            for (size_t j = i + 1; j < type.params.size(); ++j)
                if (type.params[i].id == type.params[j].id)
                    unique = false;

        check (unique, "parametre kimlikleri tekil");

        bool defaultsInRange = true;

        for (const auto& descriptor : type.params)
            if (descriptor.defaultValue < descriptor.range.start
                || descriptor.defaultValue > descriptor.range.end)
                defaultsInRange = false;

        check (defaultsInRange, "varsayilanlar aralik icinde");

        WaveEngine engine;
        engine.prepare (testSampleRate, blockSize);

        engine.setParam (WaveEngine::cutoff, 1.0e6f);
        const auto clampedCutoff = engine.getParam (WaveEngine::cutoff);
        check (clampedCutoff >= 19999.0f && clampedCutoff <= 20000.0f,
               "parametre araliga kirpiliyor (cutoff)");

        engine.setParam (WaveEngine::numParams, 1.0f);
        check (engine.getParam (WaveEngine::numParams) == 0.0f,
               "gecersiz indeks yazmasi yok sayiliyor");
    }

    //--- 2) Sessizlik + nota + sönüm --------------------------------------
    {
        WaveEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);

        juce::AudioBuffer<float> buffer (2, blockSize);
        buffer.clear();
        juce::MidiBuffer empty;
        engine.render (buffer, empty, blockSize);

        float peak = 0.0f;

        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            peak = juce::jmax (peak, buffer.getMagnitude (ch, 0, blockSize));

        check (peak == 0.0f, "MIDI yokken cikis sessiz");

        const auto samples = renderNote (engine, 0.5);
        check (allFinite (samples), "nota cikisi sonlu (NaN/sonsuz yok)");
        check (rms (samples) > 0.01f, "nota duyulur seviyede");

        // Nota kapalı + release: kuyruk tamamen söner.
        juce::AudioBuffer<float> tailBuffer (2, blockSize);
        juce::MidiBuffer noteOff;
        noteOff.addEvent (juce::MidiMessage::noteOff (1, 69), 0);
        engine.render (tailBuffer, noteOff, blockSize);

        renderSilence (engine, 1.0);

        engine.render (tailBuffer, empty, blockSize);
        check (tailBuffer.getMagnitude (0, blockSize) < 1.0e-4f,
               "nota kapaliyken kuyruk sonuyor");
        check (engine.getActiveVoiceCount() == 0, "aktif ses kalmadi");
    }

    //--- 3) Akort ----------------------------------------------------------
    {
        WaveEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);

        const auto samples = renderNote (engine, 0.6, 69); // A4
        const auto frequency = estimateFrequency (samples, static_cast<size_t> (0.2 * testSampleRate));

        check (std::abs (frequency - 440.0f) < 8.0f,
               "A4 akordu 440 Hz (" + juce::String (frequency, 1) + " Hz)");
    }

    //--- 4) Sekiz wavetable karesi ---------------------------------------
    {
        WaveEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);

        bool allAudible = true;
        bool allFiniteFrames = true;
        juce::StringArray quietFrames;

        for (int frame = 0; frame < phly::wave_dsp::WavetableBank::numFrames; ++frame)
        {
            const auto position = (float) frame * 100.0f
                                  / (float) (phly::wave_dsp::WavetableBank::numFrames - 1);

            engine.setParam (WaveEngine::osc1Position, position);

            const auto samples = renderNote (engine, 0.25);

            if (! allFinite (samples))
                allFiniteFrames = false;

            if (rms (samples) < 0.002f)
            {
                allAudible = false;
                quietFrames.add (phly::wave_dsp::WavetableBank::getFrameNames()[frame]);
            }
        }

        check (allFiniteFrames, "sekiz karenin hepsi sonlu");
        check (allAudible, "sekiz karenin hepsi duyulur"
                               + (quietFrames.isEmpty() ? juce::String()
                                                        : " (sessiz: " + quietFrames.joinIntoString (", ") + ")"));
    }

    //--- 5) Filtre ---------------------------------------------------------
    {
        WaveEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);

        engine.setParam (WaveEngine::osc1Position, 100.0f * 2.0f / 7.0f); // Saw
        engine.setParam (WaveEngine::cutoff, 400.0f);
        engine.setParam (WaveEngine::filterMode, 0.0f); // LP24
        const auto lowPass = renderNote (engine, 0.4);

        engine.setParam (WaveEngine::filterMode, 1.0f); // HP24
        const auto highPass = renderNote (engine, 0.4);

        const auto lowPassBrightness = meanAbsDifference (lowPass, static_cast<size_t> (0.2 * testSampleRate));
        const auto highPassBrightness = meanAbsDifference (highPass, static_cast<size_t> (0.2 * testSampleRate));

        check (highPassBrightness > lowPassBrightness * 1.3f,
               "LP tizi azaltiyor, HP artiriyor");
        check (rms (lowPass) > 0.002f && rms (highPass) > 0.002f,
               "filtre cikislari duyulur");
    }

    //--- 6) Polifoni + stealing -------------------------------------------
    {
        WaveEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);

        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::MidiBuffer chord;

        for (int note = 60; note < 60 + WaveEngine::numVoices; ++note)
            chord.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), 0);

        engine.render (buffer, chord, blockSize);
        check (engine.getActiveVoiceCount() == WaveEngine::numVoices,
               "sekiz nota sekiz ses acıyor");

        juce::MidiBuffer ninth;
        ninth.addEvent (juce::MidiMessage::noteOn (1, 71, 0.8f), 0);
        engine.render (buffer, ninth, blockSize);

        check (engine.getActiveVoiceCount() == WaveEngine::numVoices,
               "dokuzuncu nota ses calmayi sinirli tutuyor");
        check (std::isfinite (buffer.getMagnitude (0, blockSize)),
               "stealing sonrasi cikis sonlu");
    }

    //--- 7) Unison + stereo yayılım ---------------------------------------
    {
        WaveEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);

        engine.setParam (WaveEngine::unisonCount, 4.0f);
        engine.setParam (WaveEngine::unisonDetune, 20.0f);
        engine.setParam (WaveEngine::stereoSpread, 100.0f);

        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::MidiBuffer note;
        note.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
        engine.render (buffer, note, blockSize);

        juce::MidiBuffer silence;
        engine.render (buffer, silence, blockSize);

        float maxDifference = 0.0f;

        for (int i = 0; i < blockSize; ++i)
            maxDifference = juce::jmax (maxDifference,
                                        std::abs (buffer.getSample (0, i) - buffer.getSample (1, i)));

        check (maxDifference > 0.001f, "unison + spread stereo fark uretiyor");
    }

    //--- 8) Soft limit -----------------------------------------------------
    {
        WaveEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);

        engine.setParam (WaveEngine::osc1Level, 100.0f);
        engine.setParam (WaveEngine::osc2Level, 100.0f);
        engine.setParam (WaveEngine::subLevel, 100.0f);
        engine.setParam (WaveEngine::noiseLevel, 100.0f);
        engine.setParam (WaveEngine::filterDrive, 100.0f);
        engine.setParam (WaveEngine::unisonCount, 4.0f);
        engine.setParam (WaveEngine::stereoSpread, 100.0f);
        engine.setParam (WaveEngine::output, 12.0f);

        const auto samples = renderNote (engine, 0.4);
        float peak = 0.0f;

        for (const auto sample : samples)
            peak = juce::jmax (peak, std::abs (sample));

        check (allFinite (samples), "asiri yukte cikis sonlu");
        check (peak <= 1.0001f, "cikis soft limiti |x| <= 1");
    }

    //--- 9) Osiloskop tap'i -------------------------------------------------
    {
        WaveEngine engine;
        engine.prepare (testSampleRate, blockSize);
        setSinePatch (engine);

        const auto samples = renderNote (engine, 0.1);
        juce::ignoreUnused (samples);

        std::vector<float> tapSamples (512, 0.0f);
        const auto pulled = engine.getScopeTap().pull (tapSamples.data(), (int) tapSamples.size());

        check (pulled > 0, "osiloskop tap'i veri tasiyor");
    }

    //--- Özet ---------------------------------------------------------------
    std::printf ("\n%d kontrol, %d basarisiz\n", checkCount, failCount);
    std::printf (failCount == 0 ? "SONUC: GECTI\n" : "SONUC: BASARISIZ\n");

    return failCount == 0 ? 0 : 1;
}
