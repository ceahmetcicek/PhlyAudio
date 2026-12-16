// ==============================================================================
// nest_state_test — PhlyNest işlemcisinin (çok bantlı rack, v0.2) başsız
// doğrulaması: durum ağacı kuralları ve proje kaydı.
//
// Ne kanıtlar?
//   1) Yeni örnek üç bantla açılır (200 Hz / 2 kHz).
//   2) v0.1 projesi (RACK altında doğrudan SLOT'lar) tek banda taşınır;
//      modüller, değerler ve bypass korunur.
//   3) Durum round-trip: bantlar, crossover'lar, solo/mute, seçili bant,
//      slotlar ve değerler kaydet -> yükle sonrası birebir aynı.
//   4) Bant ekleme: seçili bant logaritmik ortasından bölünür; zincir alt
//      yarıda kalır, yeni bant boş ve seçili; 5 bant sınırı.
//   5) Bant kaldırma: aralık komşuya katılır; son bant kaldırılamaz.
//   6) Crossover kırpma: komşulara en az 1 oktav, kenar sınırları.
//   7) Slotu başka banda taşıma: uid ve değerler korunur.
//   8) Bant başına modül sınırı yok (8'in üstü eklenir, taşınır, kaydedilir).
//   9) Geri al / yinele: yapısal adımlar, birleşen knob/crossover
//      sürüklemeleri, bant silmenin modülleriyle geri gelmesi, ses, durum
//      yüklemenin geçmişi temizlemesi.
//  10) Ses: boş üç bant genliği korur; uzun zincir (20 modül) doğru işler.
//  11) Spektrum: işlemcinin giriş tap'i + analizör; 1 kHz sinüs doğru
//      frekansta ve seviyede (-6 dBFS); sessizlikte eğri tabana iner;
//      çıkış tap'i işlemeyi yansıtır (susturulan bant çıkışta düşer).
//  12) Bant çıkış kazancı: varsayılan 0, kırpma, kaydet/yükle, geri al,
//      eski dosyada 0 dB, ses.
//  13) Düzenleme jesti (v0.7): jest içindeki çok parametreli yazımlar tek
//      geri alma adımı; iki jest iki adım; EQ8 slotu kaydet/yükle.
//  14) Preset sistemi (v0.8): fabrika rack'leri, değişiklik işareti, preset
//      yüklemenin tek UNDO olması, kullanıcı preseti kaydet/yükle/sil, başka
//      plugin'in dosyasını reddetme, önceki/sonraki, adın projeyle taşınması.
//  15) PhlyMotion preset round-trip.
//  16) PhlyMotion route API'si: sentinel, hedef doğrulaması, derinlik,
//      bant kazancı, kaldırma, undo, proje kaydı.
//
// Çalıştırma: build\tests\nest_state\NestStateTest_artefacts\Release\
//             NestStateTest.exe        (çıkış kodu 0 = tüm testler geçti)
// ==============================================================================

#include <cmath>
#include <cstdio>

#include <juce_audio_processors/juce_audio_processors.h>

#include "NestPresets.h"
#include "PluginProcessor.h"
#include "SpectrumAnalyzer.h"

namespace
{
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

bool near (float value, float expected, float tolerance = 0.01f)
{
    return std::abs (value - expected) <= tolerance * juce::jmax (1.0f, std::abs (expected));
}

juce::MemoryBlock saveState (PhlyNestProcessor& processor)
{
    juce::MemoryBlock block;
    processor.getStateInformation (block);
    return block;
}

void loadState (PhlyNestProcessor& processor, const juce::MemoryBlock& block)
{
    processor.setStateInformation (block.getData(), (int) block.getSize());
}

/** Sinüsü işlemciden geçirir; son bloğun tepe değerini döndürür. */
float renderSinePeak (PhlyNestProcessor& processor, double hz, int blocks)
{
    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 512;

    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;
    double phase = 0.0;
    float peak = 0.0f;

    for (int b = 0; b < blocks; ++b)
    {
        for (int i = 0; i < blockSize; ++i)
        {
            const auto value = 0.5f * (float) std::sin (phase);
            phase += juce::MathConstants<double>::twoPi * hz / sampleRate;

            buffer.setSample (0, i, value);
            buffer.setSample (1, i, value);
        }

        processor.processBlock (buffer, midi);
        peak = buffer.getMagnitude (0, blockSize);
    }

    return peak;
}
} // namespace

