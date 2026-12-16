// ==============================================================================
// synth_presets — PhlySynth fabrika presetlerinin başsız doğrulaması
//
// Kanıtlananlar:
//   1) Fabrika listesi yeterince zengin ve ilk preset "Init".
//   2) Adlar benzersiz; her preset adıyla yükleniyor.
//   3) Yükleme sonrası "değişti" işareti yok (durum birebir geri yükleniyor).
//   4) Her preset bir nota ile sonlu ve duyulabilir çıkış üretiyor.
//   5) Çıkış soft limiti tüm presetlerde |x| <= 1.
//   6) FX zinciri (v0.3): modul ekleme/siralama/silme, bypass, parametre
//      yazimi, durum kaydi ve "modulasyon yok" sentineli.
//   7) FX otomasyonu (v0.7): 6x8 sabit host parametresi, ad/birim takibi,
//      host degerinin sese yansimasi ve durum kaydi.
//
// Çalıştırma: build\tests\synth_presets\SynthPresetTest_artefacts\Release\
//             SynthPresetTest.exe        (çıkış kodu 0 = tüm testler geçti)
// ==============================================================================

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"

namespace
{
constexpr double testSampleRate = 48000.0;
constexpr int    blockSize      = 512;
constexpr double renderSeconds  = 4.0;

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
/** Akor RMS'i (dBFS): C-E-G, hiz 0.8; tutulan bolum olculur.

    Preset gezerken seviyenin zipladigi bir enstrumanda kullanici her
    presette gain araniyor demektir. Fabrika presetleri ayni bantta olmali. */
float chordLevelDb (PhlySynthProcessor& processor)
{
    processor.prepareToPlay (testSampleRate, blockSize);

    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;

    for (const int note : { 60, 64, 67 })
        midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), 0);

    // Olcum: 300 ms'lik pencerelerin EN GURU. Sabit bir pencere kullanmak
    // perkusif presetleri (kisa decay) sessiz gosteriyordu; kisa pencere
    // maksimumu hem pad'ler hem pluck'lar icin algiya yakin.
    const int windowSamples = (int) (0.3 * testSampleRate);
    const int totalBlocks = (int) (2.0 * testSampleRate / blockSize);

    double windowSum = 0.0;
    int windowCount = 0;
    double bestMeanSquare = 0.0;

    for (int block = 0; block < totalBlocks; ++block)
    {
        processor.processBlock (buffer, midi);
        midi.clear();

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

    if (windowCount > 0)
        bestMeanSquare = juce::jmax (bestMeanSquare, windowSum / windowCount);

    return (float) juce::Decibels::gainToDecibels (std::sqrt (bestMeanSquare), -100.0);
}

/** Akorun tepe degeri: 1.0'a dayanan preset soft limiter'i surekli calistirir. */
float chordPeak (PhlySynthProcessor& processor)
{
    processor.prepareToPlay (testSampleRate, blockSize);

    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;

    for (const int note : { 60, 64, 67 })
        midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), 0);

    float peak = 0.0f;

    for (int block = 0; block < (int) (2.0 * testSampleRate / blockSize); ++block)
    {
        processor.processBlock (buffer, midi);
        midi.clear();
        peak = juce::jmax (peak, buffer.getMagnitude (0, blockSize));
    }

    return peak;
}

//==============================================================================
struct RenderResult
{
    float peak = 0.0f;
    bool finite = true;
    bool withinLimit = true;
};

/** Tek nota basıp 4 saniye çalar; tepe değeri ve sonluluğu ölçer. */
RenderResult renderSingleNote (PhlySynthProcessor& processor)
{
    processor.prepareToPlay (testSampleRate, blockSize);

    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.85f), 0);

    RenderResult result;
    const auto totalBlocks = (int) std::ceil (renderSeconds * testSampleRate / blockSize);

    for (int block = 0; block < totalBlocks; ++block)
    {
        buffer.clear();
        processor.processBlock (buffer, midi);
        midi.clear(); // nota yalnızca ilk blokta başlar, sonra sürer

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            const auto* samples = buffer.getReadPointer (channel);

            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                const auto sample = samples[i];

                if (! std::isfinite (sample))
                    result.finite = false;
                else if (std::abs (sample) > result.peak)
                    result.peak = std::abs (sample);

                if (std::abs (sample) > 1.0001f)
                    result.withinLimit = false;
            }
        }
    }

    return result;
}
} // namespace