//==============================================================================
int main()
{
    std::printf ("PhlyNest durum testi basliyor\n\n");

    // --- 1) Yeni örnek: üç bant ----------------------------------------------
    {
        PhlyNestProcessor processor;

        check (processor.getNumBands() == 3, "yeni ornek: 3 bant");
        check (near (processor.getBandHighHz (0), 200.0f), "yeni ornek: 1. crossover 200 Hz");
        check (near (processor.getBandHighHz (1), 2000.0f), "yeni ornek: 2. crossover 2 kHz");
        check (near (processor.getBandLowHz (0), 20.0f) && near (processor.getBandHighHz (2), 20000.0f),
               "yeni ornek: spektrum kenarlari 20 Hz / 20 kHz");
        check (processor.getSelectedBand() == 0, "yeni ornek: secili bant 1");
    }

    // --- 2) v0.1 projesinin taşınması ----------------------------------------
    {
        const auto legacyXml = juce::String (
            "<PARAMETERS><RACK>"
            "<SLOT uid=\"1\" type=\"gain\" bypass=\"0\" gain=\"12.0\" invert=\"0\" mute=\"0\"/>"
            "<SLOT uid=\"2\" type=\"width\" bypass=\"1\" width=\"150.0\" mono=\"0\" swap=\"1\"/>"
            "</RACK></PARAMETERS>");

        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary (*juce::parseXML (legacyXml), block);

        PhlyNestProcessor processor;
        loadState (processor, block);

        check (processor.getNumBands() == 1, "v0.1 tasima: tek bant");
        check (processor.getNumSlots (0) == 2, "v0.1 tasima: 2 slot");
        check (processor.getSlotTypeId (0, 0) == "gain" && processor.getSlotTypeId (0, 1) == "width",
               "v0.1 tasima: sira korundu (GAIN, WIDTH)");
        check (near (processor.getSlotParamValue (0, 0, 0), 12.0f), "v0.1 tasima: gain +12 dB korundu");
        check (processor.isSlotBypassed (0, 1), "v0.1 tasima: WIDTH bypass korundu");
        check (processor.getSlotUid (0, 1) == 2, "v0.1 tasima: uid korundu");

        processor.prepareToPlay (48000.0, 512);
        const auto peak = renderSinePeak (processor, 440.0, 20);
        check (near (peak, 2.0f, 0.06f), "v0.1 tasima: ses ayni (+12 dB, tek bant, crossover yok) ("
                                              + juce::String (peak, 3) + ")");
    }

    // --- 3) Durum round-trip -------------------------------------------------
    {
        PhlyNestProcessor source;
        source.addModule (0, "gain");
        source.addModule (1, "filter");
        source.addModule (1, "width");
        source.setSlotParamValue (1, 0, 0, 1234.0f); // cutoff
        source.setSlotBypassed (1, 1, true);
        source.setCrossoverHz (0, 150.0f);
        source.setBandSolo (1, true);
        source.setBandMute (2, true);
        source.setSelectedBand (2);

        PhlyNestProcessor restored;
        loadState (restored, saveState (source));

        check (restored.getNumBands() == 3, "round-trip: bant sayisi");
        check (near (restored.getBandHighHz (0), 150.0f), "round-trip: crossover 150 Hz");
        check (restored.isBandSoloed (1) && ! restored.isBandSoloed (0), "round-trip: solo");
        check (restored.isBandMuted (2) && ! restored.isBandMuted (1), "round-trip: mute");
        check (restored.getSelectedBand() == 2, "round-trip: secili bant");
        check (restored.getNumSlots (0) == 1 && restored.getNumSlots (1) == 2
                   && restored.getNumSlots (2) == 0, "round-trip: bant basina slot sayilari");
        check (restored.getSlotTypeId (1, 0) == "filter" && restored.getSlotTypeId (1, 1) == "width",
               "round-trip: slot sirasi");
        check (near (restored.getSlotParamValue (1, 0, 0), 1234.0f), "round-trip: cutoff 1234 Hz");
        check (restored.isSlotBypassed (1, 1) && ! restored.isSlotBypassed (1, 0), "round-trip: bypass");
    }

    // --- 3b) REVERB slotu: yeni modül kayıt defterinde ve durumda --------------
    {
        PhlyNestProcessor source;
        check (source.addModule (0, "reverb"), "reverb: slot eklendi");
        source.setSlotParamValue (0, 0, 1, 4.2f); // decay
        source.setSlotParamValue (0, 0, 6, 35.0f); // mix

        PhlyNestProcessor restored;
        loadState (restored, saveState (source));

        check (restored.getSlotTypeId (0, 0) == "reverb", "reverb: tur kaydi");
        check (near (restored.getSlotParamValue (0, 0, 1), 4.2f)
                   && near (restored.getSlotParamValue (0, 0, 6), 35.0f),
               "reverb: decay ve mix kaydi");
    }

    // --- 3c) PhlyMotion: MOTION agaci + makro APVTS ----------------------------
    {
        using phly::core::ModulationState;
        namespace motion = phlynest::motion;

        PhlyNestProcessor source;

        check (source.getParameters().size() == 4, "motion: 4 makro APVTS parametresi");
        check (source.getMotionTree().hasType ("MOTION")
                   && source.getMotionTree().getNumChildren() == 5,
               "motion: varsayilan MOTION (4 LFO + 1 ENV)");
        check (source.getMotionState().numRoutes == 0, "motion: varsayilan route yok");

        source.addModule (0, "gain");
        const int slotUid = source.getSlotUid (0, 0);
        const int bandUid = source.getBandUid (0);

        ModulationState state;
        state.lfos[0].shape = phly::core::LfoShape::triangle;
        state.lfos[0].rateHz = 2.5f;
        state.lfos[0].sync = true;
        state.lfos[0].division = phly::core::SyncDivision::eighth;
        state.lfos[0].phase = 0.25f;
        state.lfos[0].fadeInSeconds = 1.5f;
        state.lfos[0].bipolar = false;

        state.lfos[2].shape = phly::core::LfoShape::sampleHold;

        state.envelope.bandUid = bandUid;
        state.envelope.attackMs = 5.0f;
        state.envelope.releaseMs = 300.0f;
        state.envelope.sensitivityDb = 6.0f;
        state.envelope.gain = 2.0f;

        state.routes[0].sourceId = phly::core::macroSourceId (0);
        state.routes[0].targetUid = slotUid;
        state.routes[0].paramIndex = 0;
        state.routes[0].depth = 0.35f;
        state.routes[0].invert = true;

        state.routes[1].sourceId = phly::core::lfoSourceId (1);
        state.routes[1].targetUid = bandUid;
        state.routes[1].targetIsBandGain = true;
        state.routes[1].paramIndex = -1;
        state.routes[1].depth = -0.2f;
        state.routes[1].exponential = true;
        state.numRoutes = 2;

        source.setMotionState (state);

        PhlyNestProcessor restored;
        loadState (restored, saveState (source));
        const auto read = restored.getMotionState();

        check (read.numRoutes == 2, "motion: route sayisi kaydedildi");
        check (read.lfos[0].shape == phly::core::LfoShape::triangle
                   && near (read.lfos[0].rateHz, 2.5f)
                   && read.lfos[0].sync
                   && read.lfos[0].division == phly::core::SyncDivision::eighth
                   && near (read.lfos[0].phase, 0.25f)
                   && near (read.lfos[0].fadeInSeconds, 1.5f)
                   && ! read.lfos[0].bipolar,
               "motion: LFO ayarlari round-trip");
        check (read.lfos[2].shape == phly::core::LfoShape::sampleHold,
               "motion: sample & hold round-trip");
        check (read.envelope.bandUid == bandUid
                   && near (read.envelope.attackMs, 5.0f)
                   && near (read.envelope.releaseMs, 300.0f)
                   && near (read.envelope.sensitivityDb, 6.0f)
                   && near (read.envelope.gain, 2.0f),
               "motion: envelope ayarlari round-trip");
        check (read.routes[0].targetUid == slotUid
                   && read.routes[0].paramIndex == 0
                   && near (read.routes[0].depth, 0.35f)
                   && read.routes[0].invert && ! read.routes[0].exponential,
               "motion: slot route round-trip");
        check (read.routes[1].targetIsBandGain
                   && read.routes[1].targetUid == bandUid
                   && near (read.routes[1].depth, -0.2f)
                   && read.routes[1].exponential,
               "motion: bant gain route round-trip");
        check ((int) restored.getMotionTree()["routeCount"] == 2
                   && restored.getMotionVersion() > 0,
               "motion: agac sayaci ve surum");

        check (source.canUndo(), "motion: degisiklik undo adimi");
        source.undo();
        check (source.getMotionState().numRoutes == 0, "motion: undo route'lari kaldirdi");
        source.redo();
        check (source.getMotionState().numRoutes == 2, "motion: redo route'lari geri getirdi");

        // Bozuk agac: bilinmeyen shape/aralik disi degerler kirpilir.
        auto broken = motion::makeDefaultTree();
        broken.getChild (0).setProperty ("shape", "bogus", nullptr);
        broken.getChild (0).setProperty ("rate", 999.0, nullptr);
        broken.appendChild ([] {
            juce::ValueTree route ("ROUTE");
            route.setProperty ("source", 99, nullptr);
            route.setProperty ("targetUid", 0, nullptr);
            route.setProperty ("depth", 5.0, nullptr);
            return route;
        }(), nullptr);

        const auto sanitized = motion::fromTree (broken);
        check (sanitized.lfos[0].shape == phly::core::LfoShape::sine
                   && near (sanitized.lfos[0].rateHz, 20.0f)
                   && sanitized.numRoutes == 0,
               "motion: bozuk agac kirpildi");

        // Makro APVTS -> motor: %100 makro gain route'unu yukseltir.
        PhlyNestProcessor macroProcessor;
        macroProcessor.addModule (0, "gain");
        const int macroSlotUid = macroProcessor.getSlotUid (0, 0);
        macroProcessor.prepareToPlay (48000.0, 512);

        ModulationState macroState;
        macroState.routes[0].sourceId = phly::core::macroSourceId (0);
        macroState.routes[0].targetUid = macroSlotUid;
        macroState.routes[0].paramIndex = 0;
        macroState.routes[0].depth = 0.2f;
        macroState.numRoutes = 1;
        macroProcessor.setMotionState (macroState);

        macroProcessor.getParameters()[0]->setValueNotifyingHost (0.0f);
        const float macroDry = renderSinePeak (macroProcessor, 100.0, 20);
        macroProcessor.getParameters()[0]->setValueNotifyingHost (1.0f);
        const float macroWet = renderSinePeak (macroProcessor, 100.0, 20);

        check (macroWet > macroDry * 1.1f,
               "motion: makro APVTS -> motor ("
                   + juce::String (macroWet, 3) + ")");
    }

    // --- 4) Bant ekleme ---------------------------------------------------------
    {
        PhlyNestProcessor processor;
        processor.addModule (1, "gain");
        processor.setSelectedBand (1); // 200 Hz - 2 kHz

        check (processor.addBand(), "bant ekleme: secili bant bolundu");
        check (processor.getNumBands() == 4, "bant ekleme: 4 bant");
        check (near (processor.getBandHighHz (1), std::sqrt (200.0f * 2000.0f)),
               "bant ekleme: logaritmik orta (~632 Hz)");
        check (near (processor.getBandHighHz (2), 2000.0f), "bant ekleme: yeni bant eski ust kenari devraldi");
        check (processor.getNumSlots (1) == 1 && processor.getNumSlots (2) == 0,
               "bant ekleme: zincir alt yarida, yeni bant bos");
        check (processor.getSelectedBand() == 2, "bant ekleme: yeni bant secili");

        processor.addBand();
        check (processor.getNumBands() == 5, "bant ekleme: 5 bant");
        check (! processor.canAddBand() && ! processor.addBand(), "bant ekleme: 5 bant siniri");

        bool ascending = true;

        for (int b = 1; b + 1 < processor.getNumBands(); ++b)
            ascending = ascending && processor.getBandHighHz (b) >= processor.getBandHighHz (b - 1) * 2.0f * 0.999f;

        check (ascending, "bant ekleme: crossover'lar sirali, aralar >= 1 oktav");
    }

    // --- 5) Bant kaldırma ---------------------------------------------------------
    {
        PhlyNestProcessor processor;
        processor.addModule (1, "gain");
        processor.setSelectedBand (2);

        processor.removeBand (1); // orta bant: aralığı alt komşuya katılır
        check (processor.getNumBands() == 2, "bant kaldirma: 2 bant");
        check (near (processor.getBandHighHz (0), 2000.0f), "bant kaldirma: alt komsu ust kenari devraldi");
        check (processor.getSelectedBand() == 1, "bant kaldirma: secim kaydi");
        check (processor.getNumSlots (0) == 0 && processor.getNumSlots (1) == 0,
               "bant kaldirma: bandin modulleri kaldirildi");

        processor.removeBand (0);
        check (processor.getNumBands() == 1, "bant kaldirma: 1 bant");
        processor.removeBand (0);
        check (processor.getNumBands() == 1, "bant kaldirma: son bant kaldirilamaz");
    }

    // --- 6) Crossover kırpma ----------------------------------------------------------
    {
        PhlyNestProcessor processor; // 200 Hz / 2 kHz

        processor.setCrossoverHz (0, 5000.0f);
        check (near (processor.getBandHighHz (0), 1000.0f), "crossover kirpma: ust komsuya 1 oktav (1 kHz)");

        processor.setCrossoverHz (1, 100.0f);
        check (near (processor.getBandHighHz (1), 2000.0f), "crossover kirpma: alt komsuya 1 oktav (2 kHz)");

        processor.setCrossoverHz (0, 5.0f);
        check (near (processor.getBandHighHz (0), 30.0f), "crossover kirpma: alt kenar 30 Hz");

        processor.setCrossoverHz (1, 19000.0f);
        check (near (processor.getBandHighHz (1), 15000.0f), "crossover kirpma: ust kenar 15 kHz");
    }

    // --- 7) Slotu başka banda taşıma ---------------------------------------------------
    {
        PhlyNestProcessor processor;
        processor.addModule (0, "filter");
        processor.setSlotParamValue (0, 0, 0, 800.0f);
        const int uid = processor.getSlotUid (0, 0);

        check (processor.moveSlotToBand (uid, 2), "banda tasima: kabul edildi");
        check (processor.getNumSlots (0) == 0 && processor.getNumSlots (2) == 1, "banda tasima: hedef bantta");
        check (processor.getSlotUid (2, 0) == uid, "banda tasima: uid korundu");
        check (near (processor.getSlotParamValue (2, 0, 0), 800.0f), "banda tasima: deger korundu");
        check (! processor.moveSlotToBand (uid, 2), "banda tasima: ayni banda tasima reddedildi");

    }

    // --- 8) Modül sınırı yok ----------------------------------------------------------
    {
        PhlyNestProcessor processor;

        bool allAdded = true;

        for (int i = 0; i < 20; ++i)
            allAdded = processor.addModule (1, "gain") && allAdded;

        check (allAdded && processor.getNumSlots (1) == 20, "sinirsiz: bantta 20 modul (8'in ustu kabul)");

        processor.addModule (0, "filter");
        check (processor.moveSlotToBand (processor.getSlotUid (0, 0), 1) && processor.getNumSlots (1) == 21,
               "sinirsiz: 20 modullu banda tasima kabul edildi (21)");

        PhlyNestProcessor restored;
        loadState (restored, saveState (processor));
        check (restored.getNumSlots (1) == 21 && restored.getSlotTypeId (1, 20) == "filter",
               "sinirsiz: 21 modul kaydet/yukle");

        // Ses: 20 GAIN (0 dB) + sonda +12 dB -> ~x4; uzun zincir doğru işler.
        processor.setSlotParamValue (1, 19, 0, 12.0f);
        processor.removeSlot (1, 20);
        processor.prepareToPlay (48000.0, 512);

        const auto peak = renderSinePeak (processor, 440.0, 20);
        check (near (peak, 1.95f, 0.08f), "sinirsiz: 20 modullu zincir sesi dogru (+12 dB) ("
                                               + juce::String (peak, 3) + ")");
        processor.releaseResources();
    }

    // --- 9) Geri al / yinele ---------------------------------------------------------
    {
        PhlyNestProcessor processor;
        check (! processor.canUndo(), "geri al: yeni ornekte gecmis bos");

        processor.addModule (1, "gain");
        processor.addModule (1, "filter");
        check (processor.canUndo() && processor.undo() && processor.getNumSlots (1) == 1,
               "geri al: son modul eklemesi geri alindi");
        check (processor.canRedo() && processor.redo() && processor.getNumSlots (1) == 2
                   && processor.getSlotTypeId (1, 1) == "filter",
               "yinele: modul geri geldi");

        // Knob sürükleme: aynı parametreye art arda yazımlar TEK adım.
        for (int i = 1; i <= 20; ++i)
            processor.setSlotParamValue (1, 0, 0, (float) i * 0.5f); // gain 0.5 ... 10 dB

        processor.undo();
        check (near (processor.getSlotParamValue (1, 0, 0), 0.0f),
               "geri al: knob suruklemesi tek adimda geri alindi (0 dB)");
        processor.redo();
        check (near (processor.getSlotParamValue (1, 0, 0), 10.0f), "yinele: knob +10 dB");

        // Farklı parametre = ayrı adım.
        processor.setSlotParamValue (1, 1, 0, 1000.0f); // FILTER cutoff
        processor.undo();
        check (near (processor.getSlotParamValue (1, 1, 0), 20000.0f)
                   && near (processor.getSlotParamValue (1, 0, 0), 10.0f),
               "geri al: farkli parametre ayri adim (gain korundu)");

        // Bant silme: modülleri ve değerleriyle geri gelir.
        const int uid = processor.getSlotUid (1, 0);
        processor.removeBand (1);
        check (processor.getNumBands() == 2, "geri al: bant silindi");
        processor.undo();
        check (processor.getNumBands() == 3 && processor.getNumSlots (1) == 2
                   && processor.getSlotUid (1, 0) == uid
                   && near (processor.getSlotParamValue (1, 0, 0), 10.0f)
                   && near (processor.getBandHighHz (1), 2000.0f),
               "geri al: silinen bant modulleri, degerleri ve crossover'iyla geri geldi");

        // Crossover sürükleme: tek adım.
        for (int i = 0; i < 10; ++i)
            processor.setCrossoverHz (0, 200.0f + (float) i * 30.0f);

        processor.undo();
        check (near (processor.getBandHighHz (0), 200.0f), "geri al: crossover suruklemesi tek adim");

        // Bant ekleme + solo.
        processor.addBand();
        processor.setBandSolo (0, true);
        processor.undo();
        check (! processor.isBandSoloed (0) && processor.getNumBands() == 4, "geri al: solo");
        processor.undo();
        check (processor.getNumBands() == 3, "geri al: bant ekleme");

        // Geri alınan durum sese de yansır: motor tariften yeniden kurulur.
        processor.prepareToPlay (48000.0, 512);
        processor.removeSlot (1, 1);  // FILTER çıkar
        processor.setSlotParamValue (1, 0, 0, 12.0f);
        processor.undo();             // gain 10 dB'e döner
        const auto peak = renderSinePeak (processor, 440.0, 20);
        check (peak > 1.2f && peak < 1.7f, "geri al: ses geri alinan degerle (+10 dB, orta bant) ("
                                               + juce::String (peak, 3) + ")");
        processor.releaseResources();

        // Durum yükleme geçmişi temizler.
        PhlyNestProcessor other;
        loadState (processor, saveState (other));
        check (! processor.canUndo() && ! processor.canRedo(), "geri al: durum yukleme gecmisi temizledi");
    }

    // --- 10) Ses: boş üç bant genliği korur -------------------------------------------------
    {
        PhlyNestProcessor processor;
        processor.prepareToPlay (48000.0, 512);

        for (const double hz : { 100.0, 200.0, 1000.0, 2000.0, 8000.0 })
        {
            const auto peak = renderSinePeak (processor, hz, 20);
            check (peak > 0.46f && peak < 0.53f, "ses: bos 3 bant duz, " + juce::String (hz, 0) + " Hz ("
                                                     + juce::String (peak, 3) + ")");
        }

        processor.releaseResources();
    }

    // --- 11) Spektrum analizörü --------------------------------------------------------
    {
        PhlyNestProcessor processor;
        processor.prepareToPlay (48000.0, 512);
        renderSinePeak (processor, 1000.0, 20); // tepe 0.5 = -6 dBFS; FFT penceresi (8192) dolar

        phly::core::SpectrumAnalyzer analyzer;
        analyzer.update (processor.getInputTap(), 48000.0, 1.0f / 30.0f);

        const auto& levels = analyzer.getLevelsDb();
        int peakPoint = 0;

        for (int p = 1; p < phly::core::SpectrumAnalyzer::numPoints; ++p)
            if (levels[(size_t) p] > levels[(size_t) peakPoint])
                peakPoint = p;

        const auto peakHz = phly::core::SpectrumAnalyzer::frequencyForPoint (peakPoint);
        const auto peakDb = levels[(size_t) peakPoint];

        check (peakHz > 950.0f && peakHz < 1050.0f, "spektrum: tepe 1 kHz'de ("
                                                        + juce::String (peakHz, 0) + " Hz)");
        check (peakDb > -7.5f && peakDb < -4.5f, "spektrum: seviye ~-6 dBFS (1 kHz'de egim 0) ("
                                                     + juce::String (peakDb, 1) + " dB)");

        const auto farDb = levels[(size_t) 20]; // ~35 Hz: sinüsten uzak
        check (farDb < peakDb - 40.0f, "spektrum: sinusten uzak frekans dusuk ("
                                           + juce::String (farDb, 1) + " dB)");

        // Yeni örnek yok (çalma durdu): eğri yavaşça tabana iner.
        for (int t = 0; t < 90; ++t)
            analyzer.update (processor.getInputTap(), 48000.0, 1.0f / 30.0f);

        check (analyzer.isSilent(), "spektrum: sessizlikte tabana indi");
        processor.releaseResources();
    }

    // Çıkış spektrumu: orta bant (200 Hz – 2 kHz) susturulunca 1 kHz girişte
    // durur, çıkışta düşer (LR4 komşu bantların sızıntısı ~-24 dB).
    {
        PhlyNestProcessor processor;
        processor.setBandMute (1, true);
        processor.prepareToPlay (48000.0, 512);
        renderSinePeak (processor, 1000.0, 20);

        phly::core::SpectrumAnalyzer input, output;
        input.update (processor.getInputTap(), 48000.0, 1.0f / 30.0f);
        output.update (processor.getOutputTap(), 48000.0, 1.0f / 30.0f);

        auto levelNear1k = [] (const phly::core::SpectrumAnalyzer& analyzer)
        {
            float best = phly::core::SpectrumAnalyzer::floorDb;

            for (int p = 0; p < phly::core::SpectrumAnalyzer::numPoints; ++p)
            {
                const auto hz = phly::core::SpectrumAnalyzer::frequencyForPoint (p);

                if (hz > 950.0f && hz < 1050.0f)
                    best = juce::jmax (best, analyzer.getLevelsDb()[(size_t) p]);
            }

            return best;
        };

        const auto inDb = levelNear1k (input);
        const auto outDb = levelNear1k (output);

        check (inDb > -8.0f, "cikis spektrumu: giris 1 kHz ~-6 dB (" + juce::String (inDb, 1) + " dB)");
        check (outDb < inDb - 18.0f, "cikis spektrumu: susturulan bantta cikis dustu ("
                                         + juce::String (outDb, 1) + " dB)");
        processor.releaseResources();
    }

    // --- 12) Bant çıkış kazancı --------------------------------------------------------
    {
        PhlyNestProcessor processor;
        check (near (processor.getBandGainDb (1), 0.0f), "bant kazanci: varsayilan 0 dB");

        processor.setBandGainDb (1, -30.0f);
        check (near (processor.getBandGainDb (1), -24.0f), "bant kazanci: alt sinir -24 dB");
        processor.setBandGainDb (1, 20.0f);
        check (near (processor.getBandGainDb (1), 12.0f), "bant kazanci: ust sinir +12 dB");

        // Sürükleme tek adım: -24 ... +12 arası yazımlar birleşti; geri al -> 0.
        processor.undo();
        check (near (processor.getBandGainDb (1), 0.0f), "bant kazanci: geri al (surukleme tek adim)");

        processor.setBandGainDb (1, -6.0f);

        PhlyNestProcessor restored;
        loadState (restored, saveState (processor));
        check (near (restored.getBandGainDb (1), -6.0f) && near (restored.getBandGainDb (0), 0.0f),
               "bant kazanci: kaydet/yukle");

        // Ses: orta bant -6 dB -> 440 Hz ~0.25.
        restored.prepareToPlay (48000.0, 512);
        const auto peak = renderSinePeak (restored, 440.0, 20);
        check (peak > 0.23f && peak < 0.29f, "bant kazanci: ses (orta bant -6 dB) ("
                                                 + juce::String (peak, 3) + ")");
        restored.releaseResources();

        // v0.4 dosyası (gain niteliği yok): 0 dB.
        const auto oldXml = juce::String (
            "<PARAMETERS><RACK selected=\"0\">"
            "<BAND uid=\"1\" split=\"500.0\" solo=\"0\" mute=\"0\"/>"
            "<BAND uid=\"2\" split=\"20000.0\" solo=\"0\" mute=\"0\"/>"
            "</RACK></PARAMETERS>");

        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary (*juce::parseXML (oldXml), block);

        PhlyNestProcessor legacy;
        loadState (legacy, block);
        check (legacy.getNumBands() == 2 && near (legacy.getBandGainDb (0), 0.0f)
                   && near (legacy.getBandHighHz (0), 500.0f),
               "bant kazanci: v0.4 dosyasinda 0 dB");
    }

    // --- 13) Düzenleme jesti + EQ8 slotu ---------------------------------------------
    {
        PhlyNestProcessor processor;
        processor.addModule (1, "eq8");

        // EQ8 bant 3: on (idx 10), freq (12), gain (13) — tek sürükleme gibi.
        processor.beginEditGesture();
        processor.setSlotParamValue (1, 0, 10, 1.0f);

        for (int i = 1; i <= 15; ++i)
        {
            processor.setSlotParamValue (1, 0, 12, 200.0f + (float) i * 20.0f);
            processor.setSlotParamValue (1, 0, 13, (float) i * 0.4f);
        }

        processor.endEditGesture();

        check (near (processor.getSlotParamValue (1, 0, 12), 500.0f) && near (processor.getSlotParamValue (1, 0, 13), 6.0f),
               "jest: EQ8 bant 3 surukleme yazildi (500 Hz, +6 dB)");

        // İkinci jest: Q.
        processor.beginEditGesture();
        processor.setSlotParamValue (1, 0, 14, 2.5f);
        processor.endEditGesture();

        processor.undo();
        check (near (processor.getSlotParamValue (1, 0, 14), 0.71f) && near (processor.getSlotParamValue (1, 0, 12), 500.0f),
               "jest: ikinci jest ayri adim (yalnizca Q geri alindi)");

        processor.undo();
        check (near (processor.getSlotParamValue (1, 0, 10), 0.0f) && near (processor.getSlotParamValue (1, 0, 12), 200.0f)
                   && near (processor.getSlotParamValue (1, 0, 13), 0.0f),
               "jest: cok parametreli surukleme tek adimda geri alindi (on + freq + gain)");

        processor.redo();
        processor.redo();

        PhlyNestProcessor restored;
        loadState (restored, saveState (processor));
        check (restored.getSlotTypeId (1, 0) == "eq8" && near (restored.getSlotParamValue (1, 0, 12), 500.0f)
                   && near (restored.getSlotParamValue (1, 0, 14), 2.5f) && near (restored.getSlotParamValue (1, 0, 10), 1.0f),
               "EQ8 slotu: kaydet/yukle (41 parametre)");
    }

    // --- 14) Preset sistemi (v0.8) ------------------------------------------------------
    {
        using Presets = phly::core::PresetManager;

        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("PhlyNestPresetTest_" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));

        PhlyNestProcessor processor;
        Presets presets ("PhlyNest", processor.presetCallbacks(), createNestFactoryPresets(), folder);

        const auto entries = presets.getEntries();
        check (entries.size() == 22 && entries[0].isFactory && entries[1].name == "Multiband Glue",
               "preset: 22 fabrika preseti (Init, Multiband Glue, ...)");

        // Fabrika yükleme: üç bant, her bantta bir COMP.
        check (presets.loadByName ("Multiband Glue"), "preset: Multiband Glue yuklendi");
        check (processor.getNumBands() == 3 && processor.getSlotTypeId (0, 0) == "comp"
                   && processor.getSlotTypeId (1, 0) == "comp" && processor.getSlotTypeId (2, 0) == "comp"
                   && near (processor.getBandHighHz (0), 150.0f),
               "preset: rack yapisi (3 bant x COMP, 150 Hz)");
        check (presets.getCurrentName() == "Multiband Glue" && ! presets.isModified(), "preset: ad + degisiklik yok");

        processor.setSlotParamValue (1, 0, 0, -30.0f);
        check (presets.isModified(), "preset: ayar degisince '*' (degisti)");

        // Geri al: önce ayar, sonra preset yüklemesi (tek adım) -> başlangıç rack'i.
        processor.undo();
        check (! presets.isModified(), "preset: ayar geri alininca degisiklik kalkti");
        processor.undo();
        check (processor.getNumBands() == 3 && processor.getNumSlots (0) == 0 && near (processor.getBandHighHz (0), 200.0f),
               "preset: yukleme tek UNDO ile geri alindi (bos 3 bant)");

        // Kullanıcı preseti: kaydet -> değiştir -> yükle.
        processor.addModule (0, "eq3");
        processor.setSlotParamValue (0, 0, 0, 4.5f);
        check (presets.save ("My Rack") && folder.getChildFile ("My Rack.phlypreset").existsAsFile(),
               "preset: kullanici preseti dosyaya yazildi");

        processor.removeSlot (0, 0);
        processor.addModule (2, "gain");
        check (presets.isModified(), "preset: kayittan sonra degisiklik algilandi");

        check (presets.loadByName ("My Rack") && processor.getNumSlots (0) == 1 && processor.getSlotTypeId (0, 0) == "eq3"
                   && near (processor.getSlotParamValue (0, 0, 0), 4.5f) && processor.getNumSlots (2) == 0,
               "preset: kullanici preseti geri yuklendi (EQ3 +4.5 dB)");
        check (presets.isCurrentUserPreset() && presets.getEntries().size() == 23, "preset: listede kullanici preseti");

        // Başka plugin'in dosyası reddedilir.
        folder.getChildFile ("Foreign.phlypreset").replaceWithText (
            "<PHLYPRESET plugin=\"PhlyEQ8\" version=\"1\" name=\"Foreign\"><PARAMETERS/></PHLYPRESET>");
        check (! presets.loadByName ("Foreign") && processor.getSlotTypeId (0, 0) == "eq3",
               "preset: baska plugin'in dosyasi reddedildi");

        // Önceki / sonraki (sarar).
        presets.loadByName ("Init (3 Bands)");
        presets.next();
        check (presets.getCurrentName() == "Multiband Glue", "preset: sonraki");
        presets.previous();
        presets.previous();
        check (presets.getCurrentName() == "My Rack", "preset: onceki (basa sarar -> son kullanici preseti)");

        // Ad proje kaydıyla taşınır.
        PhlyNestProcessor restored;
        loadState (restored, saveState (processor));
        check (restored.getPresetManager().getCurrentName() == "My Rack" && restored.getNumSlots (0) == 1,
               "preset: ad proje kaydiyla tasindi");

        check (presets.remove ("My Rack") && ! folder.getChildFile ("My Rack.phlypreset").existsAsFile()
                   && presets.getCurrentName().isEmpty(),
               "preset: kullanici preseti silindi");

        folder.deleteRecursively();
    }

    // --- 15) PhlyMotion preset round-trip -------------------------------------
    {
        using Presets = phly::core::PresetManager;

        const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("PhlyNestMotionPresetTest_"
                                               + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));

        PhlyNestProcessor processor;
        Presets presets ("PhlyNest", processor.presetCallbacks(), createNestFactoryPresets(), folder);

        processor.addModule (0, "gain");
        const int slotUid = processor.getSlotUid (0, 0);

        phly::core::ModulationState motion;
        motion.routes[0].sourceId = phly::core::macroSourceId (0);
        motion.routes[0].targetUid = slotUid;
        motion.routes[0].paramIndex = 0;
        motion.routes[0].depth = 0.25f;
        motion.numRoutes = 1;
        processor.setMotionState (motion);
        processor.getParameters()[0]->setValueNotifyingHost (0.42f);

        check (presets.save ("Motion Rack"), "motion preset: kaydedildi");

        const auto file = folder.getChildFile ("Motion Rack.phlypreset");
        const auto xml = juce::parseXML (file);
        const auto* root = xml != nullptr ? xml->getFirstChildElement() : nullptr;
        check (root != nullptr && root->hasTagName ("NEST")
                   && root->getChildByName ("RACK") != nullptr
                   && root->getChildByName ("MOTION") != nullptr
                   && root->getChildByName ("MACROS") != nullptr,
               "motion preset: NEST/RACK/MOTION/MACROS bicimi");

        processor.setMotionState (phly::core::ModulationState {});
        processor.getParameters()[0]->setValueNotifyingHost (0.0f);

        check (presets.loadByName ("Motion Rack"), "motion preset: yuklendi");
        check (processor.getMotionState().numRoutes == 1
                   && near (processor.getMotionState().routes[0].depth, 0.25f)
                   && near (processor.getParameters()[0]->getValue(), 0.42f),
               "motion preset: route + makro geri geldi");
        check (! presets.isModified(), "motion preset: yuklemeden sonra degisiklik yok");

        processor.undo();
        check (processor.getMotionState().numRoutes == 0,
               "motion preset: yukleme tek UNDO (route)");
        processor.redo();
        check (processor.getMotionState().numRoutes == 1,
               "motion preset: redo route'u geri getirdi");

        check (presets.loadByName ("Init (3 Bands)")
                   && processor.getMotionState().numRoutes == 0
                   && near (processor.getParameters()[0]->getValue(), 0.0f),
               "motion preset: eski RACK preseti motion'i temizledi");

        folder.deleteRecursively();
    }

    // --- 16) PhlyMotion route API'si (A4 arayüzünün kullandığı yollar) ------------------
    {
        PhlyNestProcessor processor;
        processor.addModule (0, "gain");      // knob: gain(0), toggle: invert(1), mute(2)
        processor.addModule (0, "filter");    // knob: cutoff(0), resonance(1), selector: mode(2)

        const int gainUid = processor.getSlotUid (0, 0);
        const int filterUid = processor.getSlotUid (0, 1);

        // Route yoksa sourceId 0 dönmeli. (ModulationRoute varsayılanı 1'dir;
        // "bulunamadı" değeri açıkça sıfırlanmazsa arayüz her knob'u modüle
        // edilmiş sanar — A4'te bu hata görsel kontrolde yakalandı.)
        check (processor.findModulationRoute (gainUid, 0, false).sourceId == 0,
               "motion: route yokken sourceId 0");
        check (processor.findModulationRoute (9999, 0, false).sourceId == 0,
               "motion: olmayan hedefte sourceId 0");

        // Knob hedefi kabul edilir.
        check (processor.addModulationRoute (1, gainUid, 0, 0.5f), "motion: LFO 1 -> GAIN kabul edildi");
        check (processor.getMotionState().numRoutes == 1, "motion: tek route");

        const auto route = processor.findModulationRoute (gainUid, 0, false);
        check (route.sourceId == 1 && near (route.depth, 0.5f), "motion: route okundu (LFO 1, %50)");

        // Toggle / selector hedefleri reddedilir.
        check (! processor.addModulationRoute (1, gainUid, 1, 0.5f), "motion: toggle hedefi reddedildi");
        check (! processor.addModulationRoute (1, filterUid, 2, 0.5f), "motion: selector hedefi reddedildi");
        check (processor.getMotionState().numRoutes == 1, "motion: reddedilenler eklenmedi");

        // Aynı kaynak + hedef: ikinci kez eklenmez, derinlik güncellenir.
        check (processor.addModulationRoute (1, gainUid, 0, -0.25f) && processor.getMotionState().numRoutes == 1,
               "motion: ayni route tekrar eklenmez");
        check (near (processor.findModulationRoute (gainUid, 0, false).depth, -0.25f),
               "motion: derinlik guncellendi");

        // Farklı kaynak aynı hedefe eklenebilir.
        check (processor.addModulationRoute (5, gainUid, 0, 0.4f) && processor.getMotionState().numRoutes == 2,
               "motion: ikinci kaynak ayni hedefe eklendi");

        // Bant kazancı route'u.
        const int bandUid = processor.getBandUid (1);
        check (processor.addBandGainRoute (6, bandUid, 0.3f) && processor.getMotionState().numRoutes == 3,
               "motion: bant kazanci route'u");
        check (processor.findModulationRoute (bandUid, -1, true).sourceId == 6, "motion: bant route'u okundu");

        // Geçersiz kaynak reddedilir.
        check (! processor.addModulationRoute (99, gainUid, 0, 0.5f), "motion: gecersiz kaynak reddedildi");

        // Hedeften tek kaynağı kaldır.
        check (processor.removeModulationRoutes (gainUid, 0, false, 1) && processor.getMotionState().numRoutes == 2,
               "motion: tek kaynak kaldirildi");
        check (processor.findModulationRoute (gainUid, 0, false).sourceId == 5, "motion: diger kaynak duruyor");

        // Hedefteki tüm route'ları kaldır.
        check (processor.removeModulationRoutes (gainUid, 0, false) && processor.getMotionState().numRoutes == 1,
               "motion: hedefteki tum route'lar kaldirildi");

        // Geri alma: route ekleme tek adımdır.
        processor.undo();
        check (processor.getMotionState().numRoutes == 2, "motion: kaldirma geri alindi");

        // Hepsini temizle + kaydet/yükle.
        processor.addModulationRoute (2, filterUid, 0, 0.6f);
        const auto before = processor.getMotionState().numRoutes;

        PhlyNestProcessor restored;
        loadState (restored, saveState (processor));
        check (restored.getMotionState().numRoutes == before
                   && restored.findModulationRoute (filterUid, 0, false).sourceId == 2,
               "motion: route'lar proje kaydiyla tasindi");

        processor.clearModulationRoutes();
        check (processor.getMotionState().numRoutes == 0, "motion: clear hepsini sildi");
        processor.undo();
        check (processor.getMotionState().numRoutes == before, "motion: clear geri alindi");
    }

    // --- Özet ------------------------------------------------------------------
    std::printf ("\n%d kontrol, %d basarisiz\n", checkCount, failCount);
    std::printf (failCount == 0 ? "SONUC: GECTI\n" : "SONUC: BASARISIZ\n");

    return failCount == 0 ? 0 : 1;
}