//==============================================================================
int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    std::printf ("PhlySynth fabrika preset testi\n\n");

    std::vector<phly::core::PresetManager::Entry> factoryEntries;

    {
        PhlySynthProcessor processor;

        for (const auto& entry : processor.getPresetManager().getEntries())
            if (entry.isFactory)
                factoryEntries.push_back (entry);
    }

    check (factoryEntries.size() >= 50,
           "preset: en az 50 fabrika preseti (" + juce::String ((int) factoryEntries.size()) + ")");

    check (! factoryEntries.empty() && factoryEntries.front().name == "Init",
           "preset: ilk fabrika preseti Init");

    std::set<juce::String> names;
    bool unique = true;

    for (const auto& entry : factoryEntries)
        unique = unique && names.insert (entry.name).second;

    check (unique, "preset: adlar benzersiz");

    for (const auto& entry : factoryEntries)
    {
        PhlySynthProcessor processor;
        auto& presets = processor.getPresetManager();

        const bool loaded = presets.load (entry);

        check (loaded && presets.getCurrentName() == entry.name,
               "preset: \"" + entry.name + "\" yuklendi");

        if (! loaded)
            continue;

        check (! presets.isModified(), "preset: \"" + entry.name + "\" degisiklik yok");

        const auto render = renderSingleNote (processor);

        check (render.finite, "preset: \"" + entry.name + "\" sonlu cikis");

        check (render.peak > 0.001f,
               "preset: \"" + entry.name + "\" duyulabilir (tepe "
                   + juce::String (render.peak, 3) + ")");

        check (render.withinLimit, "preset: \"" + entry.name + "\" soft limit");
    }

    //==========================================================================
    // Random kapsami: FX knob'lari (zincirin yapisi korunur).
    //==========================================================================
    std::printf ("\nFX rastgeleleme\n");
    {
        PhlySynthProcessor processor;
        processor.prepareToPlay (testSampleRate, blockSize);

        processor.addFxModule ("drive");
        processor.addFxModule ("delay");
        processor.addFxModule ("reverb");

        const auto slotsBefore = processor.getNumFxSlots();
        const auto typeBefore0 = processor.getSlotTypeId (0, 0);
        const auto typeBefore2 = processor.getSlotTypeId (0, 2);
        const auto uidBefore = processor.getFxSlotUid (1);
        const auto driveBefore = processor.getSlotParamValue (0, 0, 0);

        juce::Random random (4242);
        processor.randomizeFxParams (random);

        check (processor.getNumFxSlots() == slotsBefore,
               "fx random: zincirdeki modul sayisi degismez");
        check (processor.getSlotTypeId (0, 0) == typeBefore0
                   && processor.getSlotTypeId (0, 2) == typeBefore2,
               "fx random: modul turleri ve sirasi korunur");
        check (processor.getFxSlotUid (1) == uidBefore,
               "fx random: slot kimlikleri korunur");

        const auto driveAfter = processor.getSlotParamValue (0, 0, 0);
        check (std::abs (driveAfter - driveBefore) > 0.001f,
               "fx random: parametreler gercekten degisti");

        // Ses hala saglikli mi? (Rastgele FX patch'i patlatmamali.)
        const auto level = chordLevelDb (processor);
        const auto peak = chordPeak (processor);

        check (level > -45.0f, "fx random: cikis duyulur (" + juce::String (level, 1) + " dB)");
        check (peak < 1.001f && std::isfinite (peak),
               "fx random: cikis sonlu ve sinir icinde (tepe " + juce::String (peak, 2) + ")");
    }

    //==========================================================================
    // Preset kategorileri: 200 presetlik duz liste gezilemez.
    //==========================================================================
    std::printf ("\nPreset kategorileri\n");
    {
        PhlySynthProcessor processor;
        const auto entries = processor.getPresetManager().getEntries();

        const juce::StringArray allowed { "Analog Core", "Classics", "Bass", "Lead",
                                          "Pad", "Keys", "Pluck", "Brass", "FX", "Sequence",
                                          "Surprise Me" };

        std::map<juce::String, int> counts;
        int uncategorised = 0;
        bool unknownCategory = false;

        for (const auto& entry : entries)
        {
            if (! entry.isFactory)
                continue;

            if (entry.category.isEmpty())
            {
                ++uncategorised;
                continue;
            }

            unknownCategory = unknownCategory || ! allowed.contains (entry.category);
            ++counts[entry.category];
        }

        for (const auto& [category, count] : counts)
            std::printf ("  %-14s %d preset\n", category.toRawUTF8(), count);

        check (! unknownCategory, "kategoriler bilinen listeden");

        // Yalnizca "Init" kategorisiz kalmali (menunun tepesinde durur).
        check (uncategorised <= 1,
               "fabrika presetlerinin hepsi kategorili (kategorisiz: "
                   + juce::String (uncategorised) + ")");

        check ((int) counts.size() >= 8,
               "en az 8 kategori var (" + juce::String ((int) counts.size()) + ")");
    }

    //==========================================================================
    // Step sequencer presetleri (v0.7): SEQ acik ve desen uzunlugu tanimli.
    //==========================================================================
    std::printf ("\nStep sequencer presetleri\n");
    {
        PhlySynthProcessor processor;
        auto& presets = processor.getPresetManager();

        const juce::StringArray seqPresets { "Pulse Steps", "Octave Runner",
                                             "Seq Bass", "Glass Steps" };

        for (const auto& name : seqPresets)
        {
            presets.loadByName (name);

            const auto* seqOn = processor.getParameters().getRawParameterValue ("seqOn");
            const auto* length = processor.getParameters().getRawParameterValue ("seqLength");

            check (seqOn != nullptr && seqOn->load() > 0.5f,
                   "seq preset: \"" + name + "\" SEQ acik");
            check (length != nullptr && juce::roundToInt (length->load()) >= 4,
                   "seq preset: \"" + name + "\" desen uzunlugu");
        }
    }

    //==========================================================================
    // Seviye tutarliligi: fabrika presetleri ayni bantta olmali.
    //==========================================================================
    std::printf ("\nPreset seviyeleri (akor RMS)\n");
    {
        PhlySynthProcessor processor;
        auto& presets = processor.getPresetManager();

        std::vector<float> levels;
        float quietest = 100.0f, loudest = -100.0f;
        juce::String quietestName, loudestName;
        float highestPeak = 0.0f;
        juce::String highestPeakName;

        for (const auto& entry : presets.getEntries())
        {
            if (! presets.loadByName (entry.name))
                continue;

            const auto level = chordLevelDb (processor);
            const auto peak = chordPeak (processor);
            levels.push_back (level);

            if (peak > highestPeak) { highestPeak = peak; highestPeakName = entry.name; }

            std::printf ("  %-22s %6.1f dB  (tepe %.2f)\n", entry.name.toRawUTF8(), level, peak);

            if (level < quietest) { quietest = level; quietestName = entry.name; }
            if (level > loudest)  { loudest = level;  loudestName = entry.name; }
        }

        std::sort (levels.begin(), levels.end());
        const auto median = levels.empty() ? -100.0f : levels[levels.size() / 2];

        std::printf ("  --- ortanca %.1f dB | en sessiz %s %.1f | en gur %s %.1f\n",
                     median, quietestName.toRawUTF8(), quietest,
                     loudestName.toRawUTF8(), loudest);

        // Fabrika presetleri ayni bantta olmali: preset gezerken kullanici
        // her seferinde gain aramamali.
        //
        // Neden 8 dB de 3 dB degil: perkusif seslerin tepe/RMS orani (crest
        // factor) pad'lerden cok yuksektir. Hepsini ayni RMS'e cekmek
        // istersek pluck'lar limiter'e yaslanir. Ikisi birden mumkun degil;
        // tepe guvenligi onceliklidir, RMS bandi onun izin verdigi kadar
        // dar tutulur.
        check (loudest - quietest < 8.0f,
               "preset seviyeleri 8 dB bandinda (fark "
                   + juce::String (loudest - quietest, 1) + " dB)");

        // Hicbir preset soft limiter'e YASLANMAMALI: limiter emniyet kemeri,
        // ses tasarimi araci degil.
        check (highestPeak < 0.98f,
               "preset tepeleri limiter'e dayanmiyor (en yuksek "
                   + highestPeakName + " " + juce::String (highestPeak, 2) + ")");
    }

    //==========================================================================
    // FX zinciri (v0.3): seri pedalboard, durum kaydi ve preset etkilesimi.
    //==========================================================================
    std::printf ("\nFX zinciri\n");
    {
        PhlySynthProcessor processor;

        check (processor.getNumFxSlots() == 0, "fx: zincir bos basliyor");
        check (! processor.addFxModule ("yok-boyle-modul"), "fx: bilinmeyen tur reddedilir");

        const auto dry = renderSingleNote (processor);
        check (dry.peak > 0.001f, "fx: zincir bosken synth duyulabilir");

        // GAIN modulu: -24 dB yazilinca cikis belirgin duser (zincir calisiyor).
        check (processor.addFxModule ("gain"), "fx: GAIN modulu eklendi");
        check (processor.getNumFxSlots() == 1, "fx: zincirde 1 modul var");

        const int uid = processor.getFxSlotUid (0);
        check (uid > 0, "fx: slot kalici kimlik aldi");
        check (processor.findSlot (uid).slot == 0, "fx: uid -> konum 0");
        check (processor.getSlotTypeId (0, 0) == "gain", "fx: slot turu gain");

        const auto unity = renderSingleNote (processor);
        check (std::abs (unity.peak - dry.peak) < 0.02f,
               "fx: varsayilan GAIN (0 dB) sese dokunmaz (" + juce::String (dry.peak, 3)
                   + " -> " + juce::String (unity.peak, 3) + ")");

        processor.setSlotParamValue (0, 0, 0, -24.0f);
        const auto cut = renderSingleNote (processor);
        check (cut.peak < dry.peak * 0.2f,
               "fx: -24 dB GAIN cikisi dusurdu (" + juce::String (cut.peak, 3) + ")");
        check (cut.finite, "fx: cikis sonlu");

        //==========================================================================
        // DAW otomasyonu: sabit kimlikli ayna parametreleri (6 yuva x 8).
        //==========================================================================
        std::printf ("\nFX otomasyonu\n");
        {
            auto* autoParam = processor.getParameters().getParameter ("fxSlot1Param1");
            check (autoParam != nullptr, "oto: fxSlot1Param1 parametresi var");

            if (autoParam != nullptr)
            {
                const auto& gain = phly::core::findModuleType ("gain")->params[0];
                const auto minus24 = gain.range.convertTo0to1 (-24.0f);

                check (autoParam->getName (64) == "FX 1 Gain",
                       "oto: ad modul parametresini izler");
                check (autoParam->getLabel() == "dB", "oto: birim dB");
                check (autoParam->getNumSteps()
                           == juce::AudioProcessorParameter::getDefaultNumParameterSteps(),
                       "oto: surekli parametre (adim yok)");
                check (std::abs (autoParam->getValue() - minus24) < 0.001f,
                       "oto: UI yazimi aynaya yansidi");

                // Host otomasyonu +12 dB: motor degeri bir sonraki blokta
                // dogrudan parametreden alir (prepare / agac senkronu yok).
                autoParam->setValueNotifyingHost (gain.range.convertTo0to1 (12.0f));

                juce::AudioBuffer<float> buffer (2, blockSize);
                juce::MidiBuffer midi;
                midi.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
                midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.85f), 0);

                float automatedPeak = 0.0f;

                for (int block = 0; block < 40; ++block)
                {
                    buffer.clear();
                    processor.processBlock (buffer, midi);
                    midi.clear();
                    automatedPeak = juce::jmax (automatedPeak, buffer.getMagnitude (0, blockSize));
                }

                check (automatedPeak > unity.peak * 1.5f && automatedPeak < 20.0f,
                       "oto: host degeri seste etkili (" + juce::String (unity.peak, 3)
                           + " -> " + juce::String (automatedPeak, 3) + ")");

                // Agac (arayuz + kayit) da ayni degeri gormeli.
                processor.flushFxAutomationToTree();
                check (std::abs (processor.getSlotParamValue (0, 0, 0) - 12.0f) < 0.05f,
                       "oto: deger FX agacina yazildi");

                // Bos yuva notr kalir: ad "FX 2 -", deger 0.
                auto* emptyParam = processor.getParameters().getParameter ("fxSlot2Param1");
                check (emptyParam != nullptr && emptyParam->getName (64) == "FX 2 -",
                       "oto: bos yuva adi notr");

                // Durum kaydi aynayi da tasir (preset/proje geri yukleme).
                juce::MemoryBlock state;
                processor.getStateInformation (state);

                PhlySynthProcessor restored;
                restored.setStateInformation (state.getData(), (int) state.getSize());

                auto* restoredParam = restored.getParameters().getParameter ("fxSlot1Param1");
                check (restoredParam != nullptr
                           && std::abs (restoredParam->getValue()
                                        - gain.range.convertTo0to1 (12.0f)) < 0.001f,
                       "oto: durum kaydi aynayi geri yukledi");
            }

            // Testin geri kalani -24 dB bekliyor.
            processor.setSlotParamValue (0, 0, 0, -24.0f);
        }

        // Bypass: modul zincirde kalir ama sinyale dokunmaz.
        processor.setSlotBypassed (0, 0, true);
        check (processor.isSlotBypassed (0, 0), "fx: bypass isaretlendi");
        const auto bypassed = renderSingleNote (processor);
        check (std::abs (bypassed.peak - dry.peak) < 0.02f, "fx: bypass sinyali geri getirdi");
        processor.setSlotBypassed (0, 0, false);

        // Durum kaydi: FX zinciri projeyle birlikte gider.
        juce::MemoryBlock state;
        processor.getStateInformation (state);

        PhlySynthProcessor reloaded;
        reloaded.setStateInformation (state.getData(), (int) state.getSize());

        check (reloaded.getNumFxSlots() == 1, "fx: durum kaydi zinciri tasidi");
        check (reloaded.getSlotTypeId (0, 0) == "gain", "fx: yuklenen slot turu dogru");
        check (std::abs (reloaded.getSlotParamValue (0, 0, 0) - (-24.0f)) < 0.001f,
               "fx: yuklenen slot parametresi dogru");

        const auto reloadedPeak = renderSingleNote (reloaded).peak;
        check (reloadedPeak < dry.peak * 0.2f, "fx: yuklenen zincir seste de etkili");

        // Siralama + silme.
        check (processor.addFxModule ("width"), "fx: ikinci modul (WIDTH) eklendi");
        check (processor.getNumFxSlots() == 2, "fx: zincirde 2 modul var");

        processor.moveFxSlot (0, 1);
        check (processor.getSlotTypeId (0, 0) == "width"
                   && processor.getSlotTypeId (0, 1) == "gain",
               "fx: siralama degisti (WIDTH once)");
        check (processor.findSlot (uid).slot == 1, "fx: uid tasindiktan sonra da bulunur");

        check (processor.getParameters().getParameter ("fxSlot1Param1")->getName (64) == "FX 1 Width",
               "oto: ayna adi yeni yuva 1'i izler");
        check (processor.getParameters().getParameter ("fxSlot2Param1")->getName (64) == "FX 2 Gain",
               "oto: ayna adi yeni yuva 2'yi izler");

        processor.removeSlot (0, 1);
        check (processor.getNumFxSlots() == 1, "fx: modul kaldirildi");
        check (! processor.findSlot (uid).isValid(), "fx: kaldirilan uid artik yok");
        check (processor.getParameters().getParameter ("fxSlot2Param1")->getName (64) == "FX 2 -",
               "oto: silinen modulun aynasi notrlesir");

        // Modulasyon PhlySynth'te yok: kartlar halka cizmemeli.
        check (! processor.supportsModulation(), "fx: host modulasyon sunmuyor");
        check (processor.findModulationRoute (uid, 0, false).sourceId == 0,
               "fx: route yok sentineli (sourceId == 0)");
    }

    //==========================================================================
    // Rastgelelikten çıkarma (v0.7.1): kullanıcı tercihi proje kaydıyla
    // taşınır; preset seçimi onu silmez ve "değişti" göstergesini kirletmez.
    //==========================================================================
    {
        PhlySynthProcessor processor;

        check (processor.getRandomExclusions().empty(), "exclusions: varsayilan liste bos");
        check (! processor.isRandomExcluded ("cutoffA"), "exclusions: varsayilan olarak dahil");

        processor.setRandomExcluded ("cutoffA", true);
        processor.setRandomExcluded ("wave1", true);

        check (processor.isRandomExcluded ("cutoffA") && processor.isRandomExcluded ("wave1"),
               "exclusions: iki parametre cikarildi");
        check (processor.getRandomExclusions().size() == 2, "exclusions: liste tekil");

        processor.setRandomExcluded ("wave1", false);
        check (! processor.isRandomExcluded ("wave1") && processor.getRandomExclusions().size() == 1,
               "exclusions: geri dahil etme listeden siler");
        processor.setRandomExcluded ("wave1", true);

        // Parametre agacina sizmamali: preset karsilastirmasi bunu gormez.
        check (! processor.getParameters().copyState().getChildWithName ("RANDOM").isValid(),
               "exclusions: APVTS agacinda RANDOM dugumu yok");

        // Proje kaydi: liste durum XML'inde yasar.
        juce::MemoryBlock state;
        processor.getStateInformation (state);

        PhlySynthProcessor restored;
        restored.setStateInformation (state.getData(), (int) state.getSize());

        check (restored.isRandomExcluded ("cutoffA") && restored.isRandomExcluded ("wave1")
                   && restored.getRandomExclusions().size() == 2,
               "exclusions: durum kaydi listeyi geri yukledi");
        check (! restored.isRandomExcluded ("cutoffB"),
               "exclusions: kayitta olmayan parametre dahil kalir");

        // Preset yuklemesi listeyi silmez: dislama kullanici tercihidir.
        auto& presets = processor.getPresetManager();
        check (presets.loadByName ("Init"), "exclusions: Init yuklendi");
        check (processor.isRandomExcluded ("cutoffA"),
               "exclusions: preset yuklemesi listeyi korur");

        const bool cleanAfterLoad = ! presets.isModified();
        processor.setRandomExcluded ("cutoffB", true);
        check (cleanAfterLoad && ! presets.isModified(),
               "exclusions: dislama preset'i \"degisti\" gostermez");

        // RANDOM dugumu olmayan eski proje: liste temizlenir (varsayilan
        // "hepsi dahil"), yoksa yeni surumle acilan eski proje sessizce
        // kisitlanmis kalirdi.
        juce::MemoryBlock legacy;

        if (std::unique_ptr<juce::XmlElement> xml {
                juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize()) })
        {
            xml->removeChildElement (xml->getChildByName ("RANDOM"), true);
            juce::AudioProcessor::copyXmlToBinary (*xml, legacy);
        }

        PhlySynthProcessor legacyLoaded;
        legacyLoaded.setRandomExcluded ("cutoffA", true);
        legacyLoaded.setStateInformation (legacy.getData(), (int) legacy.getSize());
        check (legacyLoaded.getRandomExclusions().empty(),
               "exclusions: RANDOM dugumu olmayan eski durum listeyi temizler");
    }

    std::printf ("\n%d kontrol, %d basarisiz\n", checkCount, failCount);

    if (failCount > 0)
    {
        std::printf ("SONUC: BASARISIZ\n");
        return 1;
    }

    std::printf ("SONUC: GECTI\n");
    std::printf ("Tum presetler hazir.\n");
    return 0;
}
