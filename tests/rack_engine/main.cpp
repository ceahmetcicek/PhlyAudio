// ==============================================================================
// rack_engine_test — PhlyNest ses motorunun (RackEngine) başsız doğrulaması.
//
// Ne kanıtlar?
//   1) Boş zincir: örnek-örnek TAM passthrough.
//   2) Zincir kurma (kurudan) ve tüm yapı değişimleri (ekle/çıkar/sırala/
//      bypass): 20 ms crossfade sayesinde örnek-örnek sıçrama sınır altında
//      kalır ("tık yok" iddiasının ölçümü).
//   3) Art arda hızlı düzenlemeler: ara istekler birleşir; tık yine yok.
//   4) Canlı parametre değişikliği yapı geçişi TETİKLEMEDEN işler
//      (modüllerin kendi 20 ms yumuşatıcıları devrede).
//   5) Her aşamada NaN/sonsuz yok; beklenen kazançlar ölçülür.
//   6) Çok bant (v0.2): boş bantların toplamı düz (genlik korunur; crossover
//      noktaları dahil); bant mute/solo tıksız ve doğru; bant başına zincir
//      yalnızca kendi bandını etkiler; crossover canlı kaydırılır; bant
//      sayısı değişimi tıksız.
//   7) COMP (v0.3): statik eğri (eşik, oran, yumuşak diz); motor üzerinden
//      beklenen azaltım, gösterge okuması, makeup ve 1:1'e tıksız geçiş.
//   8) Bant çıkış kazancı (v0.5): yalnızca kendi bandını etkiler, tıksız,
//      yapı geçişi tetiklemez; tek bantta da çalışır.
//   9) EQ3 (v0.6): 0 dB'de örnek-örnek passthrough; raf/çan kazançları
//      hedef frekanslarda doğru; canlı kazanç değişimi tıksız.
//  10) EQ8 (v0.7): hepsi kapalıyken passthrough; çan / low cut / notch /
//      raf yanıtları; arayüz eğrisi formülü (magnitudeAt) ölçümle aynı;
//      bant açma ve tip değişimi tıksız.
//  11) EQ8 stereo modları (v0.3): Mid / Side / Left / Right yalnızca kendi
//      bileşenini işler; mono girişte Side etkisiz; mod değişimi tıksız.
//  12) DRIVE: drive 0'da düşük seviye şeffaf; Tube çift / Tape tek harmonik;
//      sert kırpmada çıkış sınırlı; 4x oversampling yansımayı bastırır;
//      mix 0 = kuru; karakter değişimi tıksız.
//  13) Modül kontratı: her modülün ParamIndex enum'ı tanım sırasıyla aynı.
//  14) DELAY: tekrar konumu/genliği, geri besleme, ping-pong, filtre, mix 0.
//  15) REVERB: kuyruk sönümü (RT60), kararlılık, stereo kuyruk, mix 0.
//  20) FLANGER: mix %0 şeffaflık, spread/mono uyum, geri besleme
//      polaritesi, taban gecikmenin tarak aralığını değiştirmesi, kararlılık.
//  21) GATE: range 0 dB şeffaflık, eşik altında kapanma, eşik üstünde açılma,
//      hold ile kısa düşüşlerin köprülenmesi, stereo bağlı algılama, yan
//      zincir yüksek geçirenin bas sızıntısını engellemesi, histerezis.
//  19) PHASER: mix %0 şeffaflık, spread ile kanal ayrışması, kademe
//      sayısının sesi değiştirmesi, modülasyon, %95 geri beslemede kararlılık.
//  18) CHORUS: mix %0 şeffaflık, spread ile kanal ayrışması, derinliğin
//      modülasyon üretmesi, ses sayısında seviye tutarlılığı, kararlılık.
//  17) CRUSH: varsayılanda şeffaflık, bit basamakları, örnek tutma oranı,
//      mix %0 = kuru, ton süzgeci, ağır ayarda kararlılık.
//  16) LIMITER: tavan garantisi (clean/warm/mono/stereo), şeffaflık,
//      kanal bağlılığı, gösterge, release toparlanması.
//  16) PhlyMotion envelope: bant seçimi split sonrası pre-chain girişi kullanır.
//
// Tık ölçütü: 440 Hz sinüsün (A=0.5, gain +12 dB sonrası A~1.99) doğal
// örnek-adımı en fazla ~0.12'dir. Crossfade'siz bir sıçrama ise ~1.4
// mertebesinde olurdu. Eşik bu yüzden 0.2 seçildi: doğal sinyali geçirir,
// tıkı yakalar.
// ==============================================================================

#include <cmath>
#include <set>
#include <cstdio>

#include <juce_audio_basics/juce_audio_basics.h>

#include "CompModule.h"
#include "FilterModule.h"
#include "GainModule.h"
#include "WidthModule.h"
#include "DelayModule.h"
#include "ReverbModule.h"
#include "DriveModule.h"
#include "ChorusModule.h"
#include "ModuleRandomizer.h"
#include "FlangerModule.h"
#include "GateModule.h"
#include "TransientModule.h"
#include "DeEsserModule.h"
#include "TapeModule.h"
#include "PitchModule.h"
#include "ConvolveModule.h"
#include "MeterModule.h"
#include "PhaserModule.h"
#include "CrushModule.h"
#include "LimiterModule.h"
#include "Eq3Module.h"
#include "Eq8Module.h"
#include "RackEngine.h"

namespace
{
constexpr double testSampleRate = 48000.0;
constexpr int    blockSize  = 512;
constexpr float  stepLimit  = 0.2f; // tık eşiği (bkz. dosya başı)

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

bool within (float value, float lo, float hi)
{
    return value >= lo && value <= hi;
}

//==============================================================================
/** Girdi sinyali: 440 Hz sinüs; iki kanal aynı (filtre/genişlik nötr kalır). */
struct SignalState
{
    double frequency = 440.0;
    double phase = 0.0;
    float lastSample[2] { 0.0f, 0.0f };

    void fill (juce::AudioBuffer<float>& buffer)
    {
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto value = 0.5f * (float) std::sin (phase);
            phase += juce::MathConstants<double>::twoPi * frequency / testSampleRate;

            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.getWritePointer (ch)[i] = value;
        }
    }

    /** Blok içi + bloklar arası en büyük örnek adımını ölçer (tık göstergesi). */
    float measureMaxStep (const juce::AudioBuffer<float>& buffer)
    {
        float result = 0.0f;

        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            const auto* data = buffer.getReadPointer (ch);
            float previous = lastSample[ch];

            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                result = juce::jmax (result, std::abs (data[i] - previous));
                previous = data[i];
            }

            lastSample[ch] = previous;
        }

        return result;
    }
};

struct RenderStats
{
    float maxStep  = 0.0f;
    float lastPeak = 0.0f;
    bool  finite   = true;
};

/** Belirtilen blok sayısınca çal ve ölç (8 blok ~85 ms: 20 ms fade rahat biter). */
RenderStats render (phly::core::RackEngine& engine, juce::AudioBuffer<float>& buffer,
                    SignalState& signal, int blocks)
{
    RenderStats stats;

    for (int b = 0; b < blocks; ++b)
    {
        signal.fill (buffer);
        engine.process (buffer);

        stats.maxStep  = juce::jmax (stats.maxStep, signal.measureMaxStep (buffer));
        stats.lastPeak = buffer.getMagnitude (0, buffer.getNumSamples());

        for (int ch = 0; ch < buffer.getNumChannels() && stats.finite; ++ch)
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                if (! std::isfinite (buffer.getReadPointer (ch)[i]))
                    stats.finite = false;
    }

    return stats;
}

phly::core::SlotRecipe makeRecipe (int uid, const juce::String& typeId,
                                 std::initializer_list<float> params,
                                 bool bypassed = false)
{
    phly::core::SlotRecipe recipe;
    recipe.uid      = uid;
    recipe.typeId   = typeId;
    recipe.bypassed = bypassed;
    recipe.paramValues.assign (params.begin(), params.end());
    return recipe;
}

phly::core::BandRecipe makeBand (int uid, float splitHz, std::vector<phly::core::SlotRecipe> slots = {},
                               bool solo = false, bool mute = false)
{
    phly::core::BandRecipe band;
    band.uid     = uid;
    band.splitHz = splitHz;
    band.solo    = solo;
    band.mute    = mute;
    band.slots   = std::move (slots);
    return band;
}
} // namespace

//==============================================================================
int main()
{
    using namespace phly::core;

    std::printf ("RackEngine testi basliyor (48 kHz, 512 ornek blok)\n\n");
    juce::AudioBuffer<float> buffer (2, blockSize);

    RackEngine engine;
    engine.prepare (testSampleRate, blockSize, 2);

    SignalState signal;

    // --- 1) Boş zincir: tam passthrough --------------------------------------
    {
        signal.fill (buffer);

        juce::AudioBuffer<float> reference;
        reference.makeCopyOf (buffer);

        engine.process (buffer);
        signal.measureMaxStep (buffer); // adım takibi sürekliliği

        bool exact = true;

        for (int ch = 0; ch < buffer.getNumChannels() && exact; ++ch)
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                if (buffer.getReadPointer (ch)[i] != reference.getReadPointer (ch)[i])
                    exact = false;

        check (exact, "bos zincir: ornek-ornek tam passthrough");
        check (! engine.isTransitionActive(), "bos zincirde gecis yok");
    }

    // --- 2) Zincir kur: gain +12 dB + filtre + genislik (kurudan fade) -------
    const auto gain12  = makeRecipe (1, "gain",   { 12.0f, 0.0f, 0.0f });
    const auto gain12b = makeRecipe (1, "gain",   { 12.0f, 0.0f, 0.0f }, true); // bypass'li
    const auto filter  = makeRecipe (2, "filter", { 20000.0f, 0.0f, 0.0f });
    const auto width   = makeRecipe (3, "width",  { 100.0f, 0.0f, 0.0f });

    engine.setRecipes ({ gain12, filter, width });
    check (engine.isTransitionActive(), "kurma yayinlandi (bekleyen gorunur)");

    auto stats = render (engine, buffer, signal, 10);
    check (stats.finite, "kurma: NaN/sonsuz yok");
    check (stats.maxStep < stepLimit, "kurma (kurudan): tiksiz");
    check (within (stats.lastPeak, 1.8f, 2.1f), "kurma: +12 dB kazanc ~x4");
    check (! engine.isTransitionActive(), "kurma: gecis tamamlandi");

    // --- 3) Hızlı art arda düzenleme: ara istek birleşir ---------------------
    // Bekleyen tüketilmeden iki istek: sonuncusu kazanır (gain kaldırıldı).
    engine.setRecipes ({ gain12, filter, width });
    engine.setRecipes ({ filter, width });

    stats = render (engine, buffer, signal, 10);
    check (stats.finite, "hizli duzenleme: NaN/sonsuz yok");
    check (stats.maxStep < stepLimit, "hizli duzenleme: tiksiz (birlesme)");
    check (within (stats.lastPeak, 0.45f, 0.55f), "hizli duzenleme: gain kalkti -> birlik");

    // --- 4) Sıralama değişimi ------------------------------------------------
    engine.setRecipes ({ filter, gain12, width });

    stats = render (engine, buffer, signal, 10);
    check (stats.maxStep < stepLimit, "siralama: tiksiz");
    check (within (stats.lastPeak, 1.8f, 2.1f), "siralama: kazanc korunuyor");

    // --- 5) Bypass aç/kapa ----------------------------------------------------
    engine.setRecipes ({ filter, gain12b, width });

    stats = render (engine, buffer, signal, 10);
    check (stats.maxStep < stepLimit, "bypass acma: tiksiz");
    check (within (stats.lastPeak, 0.45f, 0.55f), "bypass: gain devre disi");

    engine.setRecipes ({ filter, gain12, width });

    stats = render (engine, buffer, signal, 10);
    check (stats.maxStep < stepLimit, "bypass kapama: tiksiz");
    check (within (stats.lastPeak, 1.8f, 2.1f), "bypass kapandi: kazanc geri");

    // --- 6) Canlı parametre: yapı geçişi TETİKLEMEDEN, modül yumuşatır --------
    engine.setSlotParam (1, 0, 0.0f); // gain +12 -> 0 dB

    stats = render (engine, buffer, signal, 10);
    check (stats.maxStep < stepLimit, "canli param: tiksiz (modul yumusatmasi)");
    check (within (stats.lastPeak, 0.45f, 0.55f), "canli param: 0 dB -> birlik");

    engine.setSlotParam (1, 0, 12.0f); // geri +12 dB

    stats = render (engine, buffer, signal, 10);
    check (within (stats.lastPeak, 1.8f, 2.1f), "canli param: +12 dB geri");

    // --- 7) Tümünü kaldır: boş zincire dön ------------------------------------
    engine.setRecipes ({});

    stats = render (engine, buffer, signal, 10);
    check (stats.maxStep < stepLimit, "tumunu kaldir: tiksiz");
    check (within (stats.lastPeak, 0.45f, 0.55f), "bos zincir: kuru sinyal");

    // --- 8) Çok bant: boş bantların toplamı düz -------------------------------
    // 3 bant (200 Hz / 2 kHz). Linkwitz-Riley + allpass eşleme: genlik her
    // frekansta korunmalı (crossover noktalarında da).
    const auto low  = [] (std::vector<SlotRecipe> slots = {}, bool solo = false, bool mute = false)
                      { return makeBand (11, 200.0f, std::move (slots), solo, mute); };
    const auto mid  = [] (std::vector<SlotRecipe> slots = {}, bool solo = false, bool mute = false)
                      { return makeBand (12, 2000.0f, std::move (slots), solo, mute); };
    const auto high = [] (std::vector<SlotRecipe> slots = {}, bool solo = false, bool mute = false)
                      { return makeBand (13, 20000.0f, std::move (slots), solo, mute); };

    engine.setBands ({ low(), mid(), high() });

    stats = render (engine, buffer, signal, 10);
    check (stats.finite, "3 bant kurma: NaN/sonsuz yok");
    check (stats.maxStep < stepLimit, "3 bant kurma (1 -> 3): tiksiz");

    for (const double hz : { 60.0, 200.0, 440.0, 2000.0, 5000.0 })
    {
        signal.frequency = hz;
        stats = render (engine, buffer, signal, 20);
        check (stats.finite && within (stats.lastPeak, 0.46f, 0.53f),
               "3 bant duzluk: " + juce::String (hz, 0) + " Hz genlik korunuyor ("
                   + juce::String (stats.lastPeak, 3) + ")");
    }

    signal.frequency = 440.0;
    render (engine, buffer, signal, 10);

    // --- 9) Bant mute: 440 Hz orta bantta -----------------------------------
    engine.setBandSoloMute (12, false, true);

    stats = render (engine, buffer, signal, 10);
    check (stats.maxStep < stepLimit, "bant mute: tiksiz");
    check (stats.lastPeak < 0.04f, "bant mute: orta bant sessiz ("
                                       + juce::String (stats.lastPeak, 3) + ")");
    check (! engine.isTransitionActive(), "bant mute: yapi gecisi tetiklenmedi");

    engine.setBandSoloMute (12, false, false);

    stats = render (engine, buffer, signal, 10);
    check (stats.maxStep < stepLimit, "bant mute kapama: tiksiz");
    check (within (stats.lastPeak, 0.46f, 0.53f), "bant mute kapandi: sinyal geri");

    // --- 10) Bant solo: yalnızca alçak bant (< 200 Hz) duyulur --------------
    engine.setBandSoloMute (11, true, false);

    stats = render (engine, buffer, signal, 10);
    check (stats.maxStep < stepLimit, "bant solo: tiksiz");
    check (stats.lastPeak < 0.06f, "bant solo (alcak): 440 Hz bastirildi ("
                                       + juce::String (stats.lastPeak, 3) + ")");

    engine.setBandSoloMute (11, false, false);

    stats = render (engine, buffer, signal, 10);
    check (within (stats.lastPeak, 0.46f, 0.53f), "bant solo kapandi: sinyal geri");

    // --- 11) Bant başına zincir: +12 dB yalnızca orta bantta -----------------
    const auto midGain = makeRecipe (21, "gain", { 12.0f, 0.0f, 0.0f });

    engine.setBands ({ low(), mid ({ midGain }), high() });

    stats = render (engine, buffer, signal, 12);
    check (stats.maxStep < stepLimit, "orta banda gain: tiksiz");
    check (within (stats.lastPeak, 1.7f, 2.1f), "orta banda gain: 440 Hz ~x4 ("
                                                    + juce::String (stats.lastPeak, 3) + ")");

    signal.frequency = 60.0;
    stats = render (engine, buffer, signal, 20);
    check (within (stats.lastPeak, 0.46f, 0.56f), "orta banda gain: 60 Hz etkilenmiyor ("
                                                      + juce::String (stats.lastPeak, 3) + ")");

    signal.frequency = 440.0;
    render (engine, buffer, signal, 10);

    // --- 12) Crossover canlı kaydırma: 200 Hz -> 1 kHz ------------------------
    // 440 Hz artık alçak bantta (gain'siz) kalır: kazanç birliğe döner.
    engine.setBandSplit (11, 1000.0f);

    stats = render (engine, buffer, signal, 12);
    check (stats.finite, "crossover kaydirma: NaN/sonsuz yok");
    check (stats.maxStep < stepLimit, "crossover kaydirma: tiksiz");
    check (! engine.isTransitionActive(), "crossover kaydirma: yapi gecisi tetiklenmedi");
    check (within (stats.lastPeak, 0.46f, 0.56f), "crossover kaydirma: 440 Hz alcak bantta ("
                                                      + juce::String (stats.lastPeak, 3) + ")");

    // --- 13) Bant sayısı değişimi: 3 -> 1 (tek bant, gain'li) ---------------
    engine.setBands ({ makeBand (11, 1000.0f, { midGain }) });

    stats = render (engine, buffer, signal, 10);
    check (stats.maxStep < stepLimit, "3 -> 1 bant: tiksiz");
    check (within (stats.lastPeak, 1.8f, 2.1f), "3 -> 1 bant: tek zincir +12 dB");

    // --- 14) COMP modülü (v0.3) -------------------------------------------------
    // Statik eğri: -6 dB tepe, eşik -18 dB, 4:1 -> 12 dB aşımın 3/4'ü = -9 dB.
    {
        using phly::core::CompModule;

        check (std::abs (CompModule::computeGainDb (-6.0f, -18.0f, 4.0f) + 9.0f) < 0.01f,
               "comp egri: -6 dB, esik -18, 4:1 -> -9 dB");
        check (CompModule::computeGainDb (-30.0f, -18.0f, 4.0f) == 0.0f, "comp egri: esik alti dokunulmaz");
        check (CompModule::computeGainDb (-6.0f, -18.0f, 1.0f) == 0.0f, "comp egri: 1:1 sikistirma yok");

        // Diz (6 dB): eşikte tam yarım dizin azaltımı; dizin altında sıfır.
        check (std::abs (CompModule::computeGainDb (-18.0f, -18.0f, 4.0f) + 0.5625f) < 0.01f,
               "comp egri: esikte yumusak diz (-0.56 dB)");
        check (CompModule::computeGainDb (-21.5f, -18.0f, 4.0f) == 0.0f, "comp egri: diz altinda sifir");
    }

    // Motor üzerinden: 440 Hz, tepe 0.5 (-6 dB); eşik -18, 4:1 -> ~-15 dB çıkış.
    // Tepe algılayıcı sinüs döngüsü içinde az da olsa nefes alır: geniş tolerans.
    const auto comp = makeRecipe (31, "comp", { -18.0f, 4.0f, 10.0f, 100.0f, 0.0f });

    engine.setRecipes ({ comp });

    stats = render (engine, buffer, signal, 30);
    check (stats.finite, "comp: NaN/sonsuz yok");
    check (stats.maxStep < stepLimit, "comp kurma: tiksiz");
    check (within (stats.lastPeak, 0.15f, 0.24f), "comp: -6 dB tepe -> ~-15 dB ("
                                                      + juce::String (stats.lastPeak, 3) + ")");

    const auto reduction = engine.getSlotGainReduction (31);
    check (within (reduction, 7.0f, 10.0f), "comp gostergesi: ~9 dB azaltim ("
                                                + juce::String (reduction, 2) + " dB)");

    engine.setSlotParam (31, 4, 9.0f); // makeup +9 dB

    stats = render (engine, buffer, signal, 20);
    check (stats.maxStep < stepLimit, "comp makeup: tiksiz");
    check (within (stats.lastPeak, 0.42f, 0.66f), "comp makeup +9 dB: seviye geri ("
                                                      + juce::String (stats.lastPeak, 3) + ")");

    engine.setSlotParam (31, 1, 1.0f); // ratio 1:1
    engine.setSlotParam (31, 4, 0.0f); // makeup 0

    // Azaltım release (100 ms) ile üstel söner: ~6 zaman sabiti bekle.
    stats = render (engine, buffer, signal, 60);
    check (stats.maxStep < stepLimit, "comp 1:1'e gecis: tiksiz");
    check (within (stats.lastPeak, 0.48f, 0.52f), "comp 1:1: sinyal degismez");
    check (engine.getSlotGainReduction (31) < 0.05f, "comp 1:1: gosterge sifir");

    // --- 15) Bant çıkış kazancı -------------------------------------------------
    // 3 bant (200 Hz / 2 kHz), 440 Hz orta bantta.
    signal.frequency = 440.0;
    engine.setBands ({ makeBand (41, 200.0f), makeBand (42, 2000.0f), makeBand (43, 20000.0f) });
    render (engine, buffer, signal, 12);

    engine.setBandGain (42, -6.0f);

    stats = render (engine, buffer, signal, 10);
    check (stats.maxStep < stepLimit, "bant kazanci: tiksiz");
    check (! engine.isTransitionActive(), "bant kazanci: yapi gecisi tetiklenmedi");
    check (within (stats.lastPeak, 0.23f, 0.29f), "bant kazanci: orta bant -6 dB -> 440 Hz ~0.25 ("
                                                      + juce::String (stats.lastPeak, 3) + ")");

    signal.frequency = 60.0;
    stats = render (engine, buffer, signal, 20);
    check (within (stats.lastPeak, 0.46f, 0.56f), "bant kazanci: 60 Hz (alcak bant) etkilenmiyor ("
                                                      + juce::String (stats.lastPeak, 3) + ")");

    // Tek bant: kazanç tüm sinyale uygulanır; 0 dB'e dönünce tam birlik.
    signal.frequency = 440.0;
    engine.setBands ({ makeBand (44, 1000.0f) });
    render (engine, buffer, signal, 10);

    engine.setBandGain (44, 6.0f);
    stats = render (engine, buffer, signal, 10);
    check (within (stats.lastPeak, 0.95f, 1.05f), "bant kazanci: tek bant +6 dB ~x2 ("
                                                      + juce::String (stats.lastPeak, 3) + ")");

    engine.setBandGain (44, 0.0f);
    stats = render (engine, buffer, signal, 10);
    check (stats.maxStep < stepLimit && within (stats.lastPeak, 0.49f, 0.51f),
           "bant kazanci: 0 dB'e tiksiz donus");

    // --- 16) EQ3 modülü ------------------------------------------------------------
    // 16a) Varsayılan (tüm kazançlar 0 dB): örnek-örnek passthrough.
    {
        phly::core::Eq3Module eq;
        eq.prepare (testSampleRate, blockSize);

        juce::AudioBuffer<float> audio (2, blockSize);
        SignalState probe;
        probe.fill (audio);

        juce::AudioBuffer<float> reference;
        reference.makeCopyOf (audio);
        eq.process (audio);

        bool exact = true;

        for (int ch = 0; ch < 2 && exact; ++ch)
            for (int i = 0; i < blockSize; ++i)
                if (audio.getSample (ch, i) != reference.getSample (ch, i))
                    exact = false;

        check (exact, "eq3: 0 dB'de ornek-ornek passthrough");
    }

    // 16b) Motor üzerinden yanıtlar: parametre sırası
    //      { low, mid, high, lowfreq, midfreq, highfreq }.
    auto eqPeakDb = [&] (std::initializer_list<float> params, double hz)
    {
        engine.setRecipes ({ makeRecipe (51, "eq3", params) });
        signal.frequency = hz;
        const auto peak = render (engine, buffer, signal, 24).lastPeak;
        return juce::Decibels::gainToDecibels (peak / 0.5f);
    };

    auto dbText = [] (float db) { return " (" + juce::String (db, 2) + " dB)"; };

    // Çan: merkezde tam kazanç (Simper çanı merkezde A^2 = hedef dB).
    auto db = eqPeakDb ({ 0.0f, -12.0f, 0.0f, 120.0f, 1000.0f, 8000.0f }, 1000.0);
    check (std::abs (db + 12.0f) < 0.4f, "eq3 can: 1 kHz'de -12 dB" + dbText (db));

    // Çan geniş ama sınırlı: 3.3 oktav uzakta (100 Hz) etkisi küçük.
    db = eqPeakDb ({ 0.0f, 6.0f, 0.0f, 120.0f, 1000.0f, 8000.0f }, 100.0);
    check (std::abs (db) < 1.0f, "eq3 can: 100 Hz'e etkisi kucuk" + dbText (db));

    // Alçak raf: köşenin çok altında (25 Hz, köşe 120 Hz) neredeyse tam kazanç.
    db = eqPeakDb ({ 12.0f, 0.0f, 0.0f, 120.0f, 1000.0f, 8000.0f }, 25.0);
    check (db > 10.5f && db < 12.3f, "eq3 alcak raf: 25 Hz'de ~+12 dB" + dbText (db));

    // Alçak raf köşede yarı kazanç (+6 dB), tizde dokunulmaz.
    db = eqPeakDb ({ 12.0f, 0.0f, 0.0f, 120.0f, 1000.0f, 8000.0f }, 120.0);
    check (db > 5.0f && db < 7.0f, "eq3 alcak raf: koseda ~+6 dB" + dbText (db));

    db = eqPeakDb ({ 12.0f, 0.0f, 0.0f, 120.0f, 1000.0f, 8000.0f }, 5000.0);
    check (std::abs (db) < 0.3f, "eq3 alcak raf: 5 kHz'e dokunmaz" + dbText (db));

    // Yüksek raf: köşenin çok üstünde (16 kHz, köşe 2 kHz) ~tam kazanç.
    db = eqPeakDb ({ 0.0f, 0.0f, -12.0f, 120.0f, 1000.0f, 2000.0f }, 16000.0);
    check (db < -10.5f && db > -12.3f, "eq3 yuksek raf: 16 kHz'de ~-12 dB" + dbText (db));

    // Canlı kazanç değişimi (440 Hz, çan +12 dB @ 440): tıksız.
    signal.frequency = 440.0;
    engine.setRecipes ({ makeRecipe (52, "eq3", { 0.0f, 0.0f, 0.0f, 120.0f, 440.0f, 8000.0f }) });
    render (engine, buffer, signal, 10);
    engine.setSlotParam (52, 1, 12.0f);

    stats = render (engine, buffer, signal, 12);
    check (stats.finite && stats.maxStep < stepLimit, "eq3 canli kazanc: tiksiz");
    check (within (stats.lastPeak, 1.85f, 2.05f), "eq3 canli kazanc: 440 Hz +12 dB ~x4 ("
                                                      + juce::String (stats.lastPeak, 3) + ")");

    // Canlı frekans kaydırma (çan 440 -> 4 kHz): tıksız; 440 Hz birliğe yaklaşır.
    engine.setSlotParam (52, 4, 4000.0f);
    stats = render (engine, buffer, signal, 12);
    check (stats.finite && stats.maxStep < stepLimit, "eq3 canli frekans: tiksiz");

    // --- 17) EQ8 modülü ------------------------------------------------------------
    {
        using phly::core::Eq8Module;

        // 17a) Varsayılan: tüm bantlar kapalı -> örnek-örnek passthrough.
        Eq8Module eq;
        eq.prepare (testSampleRate, blockSize);

        juce::AudioBuffer<float> audio (2, blockSize);
        SignalState probe;
        probe.fill (audio);

        juce::AudioBuffer<float> reference;
        reference.makeCopyOf (audio);
        eq.process (audio);

        bool exact = true;

        for (int ch = 0; ch < 2 && exact; ++ch)
            for (int i = 0; i < blockSize; ++i)
                if (audio.getSample (ch, i) != reference.getSample (ch, i))
                    exact = false;

        check (exact, "eq8: hepsi kapaliyken ornek-ornek passthrough");
    }

    // 17b) Tek bant (bant 3) ayarlı EQ8 tarifi + ölçüm yardımcısı.
    auto eq8Recipe = [] (int uid, bool on, int type, float freq, float gain, float q, int slope = 0)
    {
        using phly::core::Eq8Module;
        std::vector<float> values;

        for (const auto& param : Eq8Module::getStaticType().params)
            values.push_back (param.defaultValue);

        values[(size_t) Eq8Module::paramIndex (2, Eq8Module::bandOn)]   = on ? 1.0f : 0.0f;
        values[(size_t) Eq8Module::paramIndex (2, Eq8Module::bandType)] = (float) type;
        values[(size_t) Eq8Module::paramIndex (2, Eq8Module::bandFreq)] = freq;
        values[(size_t) Eq8Module::paramIndex (2, Eq8Module::bandGain)] = gain;
        values[(size_t) Eq8Module::paramIndex (2, Eq8Module::bandQ)]    = q;
        values[(size_t) Eq8Module::slopeParamIndex (2)]                 = (float) slope;

        phly::core::SlotRecipe recipe;
        recipe.uid = uid;
        recipe.typeId = "eq8";
        recipe.paramValues = values;
        return recipe;
    };

    auto eq8Db = [&] (const phly::core::SlotRecipe& recipe, double hz)
    {
        engine.setRecipes ({ recipe });
        signal.frequency = hz;
        const auto peak = render (engine, buffer, signal, 24).lastPeak;
        return juce::Decibels::gainToDecibels (peak / 0.5f, -120.0f);
    };

    auto curveDb = [] (int type, float freq, float gain, float q, double hz)
    {
        const auto c = phly::eq_dsp::makeCoefficients (phly::core::Eq8Module::shapeFor (type),
                                                       freq, gain, q, testSampleRate);
        return (float) juce::Decibels::gainToDecibels (phly::eq_dsp::magnitudeAt (c, hz, testSampleRate), -120.0);
    };

    using E8 = phly::core::Eq8Module;

    auto measured = eq8Db (eq8Recipe (61, true, E8::bell, 1000.0f, 9.0f, 1.0f), 1000.0);
    check (std::abs (measured - 9.0f) < 0.3f, "eq8 can: 1 kHz'de +9 dB" + dbText (measured));

    measured = eq8Db (eq8Recipe (61, true, E8::lowCut, 200.0f, 0.0f, 0.7071f), 200.0);
    check (std::abs (measured + 3.01f) < 0.3f, "eq8 low cut (Q 0.707): koseda -3 dB" + dbText (measured));

    measured = eq8Db (eq8Recipe (61, true, E8::lowCut, 200.0f, 0.0f, 0.7071f), 50.0);
    check (measured < -21.0f && measured > -27.0f, "eq8 low cut: 2 oktav altta ~-24 dB (12 dB/oct)" + dbText (measured));

    measured = eq8Db (eq8Recipe (61, true, E8::notch, 1000.0f, 0.0f, 2.0f), 1000.0);
    check (measured < -30.0f, "eq8 notch: merkezde derin" + dbText (measured));

    // Not: 16 kHz = fs/3 -> sinüs hep aynı 3 noktada örneklenir, blok tepesi
    // gerçek genliği ~1.2 dB'e kadar eksik okur. 15 kHz (16 faz) güvenilir.
    measured = eq8Db (eq8Recipe (61, true, E8::highShelf, 4000.0f, -6.0f, 0.71f), 15000.0);
    check (measured < -5.0f && measured > -6.3f, "eq8 yuksek raf: 15 kHz'de ~-6 dB" + dbText (measured));

    // Arayüz eğrisi = ölçüm: aynı katsayılardan analitik genlik.
    struct CurveCase { int type; float freq, gain, q; double hz; };
    const CurveCase cases[] { { E8::bell, 800.0f, -7.5f, 2.5f, 650.0 },
                              { E8::lowShelf, 150.0f, 6.0f, 0.71f, 90.0 },
                              { E8::highCut, 3000.0f, 0.0f, 1.5f, 4000.0 },
                              { E8::lowCut, 120.0f, 0.0f, 2.0f, 110.0 } };
    float worst = 0.0f;

    for (const auto& c : cases)
    {
        const auto expected = curveDb (c.type, c.freq, c.gain, c.q, c.hz);
        const auto got = eq8Db (eq8Recipe (62, true, c.type, c.freq, c.gain, c.q), c.hz);
        worst = juce::jmax (worst, std::abs (expected - got));
    }

    check (worst < 0.25f, "eq8 egri formulu olcumle ayni (en kotu fark "
                              + juce::String (worst, 3) + " dB)");

    // Kesme eğimleri (v0.2): 24 / 48 dB/oct, Q 0.707 = Butterworth.
    measured = eq8Db (eq8Recipe (64, true, E8::lowCut, 400.0f, 0.0f, 0.7071f, E8::slope24), 400.0);
    check (std::abs (measured + 3.01f) < 0.3f, "eq8 low cut 24 dB: koseda -3 dB" + dbText (measured));

    measured = eq8Db (eq8Recipe (64, true, E8::lowCut, 400.0f, 0.0f, 0.7071f, E8::slope24), 200.0);
    check (measured < -22.0f && measured > -26.0f, "eq8 low cut 24 dB: 1 oktav altta ~-24 dB" + dbText (measured));

    measured = eq8Db (eq8Recipe (64, true, E8::lowCut, 400.0f, 0.0f, 0.7071f, E8::slope48), 400.0);
    check (std::abs (measured + 3.01f) < 0.3f, "eq8 low cut 48 dB: koseda -3 dB" + dbText (measured));

    measured = eq8Db (eq8Recipe (64, true, E8::lowCut, 400.0f, 0.0f, 0.7071f, E8::slope48), 200.0);
    check (measured < -45.0f && measured > -51.0f, "eq8 low cut 48 dB: 1 oktav altta ~-48 dB" + dbText (measured));

    measured = eq8Db (eq8Recipe (64, true, E8::highCut, 2000.0f, 0.0f, 0.7071f, E8::slope48), 4000.0);
    check (measured < -45.0f && measured > -51.0f, "eq8 high cut 48 dB: 1 oktav ustte ~-48 dB" + dbText (measured));

    // Kademeli eğri formülü = ölçüm (rezonanslı 24 ve 48 dB).
    {
        struct SlopeCase { int type; float freq, q; int slope; double hz; };
        const SlopeCase slopeCases[] { { E8::lowCut, 300.0f, 2.0f, E8::slope24, 330.0 },
                                       { E8::highCut, 1500.0f, 1.2f, E8::slope48, 1300.0 } };
        float slopeWorst = 0.0f;

        for (const auto& c : slopeCases)
        {
            const auto cascade = phly::eq_dsp::makeCascade (E8::shapeFor (c.type), c.freq, 0.0f, c.q, testSampleRate, c.slope);
            const auto expected = (float) juce::Decibels::gainToDecibels (phly::eq_dsp::magnitudeAt (cascade, c.hz, testSampleRate), -120.0);
            const auto got = eq8Db (eq8Recipe (65, true, c.type, c.freq, 0.0f, c.q, c.slope), c.hz);
            slopeWorst = juce::jmax (slopeWorst, std::abs (expected - got));
        }

        check (slopeWorst < 0.3f, "eq8 kademeli egri formulu olcumle ayni (en kotu fark "
                                      + juce::String (slopeWorst, 3) + " dB)");
    }

    // Eğim değişimi çalarken (12 -> 48, 440 Hz low cut @ 300): tıksız.
    signal.frequency = 440.0;
    engine.setRecipes ({ eq8Recipe (66, true, E8::lowCut, 300.0f, 0.0f, 0.7071f, E8::slope12) });
    render (engine, buffer, signal, 10);
    engine.setSlotParam (66, E8::slopeParamIndex (2), (float) E8::slope48);

    stats = render (engine, buffer, signal, 16);
    check (stats.finite && stats.maxStep < stepLimit, "eq8 egim degisimi: tiksiz");

    // --- EQ8 stereo modları (modül düzeyi; L/R ayrı sinyal gerekir) -----------
    {
        using phly::core::Eq8Module;

        // Bant 3: çan +12 dB @ 440 Hz, Q 1; stereo modu = mode. Dönen: son
        // bloğun L / R tepe değerleri (440 Hz, L = a·sin, R = b·sin).
        auto stereoPeaks = [] (int mode, float leftAmp, float rightAmp, int channels = 2)
        {
            Eq8Module eq;
            eq.setParam (Eq8Module::paramIndex (2, Eq8Module::bandOn), 1.0f);
            eq.setParam (Eq8Module::paramIndex (2, Eq8Module::bandType), (float) Eq8Module::bell);
            eq.setParam (Eq8Module::paramIndex (2, Eq8Module::bandFreq), 440.0f);
            eq.setParam (Eq8Module::paramIndex (2, Eq8Module::bandGain), 12.0f);
            eq.setParam (Eq8Module::paramIndex (2, Eq8Module::bandQ), 1.0f);
            eq.setParam (Eq8Module::stereoParamIndex (2), (float) mode);
            eq.prepare (testSampleRate, blockSize);

            juce::AudioBuffer<float> audio (channels, blockSize);
            double phase = 0.0;

            for (int b = 0; b < 30; ++b)
            {
                for (int i = 0; i < blockSize; ++i)
                {
                    const auto s = (float) std::sin (phase);
                    phase += juce::MathConstants<double>::twoPi * 440.0 / testSampleRate;
                    audio.setSample (0, i, leftAmp * s);

                    if (channels > 1)
                        audio.setSample (1, i, rightAmp * s);
                }

                eq.process (audio);
            }

            return std::make_pair (audio.getMagnitude (0, 0, blockSize),
                                   channels > 1 ? audio.getMagnitude (1, 0, blockSize) : 0.0f);
        };

        auto boosted = [] (float peak) { return peak > 1.85f && peak < 2.05f; };   // 0.5 x ~4
        auto untouched = [] (float peak) { return peak > 0.49f && peak < 0.51f; };

        auto p = stereoPeaks (Eq8Module::stereo, 0.5f, 0.5f);
        check (boosted (p.first) && boosted (p.second), "eq8 stereo modu: her iki kanal +12 dB");

        p = stereoPeaks (Eq8Module::mid, 0.5f, 0.5f);
        check (boosted (p.first) && boosted (p.second), "eq8 mid: saf mid sinyal (L = R) +12 dB");

        p = stereoPeaks (Eq8Module::side, 0.5f, 0.5f);
        check (untouched (p.first) && untouched (p.second), "eq8 side: saf mid sinyale dokunmaz");

        p = stereoPeaks (Eq8Module::side, 0.5f, -0.5f);
        check (boosted (p.first) && boosted (p.second), "eq8 side: saf side sinyal (L = -R) +12 dB");

        p = stereoPeaks (Eq8Module::mid, 0.5f, -0.5f);
        check (untouched (p.first) && untouched (p.second), "eq8 mid: saf side sinyale dokunmaz");

        p = stereoPeaks (Eq8Module::left, 0.5f, 0.5f);
        check (boosted (p.first) && untouched (p.second), "eq8 left: yalnizca sol kanal");

        p = stereoPeaks (Eq8Module::right, 0.5f, 0.5f);
        check (untouched (p.first) && boosted (p.second), "eq8 right: yalnizca sag kanal");

        p = stereoPeaks (Eq8Module::side, 0.5f, 0.0f, 1);
        check (untouched (p.first), "eq8 side (mono giris): etkisiz");

        p = stereoPeaks (Eq8Module::mid, 0.5f, 0.0f, 1);
        check (boosted (p.first), "eq8 mid (mono giris): mono kanali isler");
    }

    // Mod değişimi çalarken (Stereo -> Side, L = R sinyal): tıksız; Side'da
    // saf mid sinyal etkilenmez -> +12 dB'den birliğe iner.
    signal.frequency = 440.0;
    engine.setRecipes ({ eq8Recipe (67, true, E8::bell, 440.0f, 12.0f, 1.0f) });
    render (engine, buffer, signal, 10);
    engine.setSlotParam (67, E8::stereoParamIndex (2), (float) E8::side);

    stats = render (engine, buffer, signal, 16);
    check (stats.finite && stats.maxStep < stepLimit, "eq8 stereo modu degisimi: tiksiz");
    check (within (stats.lastPeak, 0.49f, 0.51f), "eq8 stereo -> side: mid sinyal birlige dondu ("
                                                      + juce::String (stats.lastPeak, 3) + ")");

    // Bant açma (kapalı -> açık, +12 dB çan @ 440): tıksız.
    signal.frequency = 440.0;
    engine.setRecipes ({ eq8Recipe (63, false, E8::bell, 440.0f, 12.0f, 1.0f) });
    render (engine, buffer, signal, 10);
    engine.setSlotParam (63, E8::paramIndex (2, E8::bandOn), 1.0f);

    stats = render (engine, buffer, signal, 12);
    check (stats.finite && stats.maxStep < stepLimit, "eq8 bant acma: tiksiz");
    check (within (stats.lastPeak, 1.85f, 2.05f), "eq8 bant acma: +12 dB (~x4) ("
                                                      + juce::String (stats.lastPeak, 3) + ")");

    // Tip değişimi (çan +12 -> notch @ 440): kuruya in, değiştir, geri gel — tıksız.
    engine.setSlotParam (63, E8::paramIndex (2, E8::bandType), (float) E8::notch);

    stats = render (engine, buffer, signal, 16);
    check (stats.finite && stats.maxStep < stepLimit, "eq8 tip degisimi: tiksiz");
    check (stats.lastPeak < 0.05f, "eq8 tip degisimi: notch @ 440 sinyali bastirdi ("
                                       + juce::String (stats.lastPeak, 3) + ")");

    // --- 18) DRIVE modülü (satürasyon) ----------------------------------------------
    {
        using phly::core::DriveModule;

        // Goertzel: tek frekansın genliği (sinüs genliği cinsinden).
        auto toneAmplitude = [] (const float* data, int count, double hz)
        {
            const auto w = juce::MathConstants<double>::twoPi * hz / testSampleRate;
            const auto coeff = 2.0 * std::cos (w);
            double s1 = 0.0, s2 = 0.0;

            for (int i = 0; i < count; ++i)
            {
                const auto s0 = (double) data[i] + coeff * s1 - s2;
                s2 = s1;
                s1 = s0;
            }

            const auto power = s1 * s1 + s2 * s2 - coeff * s1 * s2;
            return (float) (2.0 * std::sqrt (juce::jmax (0.0, power)) / count);
        };

        // Modülü sinüsle çalıştır; son 4096 örneği (mono) döndür.
        auto runDrive = [] (std::initializer_list<std::pair<int, float>> settings, double hz, float amplitude)
        {
            DriveModule drive;

            for (const auto& [index, value] : settings)
                drive.setParam (index, value);

            drive.prepare (testSampleRate, 512);

            juce::AudioBuffer<float> audio (2, 512);
            std::vector<float> tail;
            double phase = 0.0;

            for (int b = 0; b < 40; ++b)
            {
                for (int i = 0; i < 512; ++i)
                {
                    const auto s = amplitude * (float) std::sin (phase);
                    phase += juce::MathConstants<double>::twoPi * hz / testSampleRate;
                    audio.setSample (0, i, s);
                    audio.setSample (1, i, s);
                }

                drive.process (audio);

                if (b >= 32)
                    tail.insert (tail.end(), audio.getReadPointer (0), audio.getReadPointer (0) + 512);
            }

            return tail;
        };

        using D = DriveModule;

        // Ölçüm frekansları 4096 örneklik pencereye TAM oturur (bin = 48000/4096
        // Hz): dikdörtgen pencerede temel frekansın yan lobları harmonik
        // binlerine sızmaz (sızıntı -40…-55 dB olur ve ölçümü bozar).
        auto bin = [] (int k) { return (double) k * testSampleRate / 4096.0; };

        // Şeffaflık: drive 0 dB, -30 dBFS sinüs, Tape -> kazanç ~1, harmonik yok.
        auto out = runDrive ({ { D::drive, 0.0f }, { D::character, (float) D::tape } }, bin (86), 0.0316f);
        auto fundamental = toneAmplitude (out.data(), (int) out.size(), bin (86));
        check (std::abs (juce::Decibels::gainToDecibels (fundamental / 0.0316f)) < 0.2f,
               "drive: 0 dB'de dusuk seviye seffaf (kazanc " + juce::String (juce::Decibels::gainToDecibels (fundamental / 0.0316f), 2) + " dB)");

        // Tube: çift harmonik (2.) belirgin; Tape: 3. harmonik baskın, 2. yok.
        out = runDrive ({ { D::drive, 12.0f }, { D::character, (float) D::tube } }, bin (43), 0.5f);
        fundamental = toneAmplitude (out.data(), (int) out.size(), bin (43));
        auto second = toneAmplitude (out.data(), (int) out.size(), bin (86));
        check (second / fundamental > 0.03f, "drive tube: 2. harmonik belirgin ("
                                                 + juce::String (juce::Decibels::gainToDecibels (second / fundamental), 1) + " dB)");

        out = runDrive ({ { D::drive, 12.0f }, { D::character, (float) D::tape } }, bin (43), 0.5f);
        fundamental = toneAmplitude (out.data(), (int) out.size(), bin (43));
        second = toneAmplitude (out.data(), (int) out.size(), bin (86));
        auto third = toneAmplitude (out.data(), (int) out.size(), bin (129));
        check (third / fundamental > 0.03f && second / fundamental < 0.003f,
               "drive tape: simetrik (3. harmonik " + juce::String (juce::Decibels::gainToDecibels (third / fundamental), 1)
                   + " dB, 2. " + juce::String (juce::Decibels::gainToDecibels (second / fundamental), 1) + " dB)");

        // Hard + 24 dB: çıkış sınırlı (tavan ~1.0).
        out = runDrive ({ { D::drive, 24.0f }, { D::character, (float) D::hard } }, 200.0, 0.5f);
        float peak = 0.0f;
        for (const auto v : out) peak = juce::jmax (peak, std::abs (v));
        check (peak < 1.12f, "drive hard 24 dB: cikis sinirli (tepe " + juce::String (peak, 3) + ")");

        // Oversampling: 7 kHz sert kırpmada 3. harmonik (21 kHz) gerçek; 5.
        // harmonik (35 kHz) 48 kHz'de 13 kHz'e yansır -> güçlü bastırılmalı.
        // (bin 598 = 7007.8 Hz; 5. harmonik 35039 Hz -> 48000 - 35039 = 12961 Hz = bin 1106)
        out = runDrive ({ { D::drive, 24.0f }, { D::character, (float) D::hard } }, bin (598), 0.5f);
        fundamental = toneAmplitude (out.data(), (int) out.size(), bin (598));
        const auto alias = toneAmplitude (out.data(), (int) out.size(), bin (1106));
        check (juce::Decibels::gainToDecibels (alias / fundamental) < -30.0f,
               "drive: 4x oversampling yansimayi bastirdi (13 kHz alias "
                   + juce::String (juce::Decibels::gainToDecibels (alias / fundamental), 1) + " dB)");

        // Mix 0: kuru sinyal (oversampling filtrelerinden geçse de genlik aynı).
        out = runDrive ({ { D::drive, 24.0f }, { D::character, (float) D::hard }, { D::mix, 0.0f } }, bin (86), 0.5f);
        fundamental = toneAmplitude (out.data(), (int) out.size(), bin (86));
        third = toneAmplitude (out.data(), (int) out.size(), bin (258));
        check (std::abs (juce::Decibels::gainToDecibels (fundamental / 0.5f)) < 0.1f && third / fundamental < 0.001f,
               "drive mix 0: kuru sinyal aynen (kazanc " + juce::String (juce::Decibels::gainToDecibels (fundamental / 0.5f), 2)
                   + " dB, 3. harmonik " + juce::String (juce::Decibels::gainToDecibels (third / fundamental), 1) + " dB)");
    }

    // Karakter değişimi çalarken (Tube -> Hard): tıksız.
    {
        signal.frequency = 440.0;
        phly::core::SlotRecipe driveRecipe;
        driveRecipe.uid = 71;
        driveRecipe.typeId = "drive";
        driveRecipe.paramValues = { 6.0f, 0.0f, 0.0f, 100.0f, 0.0f };

        engine.setRecipes ({ driveRecipe });
        render (engine, buffer, signal, 10);
        engine.setSlotParam (71, phly::core::DriveModule::character, (float) phly::core::DriveModule::hard);

        stats = render (engine, buffer, signal, 12);
        check (stats.finite && stats.maxStep < 0.35f, "drive karakter degisimi: tiksiz (en buyuk adim "
                                                          + juce::String (stats.maxStep, 3) + ")");
    }

    // --- 19) Modül kontratı: enum sırası = tanım sırası -----------------------------
    // Her modülün ParamIndex enum'ı, ModuleType.params sırasıyla BİREBİR
    // eşleşmeli: aksi hâlde DSP yanlış parametreyi okur (PhlyDelay'de bir
    // kez oldu; görsel kontrolde yakalandı, bu test kalıcı koruma).
    {
        auto expectOrder = [] (const phly::core::ModuleType& type, std::vector<const char*> ids)
        {
            if ((int) type.params.size() != (int) ids.size())
                return false;

            for (int i = 0; i < (int) ids.size(); ++i)
                if (type.params[(size_t) i].id != juce::String (ids[(size_t) i]))
                    return false;

            return true;
        };

        using namespace phly::core;

        check (expectOrder (GainModule::getStaticType(), { "gain", "invert", "mute" }), "kontrat: GAIN param sirasi");
        check (expectOrder (WidthModule::getStaticType(), { "width", "mono", "swap" }), "kontrat: WIDTH param sirasi");
        check (expectOrder (FilterModule::getStaticType(), { "cutoff", "resonance", "mode" }), "kontrat: FILTER param sirasi");
        check (expectOrder (CompModule::getStaticType(), { "threshold", "ratio", "attack", "release", "makeup" }),
               "kontrat: COMP param sirasi");
        check (expectOrder (Eq3Module::getStaticType(), { "low", "mid", "high", "lowfreq", "midfreq", "highfreq" }),
               "kontrat: EQ3 param sirasi");
        check (expectOrder (DriveModule::getStaticType(), { "drive", "character", "tone", "mix", "output" }),
               "kontrat: DRIVE param sirasi");
        check (expectOrder (DelayModule::getStaticType(), { "time", "feedback", "mix", "lowcut", "highcut", "pingpong" }),
               "kontrat: DELAY param sirasi");
        check (expectOrder (TransientModule::getStaticType(), { "attack", "sustain", "sensitivity", "output" }),
               "kontrat: TRANSIENT param sirasi");
        check (expectOrder (DeEsserModule::getStaticType(),
                            { "frequency", "threshold", "range", "attack", "release", "output", "listen" }),
               "kontrat: DE-ESSER param sirasi");
        check (expectOrder (TapeModule::getStaticType(), { "drive", "tone", "wow", "flutter", "mix", "output" }),
               "kontrat: TAPE param sirasi");
        check (expectOrder (PitchModule::getStaticType(), { "semitones", "cents", "window", "tone", "mix", "output" }),
               "kontrat: PITCH param sirasi");
        check (expectOrder (ConvolveModule::getStaticType(),
                            { "mix", "predelay", "lowcut", "highcut", "width", "output" }),
               "kontrat: CONVOLVE param sirasi");
        check (expectOrder (MeterModule::getStaticType(), { "target" }),
               "kontrat: METER param sirasi");

        // EQ8: indeks yardımcıları (paramIndex / slopeParamIndex / stereoParamIndex)
        // gerçek kimliklerle eşleşmeli.
        const auto& eq8 = Eq8Module::getStaticType();
        bool eq8Ok = (int) eq8.params.size() == Eq8Module::outputParam + 1 + 2 * Eq8Module::numBands;

        for (int b = 0; b < Eq8Module::numBands && eq8Ok; ++b)
        {
            const auto prefix = "b" + juce::String (b + 1);
            eq8Ok = eq8.params[(size_t) Eq8Module::paramIndex (b, Eq8Module::bandOn)].id == prefix + "on"
                    && eq8.params[(size_t) Eq8Module::paramIndex (b, Eq8Module::bandQ)].id == prefix + "q"
                    && eq8.params[(size_t) Eq8Module::slopeParamIndex (b)].id == prefix + "slope"
                    && eq8.params[(size_t) Eq8Module::stereoParamIndex (b)].id == prefix + "stereo";
        }

        check (eq8Ok && eq8.params[(size_t) Eq8Module::outputParam].id == "output", "kontrat: EQ8 indeks yardimcilari");

        // Tüm kayıtlı türler: kimlikler benzersiz ve boş değil.
        bool idsOk = true;

        for (const auto& type : allModuleTypes())
        {
            juce::StringArray seen;

            for (const auto& param : type.params)
                idsOk = idsOk && param.id.isNotEmpty() && ! seen.contains (param.id) && (seen.add (param.id), true);
        }

        check (idsOk, "kontrat: tum modullerde parametre kimlikleri benzersiz");
    }

    // --- 20) DELAY modülü -------------------------------------------------------------
    {
        using phly::core::DelayModule;

        // Kısa 1 kHz patlaması (10 ms) gönder; tekrarların konumunu ve tepe
        // genliğini ölç. Darbe (impulse) yerine bant içi bir ton kullanılır:
        // geri besleme döngüsündeki filtreler geniş bantlı bir darbeyi yayıp
        // tepesini düşürür, ton ise bandın ortasında düz geçer.
        constexpr int burstSamples = 480; // 10 ms @ 48 kHz
        constexpr double burstHz = 1000.0;

        auto runDelay = [burstSamples, burstHz] (std::initializer_list<std::pair<int, float>> settings, int totalSamples)
        {
            DelayModule delay;

            for (const auto& [index, value] : settings)
                delay.setParam (index, value);

            delay.prepare (testSampleRate, 512);

            juce::AudioBuffer<float> audio (2, 512);
            std::vector<float> left, right;
            int written = 0;

            for (int b = 0; b * 512 < totalSamples; ++b)
            {
                audio.clear();

                // Patlama yalnızca SOL kanala (ping-pong yönünü görmek için).
                for (int i = 0; i < 512; ++i, ++written)
                    if (written < burstSamples)
                        audio.setSample (0, i, (float) std::sin (juce::MathConstants<double>::twoPi
                                                                 * burstHz * written / testSampleRate));

                delay.process (audio);
                left.insert (left.end(), audio.getReadPointer (0), audio.getReadPointer (0) + 512);
                right.insert (right.end(), audio.getReadPointer (1), audio.getReadPointer (1) + 512);
            }

            return std::make_pair (left, right);
        };

        // Bir pencerede en büyük tepe (|x|) ve konumu.
        auto peakIn = [] (const std::vector<float>& data, int from, int to)
        {
            float best = 0.0f;
            int at = -1;

            for (int i = juce::jmax (0, from); i < juce::jmin ((int) data.size(), to); ++i)
                if (std::abs (data[(size_t) i]) > best)
                {
                    best = std::abs (data[(size_t) i]);
                    at = i;
                }

            return std::make_pair (best, at);
        };

        using D = DelayModule;
        const int delayMs = 100;
        const int delaySamples = juce::roundToInt (testSampleRate * delayMs / 1000.0);

        // Mix %100, geri besleme %50: tekrarlar 100 ms aralıklı, her turda yarı.
        auto [left, right] = runDelay ({ { D::time, (float) delayMs }, { D::feedback, 50.0f },
                                         { D::mix, 100.0f } }, 3 * delaySamples + 1024);

        auto first = peakIn (left, delaySamples - 8, delaySamples + burstSamples);
        auto second = peakIn (left, 2 * delaySamples - 8, 2 * delaySamples + burstSamples);

        check (first.second >= 0 && first.second >= delaySamples - 2,
               "delay: ilk tekrar 100 ms sonra basliyor (" + juce::String (first.second) + " ornek)");
        check (first.first > 0.95f && first.first < 1.05f,
               "delay: ilk tekrar tam genlik (" + juce::String (first.first, 3) + ")");
        check (second.first > 0.45f && second.first < 0.55f,
               "delay: ikinci tekrar yari genlik (geri besleme %50) (" + juce::String (second.first, 3) + ")");
        check (peakIn (right, 0, 3 * delaySamples).first < 0.001f, "delay: ping-pong kapali, sag kanal sessiz");

        // Ping-pong: SOL'a giren darbe, ilk tekrarda solda; geri besleme
        // karşı kanala gider -> ikinci tekrar SAĞ kanalda.
        auto [ppLeft, ppRight] = runDelay ({ { D::time, (float) delayMs }, { D::feedback, 60.0f },
                                             { D::mix, 100.0f }, { D::pingPong, 1.0f } }, 3 * delaySamples + 1024);

        const auto ppFirstLeft = peakIn (ppLeft, delaySamples - 8, delaySamples + burstSamples).first;
        const auto ppSecondRight = peakIn (ppRight, 2 * delaySamples - 8, 2 * delaySamples + burstSamples).first;
        const auto ppSecondLeft = peakIn (ppLeft, 2 * delaySamples - 8, 2 * delaySamples + burstSamples).first;

        check (ppFirstLeft > 0.95f, "delay ping-pong: ilk tekrar solda");
        check (ppSecondRight > 0.4f && ppSecondLeft < 0.05f,
               "delay ping-pong: ikinci tekrar saga sekti (sag " + juce::String (ppSecondRight, 3)
                   + ", sol " + juce::String (ppSecondLeft, 3) + ")");

        // Geri besleme filtresi: high cut 1 kHz, tekrarlar koyulaşır (tepe düşer).
        auto [dark, darkRight] = runDelay ({ { D::time, (float) delayMs }, { D::feedback, 70.0f },
                                             { D::mix, 100.0f }, { D::highCut, 1000.0f } }, 3 * delaySamples + 1024);
        juce::ignoreUnused (darkRight);

        const auto darkFirst = peakIn (dark, delaySamples - 32, delaySamples + burstSamples).first;
        const auto darkSecond = peakIn (dark, 2 * delaySamples - 32, 2 * delaySamples + burstSamples).first;
        check (darkSecond < darkFirst * 0.7f, "delay: geri besleme filtresi tekrarlari sonumluyor ("
                                                  + juce::String (darkFirst, 3) + " -> " + juce::String (darkSecond, 3) + ")");

        // Mix 0: kuru sinyal aynen (gecikme duyulmaz).
        auto [dryLeft, dryRight] = runDelay ({ { D::time, (float) delayMs }, { D::feedback, 80.0f },
                                               { D::mix, 0.0f } }, 3 * delaySamples);
        juce::ignoreUnused (dryRight);
        check (peakIn (dryLeft, 0, burstSamples).first > 0.95f
                   && peakIn (dryLeft, burstSamples + 16, 3 * delaySamples).first < 0.0001f,
               "delay mix 0: yalnizca kuru sinyal");
    }

    // --- 21) REVERB modülü ------------------------------------------------------------
    {
        using phly::core::ReverbModule;
        using R = ReverbModule;

        // Darbe gönder, kuyruğu topla; 20 ms'lik pencerelerin RMS'i döner.
        auto runReverb = [] (std::initializer_list<std::pair<int, float>> settings, double seconds)
        {
            ReverbModule verb;

            for (const auto& [index, value] : settings)
                verb.setParam (index, value);

            verb.prepare (testSampleRate, 512);

            juce::AudioBuffer<float> audio (2, 512);
            std::vector<float> left, right;
            const int totalSamples = (int) (seconds * testSampleRate);

            for (int b = 0; b * 512 < totalSamples; ++b)
            {
                audio.clear();

                if (b == 0)
                {
                    audio.setSample (0, 0, 1.0f);
                    audio.setSample (1, 0, 1.0f);
                }

                verb.process (audio);
                left.insert (left.end(), audio.getReadPointer (0), audio.getReadPointer (0) + 512);
                right.insert (right.end(), audio.getReadPointer (1), audio.getReadPointer (1) + 512);
            }

            return std::make_pair (left, right);
        };

        auto rmsOver = [] (const std::vector<float>& data, double fromSeconds, double windowSeconds)
        {
            const int from = (int) (fromSeconds * testSampleRate);
            const int count = (int) (windowSeconds * testSampleRate);
            double sum = 0.0;
            int used = 0;

            for (int i = from; i < juce::jmin ((int) data.size(), from + count); ++i, ++used)
                sum += (double) data[(size_t) i] * data[(size_t) i];

            return used > 0 ? (float) std::sqrt (sum / used) : 0.0f;
        };

        // Kuyruk var ve sönüyor; NaN/sonsuz yok.
        auto [left, right] = runReverb ({ { R::decay, 2.0f }, { R::mix, 100.0f }, { R::size, 60.0f } }, 3.0);

        bool finite = true;
        float maxPeak = 0.0f;

        for (const auto v : left)
        {
            finite = finite && std::isfinite (v);
            maxPeak = juce::jmax (maxPeak, std::abs (v));
        }

        check (finite && maxPeak < 4.0f, "reverb: NaN/sonsuz yok, patlama yok (tepe "
                                             + juce::String (maxPeak, 6) + ")");

        const auto early = rmsOver (left, 0.1, 0.1);
        const auto late = rmsOver (left, 1.5, 0.1);
        const auto veryLate = rmsOver (left, 2.8, 0.1);

        check (early > 0.001f, "reverb: kuyruk var (0.1 s RMS " + juce::String (early, 7) + ")");
        check (late < early && veryLate < late, "reverb: kuyruk sonuyor");

        // RT60: 2 s decay'de 1.5 s'de yaklaşık -45 dB (-30 dB/s).
        const auto decayDb = juce::Decibels::gainToDecibels (late / early);
        check (decayDb < -25.0f && decayDb > -60.0f,
               "reverb: 2 s decay'de 1.4 s sonra ~-42 dB (" + juce::String (decayDb, 1) + " dB)");

        // Kısa decay daha hızlı söner.
        auto [shortTail, shortRight] = runReverb ({ { R::decay, 0.5f }, { R::mix, 100.0f } }, 2.0);
        juce::ignoreUnused (shortRight);
        const auto shortLate = rmsOver (shortTail, 1.5, 0.1);
        check (shortLate < late * 0.5f, "reverb: kisa decay daha hizli sonuyor");

        // Stereo: mono girişe rağmen sol ve sağ kuyruk farklı (FDN dağılımı).
        float difference = 0.0f;

        for (size_t i = 4800; i < juce::jmin (left.size(), (size_t) 48000); ++i)
            difference = juce::jmax (difference, std::abs (left[i] - right[i]));

        check (difference > 0.0005f, "reverb: stereo kuyruk (sol/sag farki " + juce::String (difference, 7) + ")");

        // Mix 0: kuru sinyal aynen (darbe 1.0, sonrası sessiz).
        auto [dry, dryRight] = runReverb ({ { R::decay, 5.0f }, { R::mix, 0.0f } }, 0.5);
        juce::ignoreUnused (dryRight);
        float afterPeak = 0.0f;

        for (size_t i = 8; i < dry.size(); ++i)
            afterPeak = juce::jmax (afterPeak, std::abs (dry[i]));

        check (std::abs (dry[0] - 1.0f) < 0.0001f && afterPeak < 0.0001f, "reverb mix 0: yalnizca kuru sinyal");

        // Uzun decay + büyük oda: 20 s'de bile kararlı (kazanç < 1).
        auto [huge, hugeRight] = runReverb ({ { R::decay, 20.0f }, { R::size, 100.0f }, { R::mix, 100.0f } }, 4.0);
        juce::ignoreUnused (hugeRight);
        const auto hugeEarly = rmsOver (huge, 0.2, 0.2);
        const auto hugeLate = rmsOver (huge, 3.6, 0.2);
        check (hugeLate < hugeEarly, "reverb: 20 s decay'de bile kararli (kuyruk buyumuyor)");
    }

    // --- 22) PhlyMotion A2: modül parametresi + bant kazancı ---------------------
    {
        using phly::core::ModulationState;

        auto close = [] (float a, float b, float tolerance = 0.02f)
        {
            return std::abs (a - b) <= tolerance;
        };

        auto gainModule = phly::core::createModule ("gain");
        check (gainModule != nullptr, "motion: gain modulu olusturuldu");

        if (gainModule != nullptr)
        {
            gainModule->setParam (phly::core::GainModule::gain, 0.0f);
            gainModule->prepare (testSampleRate, blockSize);

            const float base = gainModule->getBaseParam (phly::core::GainModule::gain);
            gainModule->setModulationOffsetNormalized (phly::core::GainModule::gain, 0.2f);
            const float effective = gainModule->getParam (phly::core::GainModule::gain);

            check (close (base, 0.0f), "motion: taban deger degismeden kalir");
            check (effective > base, "motion: normalize ofset gain'i yukseltir");

            gainModule->clearModulationOffsets();
            check (close (gainModule->getParam (phly::core::GainModule::gain), base),
                   "motion: ofset temizlenince tabana doner");
        }

        RackEngine motionEngine;
        motionEngine.prepare (testSampleRate, blockSize, 2);
        motionEngine.setTransport (120.0, 0.0, false);
        motionEngine.setRecipes ({ makeRecipe (1, "gain", { 0.0f, 0.0f, 0.0f }) });

        juce::AudioBuffer<float> motionBuffer (2, blockSize);
        SignalState motionSignal;
        motionSignal.frequency = 440.0;

        const float dryPeak = render (motionEngine, motionBuffer, motionSignal, 30).lastPeak;
        check (close (dryPeak, 0.5f), "motion: taban gain tepe ~0.5");

        ModulationState state;
        state.routes[0].sourceId = phly::core::macroSourceId (0);
        state.routes[0].targetUid = 1;
        state.routes[0].paramIndex = phly::core::GainModule::gain;
        state.routes[0].depth = 0.2f;
        state.numRoutes = 1;

        motionEngine.getModulationEngine().setMacroValue (0, 1.0f);
        motionEngine.setModulationState (state);

        const float boostedPeak = render (motionEngine, motionBuffer, motionSignal, 30).lastPeak;
        check (boostedPeak > dryPeak * 1.2f,
               "motion: makro -> gain route kazanci yukseltir ("
                   + juce::String (boostedPeak, 3) + ")");

        motionEngine.setModulationState (ModulationState {});
        const float restoredPeak = render (motionEngine, motionBuffer, motionSignal, 40).lastPeak;
        check (close (restoredPeak, dryPeak),
               "motion: route silinince gain tabana doner ("
                   + juce::String (restoredPeak, 3) + ")");

        // Aynı hedefe iki route: ofsetler toplanır, hedef listesi tekilleşir.
        ModulationState singleState;
        singleState.routes[0].sourceId = phly::core::macroSourceId (0);
        singleState.routes[0].targetUid = 1;
        singleState.routes[0].paramIndex = phly::core::GainModule::gain;
        singleState.routes[0].depth = 0.1f;
        singleState.numRoutes = 1;

        motionEngine.getModulationEngine().setMacroValue (0, 1.0f);
        motionEngine.getModulationEngine().setMacroValue (1, 1.0f);
        motionEngine.setModulationState (singleState);
        const float singleRoutePeak = render (motionEngine, motionBuffer, motionSignal, 30).lastPeak;

        ModulationState summedState = singleState;
        summedState.routes[1].sourceId = phly::core::macroSourceId (1);
        summedState.routes[1].targetUid = 1;
        summedState.routes[1].paramIndex = phly::core::GainModule::gain;
        summedState.routes[1].depth = 0.1f;
        summedState.numRoutes = 2;

        motionEngine.setModulationState (summedState);
        const float summedPeak = render (motionEngine, motionBuffer, motionSignal, 30).lastPeak;
        check (summedPeak > singleRoutePeak * 1.05f,
               "motion: ayni hedefe iki route toplanir ("
                   + juce::String (summedPeak, 3) + ")");

        motionEngine.setModulationState (ModulationState {});
        const float sumClearedPeak = render (motionEngine, motionBuffer, motionSignal, 40).lastPeak;
        check (close (sumClearedPeak, dryPeak),
               "motion: toplu route silinince tekrar tabana doner");

        RackEngine bandEngine;
        bandEngine.prepare (testSampleRate, blockSize, 2);
        bandEngine.setTransport (120.0, 0.0, false);
        bandEngine.setRecipes ({ makeRecipe (1, "gain", { 0.0f, 0.0f, 0.0f }) });

        const float bandDry = render (bandEngine, motionBuffer, motionSignal, 30).lastPeak;

        ModulationState bandState;
        bandState.routes[0].sourceId = phly::core::macroSourceId (0);
        bandState.routes[0].targetUid = 1;
        bandState.routes[0].targetIsBandGain = true;
        bandState.routes[0].paramIndex = -1;
        bandState.routes[0].depth = -0.2f;
        bandState.numRoutes = 1;

        bandEngine.getModulationEngine().setMacroValue (0, 1.0f);
        bandEngine.setModulationState (bandState);

        const float bandQuiet = render (bandEngine, motionBuffer, motionSignal, 30).lastPeak;
        check (bandQuiet < bandDry * 0.5f,
               "motion: negatif band gain route seviyeyi dusurur ("
                   + juce::String (bandQuiet, 3) + ")");

        bandEngine.setModulationState (ModulationState {});
        const float bandRestored = render (bandEngine, motionBuffer, motionSignal, 40).lastPeak;
        check (close (bandRestored, bandDry),
               "motion: band gain route silinince tabana doner");
    }

    // --- 23) PhlyMotion envelope: bant girişi (split sonrası) -----------------
    {
        using phly::core::ModulationState;

        RackEngine envelopeEngine;
        envelopeEngine.prepare (testSampleRate, blockSize, 2);
        envelopeEngine.setTransport (120.0, 0.0, false);
        envelopeEngine.setBands ({ makeBand (1, 1000.0f), makeBand (2, 16000.0f) });

        ModulationState envelopeState;
        envelopeState.envelope.bandUid = 2; // yüksek bant
        envelopeState.envelope.attackMs = 1.0f;
        envelopeState.envelope.releaseMs = 100.0f;
        envelopeState.envelope.sensitivityDb = 0.0f;
        envelopeState.envelope.gain = 1.0f;
        envelopeEngine.setModulationState (envelopeState);

        juce::AudioBuffer<float> envelopeBuffer (2, blockSize);
        SignalState lowSignal;
        lowSignal.frequency = 200.0;

        render (envelopeEngine, envelopeBuffer, lowSignal, 45);
        const float lowBandLevel = envelopeEngine.getModulationEngine().getSourceValue (5);

        SignalState highSignal;
        highSignal.frequency = 5000.0;

        render (envelopeEngine, envelopeBuffer, highSignal, 45);
        const float highBandLevel = envelopeEngine.getModulationEngine().getSourceValue (5);

        check (highBandLevel > 0.1f,
               "motion: secili banttaki yuksek sinyal envelope'u besler ("
                   + juce::String (highBandLevel, 3) + ")");
        check (highBandLevel > lowBandLevel * 2.0f,
               "motion: envelope baska bandin sinyalini dinlemez ("
                   + juce::String (lowBandLevel, 3) + " / "
                   + juce::String (highBandLevel, 3) + ")");

        // Global mod: rack girişi; düşük frekans da envelope'u besler.
        envelopeState.envelope.bandUid = 0;
        envelopeEngine.setModulationState (envelopeState);
        SignalState lowGlobal;
        lowGlobal.frequency = 200.0;

        render (envelopeEngine, envelopeBuffer, lowGlobal, 45);
        const float globalLevel = envelopeEngine.getModulationEngine().getSourceValue (5);

        check (globalLevel > 0.1f,
               "motion: global envelope rack girisini dinler ("
                   + juce::String (globalLevel, 3) + ")");
    }

    // --- 22) LIMITER modülü -----------------------------------------------------------
    {
        using phly::core::LimiterModule;
        using L = LimiterModule;

        // Sinyali limiter'dan geçir; son bloğun tepe ve RMS'ini döndür.
        auto runLimiter = [] (std::initializer_list<std::pair<int, float>> settings,
                              double hz, float amplitude, int channels = 2, float rightScale = 1.0f)
        {
            LimiterModule limiter;

            for (const auto& [index, value] : settings)
                limiter.setParam (index, value);

            limiter.prepare (testSampleRate, 512);

            juce::AudioBuffer<float> audio (channels, 512);
            double phase = 0.0;
            float peakLeft = 0.0f, peakRight = 0.0f;

            for (int b = 0; b < 40; ++b)
            {
                for (int i = 0; i < 512; ++i)
                {
                    const auto value = amplitude * (float) std::sin (phase);
                    phase += juce::MathConstants<double>::twoPi * hz / testSampleRate;
                    audio.setSample (0, i, value);

                    if (channels > 1)
                        audio.setSample (1, i, value * rightScale);
                }

                limiter.process (audio);

                if (b >= 30) // zarf oturduktan sonra ölç
                {
                    peakLeft = juce::jmax (peakLeft, audio.getMagnitude (0, 0, 512));

                    if (channels > 1)
                        peakRight = juce::jmax (peakRight, audio.getMagnitude (1, 0, 512));
                }
            }

            return std::make_pair (peakLeft, peakRight);
        };

        const auto ceilingDb = -1.0f;
        const auto ceilingLinear = juce::Decibels::decibelsToGain (ceilingDb);

        // 1) Tavan garantisi: +24 dB giriş kazancıyla bile aşım yok.
        auto peaks = runLimiter ({ { L::input, 24.0f }, { L::ceiling, ceilingDb } }, 220.0, 0.9f);
        check (peaks.first <= ceilingLinear * 1.001f,
               "limiter: +24 dB giriste bile tavan asilmadi (" + juce::String (peaks.first, 4)
                   + " <= " + juce::String (ceilingLinear, 4) + ")");

        // 2) Tavan altındaki sinyal dokunulmaz (şeffaflık).
        peaks = runLimiter ({ { L::input, 0.0f }, { L::ceiling, 0.0f } }, 440.0, 0.25f);
        check (std::abs (juce::Decibels::gainToDecibels (peaks.first / 0.25f)) < 0.05f,
               "limiter: tavan altinda seffaf (" + juce::String (peaks.first, 4) + ")");

        // 3) Kanallar bağlı: sağ kanal yarım genlikte, oran korunur
        //    (limiter her iki kanala aynı kazancı uygular).
        peaks = runLimiter ({ { L::input, 12.0f }, { L::ceiling, ceilingDb } }, 220.0, 0.9f, 2, 0.5f);
        const auto ratio = peaks.second / juce::jmax (1.0e-6f, peaks.first);
        check (std::abs (ratio - 0.5f) < 0.02f,
               "limiter: kanallar bagli, stereo oran korundu (" + juce::String (ratio, 3) + ")");
        check (peaks.first <= ceilingLinear * 1.001f, "limiter: stereo tavan asilmadi");

        // 4) Warm karakteri de tavanı aşmaz (yumuşak doyum).
        peaks = runLimiter ({ { L::input, 18.0f }, { L::ceiling, ceilingDb },
                              { L::character, (float) L::warm } }, 220.0, 0.9f);
        check (peaks.first <= ceilingLinear * 1.001f && peaks.first > ceilingLinear * 0.9f,
               "limiter warm: tavana ulasti, asmadi (" + juce::String (peaks.first, 4)
                   + " / " + juce::String (ceilingLinear, 4) + ")");

        // 5) Gösterge: 12 dB fazla sürülen sinyalde azaltım ~11 dB
        //    (tavan -1 dB; 0.9 -> +12 dB = ~x3.6, tavana inmek için ~11 dB).
        {
            LimiterModule limiter;
            limiter.setParam (L::input, 12.0f);
            limiter.setParam (L::ceiling, ceilingDb);
            limiter.prepare (testSampleRate, 512);

            juce::AudioBuffer<float> audio (2, 512);
            double phase = 0.0;

            for (int b = 0; b < 20; ++b)
            {
                for (int i = 0; i < 512; ++i)
                {
                    const auto value = 0.9f * (float) std::sin (phase);
                    phase += juce::MathConstants<double>::twoPi * 220.0 / testSampleRate;
                    audio.setSample (0, i, value);
                    audio.setSample (1, i, value);
                }

                limiter.process (audio);
            }

            const auto limiterReduction = limiter.getGainReductionDb();
            check (limiterReduction > 9.0f && limiterReduction < 13.0f,
                   "limiter gostergesi: ~11 dB azaltim (" + juce::String (limiterReduction, 2) + " dB)");
        }

        // 6) Release: sessizliğe düşünce kazanç 1'e döner (sonraki sinyal
        //    tam seviyede geçer).
        {
            LimiterModule limiter;
            limiter.setParam (L::input, 12.0f);
            limiter.setParam (L::ceiling, 0.0f);
            limiter.setParam (L::release, 20.0f);
            limiter.prepare (testSampleRate, 512);

            juce::AudioBuffer<float> audio (2, 512);
            double phase = 0.0;

            // Yüksek sinyal: kazanç iner.
            for (int b = 0; b < 10; ++b)
            {
                for (int i = 0; i < 512; ++i)
                {
                    const auto value = 0.9f * (float) std::sin (phase);
                    phase += juce::MathConstants<double>::twoPi * 220.0 / testSampleRate;
                    audio.setSample (0, i, value);
                    audio.setSample (1, i, value);
                }

                limiter.process (audio);
            }

            check (limiter.getGainReductionDb() > 5.0f, "limiter release: once azaltim var");

            // Sessizlik: 200 ms (release 20 ms) -> kazanç toparlanır.
            for (int b = 0; b < 20; ++b)
            {
                audio.clear();
                limiter.process (audio);
            }

            check (limiter.getGainReductionDb() < 0.1f, "limiter release: sessizlikte kazanc dondu ("
                                                            + juce::String (limiter.getGainReductionDb(), 3) + " dB)");
        }

        // 7) Mono giriş: tavan yine garanti.
        peaks = runLimiter ({ { L::input, 18.0f }, { L::ceiling, ceilingDb } }, 330.0, 0.8f, 1);
        check (peaks.first <= ceilingLinear * 1.001f, "limiter: mono giriste tavan asilmadi");
    }

    // --- 23) CRUSH modülü -------------------------------------------------------
    {
        using C = phly::core::CrushModule;

        constexpr double rate = 48000.0;
        constexpr int block = 512;

        // Verilen ayarlarla bir sinüs isler, cikisi dondurur.
        const auto run = [&] (std::initializer_list<std::pair<int, float>> params,
                              double frequency, float amplitude, int blocks)
        {
            C crush;

            for (const auto& [index, value] : params)
                crush.setParam (index, value);

            crush.prepare (rate, block);

            juce::AudioBuffer<float> buffer (2, block);
            std::vector<float> output;
            double phase = 0.0;
            const auto increment = juce::MathConstants<double>::twoPi * frequency / rate;

            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < block; ++i)
                {
                    const auto sample = amplitude * (float) std::sin (phase);
                    phase += increment;

                    for (int channel = 0; channel < 2; ++channel)
                        buffer.setSample (channel, i, sample);
                }

                crush.process (buffer);

                if (b == blocks - 1)
                    for (int i = 0; i < block; ++i)
                        output.push_back (buffer.getSample (0, i));
            }

            return output;
        };

        // 1) Varsayilan (16 bit, tam hiz, ton acik): sinyale DOKUNMAZ.
        {
            const auto crushed = run ({}, 440.0, 0.5f, 4);

            double phase = 0.0;
            const auto increment = juce::MathConstants<double>::twoPi * 440.0 / rate;
            phase += increment * 3 * block; // son blogun basi

            float maxDifference = 0.0f;

            for (size_t i = 0; i < crushed.size(); ++i)
            {
                const auto expected = 0.5f * (float) std::sin (phase);
                phase += increment;
                maxDifference = juce::jmax (maxDifference, std::abs (crushed[i] - expected));
            }

            check (maxDifference < 1.0e-6f,
                   "crush: varsayilan ayarda seffaf (fark " + juce::String (maxDifference, 8) + ")");
        }

        // 2) 3 bit: cikis az sayida ayrik basamaga duser.
        {
            const auto crushed = run ({ { C::bits, 3.0f } }, 220.0, 0.8f, 4);

            std::set<int> levels;

            for (const auto sample : crushed)
                levels.insert (juce::roundToInt (sample * 1000.0f));

            check ((int) levels.size() <= 10,
                   "crush: 3 bit -> az sayida basamak (" + juce::String ((int) levels.size()) + ")");
            check ((int) levels.size() > 1, "crush: 3 bit sinyali yok etmiyor");
        }

        // 3) Ornekleme hizi dusurme: cikis basamakli (ardisik ayni degerler).
        {
            const auto crushed = run ({ { C::rate, 6000.0f } }, 220.0, 0.6f, 4);

            int repeats = 0;

            for (size_t i = 1; i < crushed.size(); ++i)
                if (crushed[i] == crushed[i - 1])
                    ++repeats;

            // 48 kHz -> 6 kHz: her 8 ornekten 7'si tekrar olmali.
            const auto ratio = (double) repeats / (double) (crushed.size() - 1);
            check (ratio > 0.8 && ratio < 0.95,
                   "crush: 6 kHz tutma -> ornerklerin ~%87'si tekrar ("
                       + juce::String (ratio * 100.0, 1) + " %)");
        }

        // 4) Mix 0: kuru sinyal birebir gecer (efekt acikken bile).
        {
            const auto crushed = run ({ { C::bits, 2.0f }, { C::rate, 1000.0f },
                                        { C::mix, 0.0f } }, 440.0, 0.5f, 4);

            double phase = juce::MathConstants<double>::twoPi * 440.0 / rate * 3 * block;
            const auto increment = juce::MathConstants<double>::twoPi * 440.0 / rate;
            float maxDifference = 0.0f;

            for (size_t i = 0; i < crushed.size(); ++i)
            {
                const auto expected = 0.5f * (float) std::sin (phase);
                phase += increment;
                maxDifference = juce::jmax (maxDifference, std::abs (crushed[i] - expected));
            }

            check (maxDifference < 1.0e-6f, "crush: mix %0 -> kuru sinyal");
        }

        // 5) Ton suzgeci: 500 Hz LP, 8 kHz sinyali ciddi bastirir.
        {
            const auto open = run ({ { C::tone, 20000.0f } }, 8000.0, 0.5f, 6);
            const auto closed = run ({ { C::tone, 500.0f } }, 8000.0, 0.5f, 6);

            const auto peakOf = [] (const std::vector<float>& data)
            {
                float peak = 0.0f;

                for (const auto sample : data)
                    peak = juce::jmax (peak, std::abs (sample));

                return peak;
            };

            check (peakOf (closed) < peakOf (open) * 0.2f,
                   "crush: ton 500 Hz -> 8 kHz bastirildi ("
                       + juce::String (peakOf (open), 3) + " -> "
                       + juce::String (peakOf (closed), 3) + ")");
        }

        // 6) Agir ayarlarda bile cikis sonlu ve sinirli.
        {
            const auto crushed = run ({ { C::drive, 24.0f }, { C::bits, 1.0f },
                                        { C::rate, 100.0f }, { C::output, 12.0f } },
                                      110.0, 1.0f, 4);

            bool finite = true;
            float peak = 0.0f;

            for (const auto sample : crushed)
            {
                finite = finite && std::isfinite (sample);
                peak = juce::jmax (peak, std::abs (sample));
            }

            check (finite, "crush: agir ayarda cikis sonlu");
            check (peak < 8.0f, "crush: agir ayarda cikis sinirli (tepe "
                                    + juce::String (peak, 2) + ")");
        }
    }

    // --- 24) CHORUS modülü ------------------------------------------------------
    {
        using Ch = phly::core::ChorusModule;

        constexpr double rate = 48000.0;
        constexpr int block = 512;

        // Verilen ayarlarla sinus isler; son bloklarin L ve R kanallarini dondurur.
        const auto run = [&] (std::initializer_list<std::pair<int, float>> params,
                              double frequency, float amplitude, int blocks)
        {
            Ch chorus;

            for (const auto& [index, value] : params)
                chorus.setParam (index, value);

            chorus.prepare (rate, block);

            juce::AudioBuffer<float> buffer (2, block);
            std::vector<float> left, right;
            double phase = 0.0;
            const auto increment = juce::MathConstants<double>::twoPi * frequency / rate;

            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < block; ++i)
                {
                    const auto sample = amplitude * (float) std::sin (phase);
                    phase += increment;

                    for (int channel = 0; channel < 2; ++channel)
                        buffer.setSample (channel, i, sample);
                }

                chorus.process (buffer);

                if (b >= blocks - 4)
                {
                    for (int i = 0; i < block; ++i)
                    {
                        left.push_back (buffer.getSample (0, i));
                        right.push_back (buffer.getSample (1, i));
                    }
                }
            }

            return std::make_pair (left, right);
        };

        const auto peakOf = [] (const std::vector<float>& data)
        {
            float peak = 0.0f;

            for (const auto sample : data)
                peak = juce::jmax (peak, std::abs (sample));

            return peak;
        };

        // 1) Mix %0: sinyale DOKUNMAZ (marka ilkesi).
        {
            const auto [left, right] = run ({ { Ch::mix, 0.0f } }, 440.0, 0.5f, 8);

            double phase = juce::MathConstants<double>::twoPi * 440.0 / rate * 4 * block;
            const auto increment = juce::MathConstants<double>::twoPi * 440.0 / rate;
            float maxDifference = 0.0f;

            for (size_t i = 0; i < left.size(); ++i)
            {
                const auto expected = 0.5f * (float) std::sin (phase);
                phase += increment;
                maxDifference = juce::jmax (maxDifference, std::abs (left[i] - expected));
            }

            check (maxDifference < 1.0e-6f,
                   "chorus: mix %0 -> sinyale dokunmaz (fark "
                       + juce::String (maxDifference, 8) + ")");
            juce::ignoreUnused (right);
        }

        // 2) Spread: yayilim acikken kanallar AYRISIR, kapaliyken ayni.
        {
            const auto wide = run ({ { Ch::spread, 100.0f } }, 440.0, 0.5f, 10);
            const auto centred = run ({ { Ch::spread, 0.0f } }, 440.0, 0.5f, 10);

            const auto difference = [] (const std::pair<std::vector<float>, std::vector<float>>& data)
            {
                float worst = 0.0f;

                for (size_t i = 0; i < data.first.size(); ++i)
                    worst = juce::jmax (worst, std::abs (data.first[i] - data.second[i]));

                return worst;
            };

            check (difference (centred) < 1.0e-5f, "chorus: spread %0 -> kanallar ayni (mono uyumlu)");
            check (difference (wide) > 0.02f,
                   "chorus: spread %100 -> kanallar ayrisir (" + juce::String (difference (wide), 3) + ")");
        }

        // 3) Depth: modulasyon GERCEKTEN var (cikis zaman icinde degisiyor).
        {
            const auto [left, right] = run ({ { Ch::depth, 100.0f }, { Ch::rate, 4.0f },
                                              { Ch::mix, 100.0f } }, 440.0, 0.5f, 12);
            juce::ignoreUnused (right);

            // Modulasyon sinyali kaydirdigi icin ardisik bloklarin tepe
            // degerleri farklilasir; sabit gecikmede fark olmazdi.
            float minPeak = 10.0f, maxPeak = 0.0f;
            const size_t window = 256;

            for (size_t start = 0; start + window < left.size(); start += window)
            {
                float peak = 0.0f;

                for (size_t i = start; i < start + window; ++i)
                    peak = juce::jmax (peak, std::abs (left[i]));

                minPeak = juce::jmin (minPeak, peak);
                maxPeak = juce::jmax (maxPeak, peak);
            }

            check (maxPeak - minPeak > 0.01f,
                   "chorus: derinlik modulasyon uretiyor (tepe farki "
                       + juce::String (maxPeak - minPeak, 3) + ")");
        }

        // 4) Ses sayisi seviye patlatmaz: 2 ve 4 ses benzer seviyede.
        {
            const auto two  = run ({ { Ch::voices, 0.0f }, { Ch::mix, 100.0f } }, 220.0, 0.5f, 12);
            const auto four = run ({ { Ch::voices, 2.0f }, { Ch::mix, 100.0f } }, 220.0, 0.5f, 12);

            const auto ratio = peakOf (four.first) / juce::jmax (1.0e-6f, peakOf (two.first));

            check (ratio > 0.6f && ratio < 1.6f,
                   "chorus: 2 ve 4 ses benzer seviyede (oran " + juce::String (ratio, 2) + ")");
        }

        // 5) Kararlilik: uc ayarlarda sonlu ve sinirli.
        {
            const auto [left, right] = run ({ { Ch::rate, 8.0f }, { Ch::depth, 100.0f },
                                              { Ch::voices, 2.0f }, { Ch::spread, 100.0f },
                                              { Ch::mix, 100.0f }, { Ch::output, 12.0f } },
                                            110.0, 1.0f, 10);

            bool finite = true;

            for (const auto sample : left)
                finite = finite && std::isfinite (sample);

            for (const auto sample : right)
                finite = finite && std::isfinite (sample);

            check (finite, "chorus: uc ayarda cikis sonlu");
            check (peakOf (left) < 6.0f && peakOf (right) < 6.0f,
                   "chorus: uc ayarda cikis sinirli (tepe "
                       + juce::String (juce::jmax (peakOf (left), peakOf (right)), 2) + ")");
        }
    }

    // --- 25) PHASER modülü ------------------------------------------------------
    {
        using Ph = phly::core::PhaserModule;

        constexpr double rate = 48000.0;
        constexpr int block = 512;

        // Genis bantli gurultu isler (centikler gurultude gorunur).
        const auto run = [&] (std::initializer_list<std::pair<int, float>> params, int blocks)
        {
            Ph phaser;

            for (const auto& [index, value] : params)
                phaser.setParam (index, value);

            phaser.prepare (rate, block);

            juce::AudioBuffer<float> buffer (2, block);
            juce::Random noise (9876);
            std::vector<float> left, right;

            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < block; ++i)
                {
                    const auto sample = (noise.nextFloat() * 2.0f - 1.0f) * 0.4f;

                    for (int channel = 0; channel < 2; ++channel)
                        buffer.setSample (channel, i, sample);
                }

                phaser.process (buffer);

                if (b >= blocks - 4)
                {
                    for (int i = 0; i < block; ++i)
                    {
                        left.push_back (buffer.getSample (0, i));
                        right.push_back (buffer.getSample (1, i));
                    }
                }
            }

            return std::make_pair (left, right);
        };

        const auto peakOf = [] (const std::vector<float>& data)
        {
            float peak = 0.0f;

            for (const auto sample : data)
                peak = juce::jmax (peak, std::abs (sample));

            return peak;
        };

        // 1) Mix %0: sinyale dokunmaz (geri besleme acikken bile).
        {
            Ph phaser;
            phaser.setParam (Ph::mix, 0.0f);
            phaser.setParam (Ph::feedback, 95.0f);
            phaser.prepare (rate, block);

            juce::AudioBuffer<float> phaserBuffer (2, block);
            juce::Random noise (4242);
            std::vector<float> input;

            for (int i = 0; i < block; ++i)
            {
                const auto sample = (noise.nextFloat() * 2.0f - 1.0f) * 0.4f;
                input.push_back (sample);
                phaserBuffer.setSample (0, i, sample);
                phaserBuffer.setSample (1, i, sample);
            }

            phaser.process (phaserBuffer);

            float maxDifference = 0.0f;

            for (int i = 0; i < block; ++i)
                maxDifference = juce::jmax (maxDifference,
                                            std::abs (phaserBuffer.getSample (0, i) - input[(size_t) i]));

            check (maxDifference < 1.0e-6f,
                   "phaser: mix %0 -> sinyale dokunmaz (fark "
                       + juce::String (maxDifference, 8) + ")");
        }

        // 2) Spread: 0'da kanallar ayni, 100'de ayrisir.
        {
            const auto centred = run ({ { Ph::spread, 0.0f } }, 8);
            const auto wide = run ({ { Ph::spread, 100.0f } }, 8);

            const auto difference = [] (const std::pair<std::vector<float>, std::vector<float>>& data)
            {
                float worst = 0.0f;

                for (size_t i = 0; i < data.first.size(); ++i)
                    worst = juce::jmax (worst, std::abs (data.first[i] - data.second[i]));

                return worst;
            };

            check (difference (centred) < 1.0e-6f, "phaser: spread %0 -> kanallar ayni (mono uyumlu)");
            check (difference (wide) > 0.02f,
                   "phaser: spread %100 -> kanallar ayrisir ("
                       + juce::String (difference (wide), 3) + ")");
        }

        // 3) Kademe sayisi sesi degistirir (4 ve 12 ayni degil).
        {
            const auto four = run ({ { Ph::stages, 0.0f }, { Ph::rate, 0.0f } }, 8);
            const auto twelve = run ({ { Ph::stages, 2.0f }, { Ph::rate, 0.0f } }, 8);

            float stageDifference = 0.0f;

            for (size_t i = 0; i < four.first.size(); ++i)
                stageDifference = juce::jmax (stageDifference, std::abs (four.first[i] - twelve.first[i]));

            check (stageDifference > 0.01f,
                   "phaser: 4 ve 12 kademe farkli ses (" + juce::String (stageDifference, 3) + ")");
        }

        // 4) Modulasyon: derinlik acikken cikis zaman icinde degisir.
        {
            const auto [left, right] = run ({ { Ph::depth, 100.0f }, { Ph::rate, 3.0f },
                                              { Ph::mix, 100.0f }, { Ph::feedback, 70.0f } }, 12);
            juce::ignoreUnused (right);

            float minPeak = 10.0f, maxPeak = 0.0f;
            const size_t window = 512;

            for (size_t start = 0; start + window < left.size(); start += window)
            {
                float peak = 0.0f;

                for (size_t i = start; i < start + window; ++i)
                    peak = juce::jmax (peak, std::abs (left[i]));

                minPeak = juce::jmin (minPeak, peak);
                maxPeak = juce::jmax (maxPeak, peak);
            }

            check (maxPeak > minPeak,
                   "phaser: derinlik modulasyon uretiyor (" + juce::String (minPeak, 3)
                       + " ... " + juce::String (maxPeak, 3) + ")");
        }

        // 5) Maksimum geri besleme: kararli (patlamiyor).
        {
            const auto [left, right] = run ({ { Ph::feedback, 95.0f }, { Ph::depth, 100.0f },
                                              { Ph::stages, 2.0f }, { Ph::mix, 100.0f },
                                              { Ph::output, 12.0f } }, 24);

            bool finite = true;

            for (const auto sample : left)
                finite = finite && std::isfinite (sample);

            check (finite, "phaser: %95 geri beslemede cikis sonlu");
            check (peakOf (left) < 6.0f && peakOf (right) < 6.0f,
                   "phaser: %95 geri beslemede patlamiyor (tepe "
                       + juce::String (juce::jmax (peakOf (left), peakOf (right)), 2) + ")");
        }
    }

    // --- 26) FLANGER modülü -----------------------------------------------------
    {
        using Fl = phly::core::FlangerModule;

        constexpr double rate = 48000.0;
        constexpr int block = 512;

        const auto run = [&] (std::initializer_list<std::pair<int, float>> params, int blocks)
        {
            Fl flanger;

            for (const auto& [index, value] : params)
                flanger.setParam (index, value);

            flanger.prepare (rate, block);

            juce::AudioBuffer<float> buffer (2, block);
            juce::Random noise (1357);
            std::vector<float> left, right;

            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < block; ++i)
                {
                    const auto sample = (noise.nextFloat() * 2.0f - 1.0f) * 0.4f;

                    for (int channel = 0; channel < 2; ++channel)
                        buffer.setSample (channel, i, sample);
                }

                flanger.process (buffer);

                if (b >= blocks - 4)
                {
                    for (int i = 0; i < block; ++i)
                    {
                        left.push_back (buffer.getSample (0, i));
                        right.push_back (buffer.getSample (1, i));
                    }
                }
            }

            return std::make_pair (left, right);
        };

        const auto peakOf = [] (const std::vector<float>& data)
        {
            float peak = 0.0f;

            for (const auto sample : data)
                peak = juce::jmax (peak, std::abs (sample));

            return peak;
        };

        // 1) Mix %0: geri besleme acikken bile sinyale dokunmaz.
        {
            Fl flanger;
            flanger.setParam (Fl::mix, 0.0f);
            flanger.setParam (Fl::feedback, 95.0f);
            flanger.prepare (rate, block);

            juce::AudioBuffer<float> flangerBuffer (2, block);
            juce::Random noise (2468);
            std::vector<float> input;

            for (int i = 0; i < block; ++i)
            {
                const auto sample = (noise.nextFloat() * 2.0f - 1.0f) * 0.4f;
                input.push_back (sample);
                flangerBuffer.setSample (0, i, sample);
                flangerBuffer.setSample (1, i, sample);
            }

            flanger.process (flangerBuffer);

            float maxDifference = 0.0f;

            for (int i = 0; i < block; ++i)
                maxDifference = juce::jmax (maxDifference,
                                            std::abs (flangerBuffer.getSample (0, i) - input[(size_t) i]));

            check (maxDifference < 1.0e-6f,
                   "flanger: mix %0 -> sinyale dokunmaz (fark "
                       + juce::String (maxDifference, 8) + ")");
        }

        // 2) Spread: 0'da kanallar ayni, 100'de ayrisir.
        {
            const auto centred = run ({ { Fl::spread, 0.0f } }, 8);
            const auto wide = run ({ { Fl::spread, 100.0f } }, 8);

            const auto difference = [] (const std::pair<std::vector<float>, std::vector<float>>& data)
            {
                float worst = 0.0f;

                for (size_t i = 0; i < data.first.size(); ++i)
                    worst = juce::jmax (worst, std::abs (data.first[i] - data.second[i]));

                return worst;
            };

            check (difference (centred) < 1.0e-6f, "flanger: spread %0 -> kanallar ayni (mono uyumlu)");
            check (difference (wide) > 0.01f,
                   "flanger: spread %100 -> kanallar ayrisir ("
                       + juce::String (difference (wide), 3) + ")");
        }

        // 3) Geri besleme POLARITESI sesi degistirir (+%80 ve -%80 ayni degil).
        {
            const auto positive = run ({ { Fl::feedback, 80.0f }, { Fl::rate, 0.0f } }, 8);
            const auto negative = run ({ { Fl::feedback, -80.0f }, { Fl::rate, 0.0f } }, 8);

            float polarityDifference = 0.0f;

            for (size_t i = 0; i < positive.first.size(); ++i)
                polarityDifference = juce::jmax (polarityDifference, std::abs (positive.first[i] - negative.first[i]));

            check (polarityDifference > 0.02f,
                   "flanger: geri besleme polaritesi sesi degistirir ("
                       + juce::String (polarityDifference, 3) + ")");
        }

        // 4) Kisa gecikme = tarak: taban gecikme degisince ses degisir.
        {
            const auto shortDelay = run ({ { Fl::delay, 0.5f }, { Fl::rate, 0.0f }, { Fl::depth, 0.0f } }, 8);
            const auto longDelay  = run ({ { Fl::delay, 9.0f }, { Fl::rate, 0.0f }, { Fl::depth, 0.0f } }, 8);

            float delayDifference = 0.0f;

            for (size_t i = 0; i < shortDelay.first.size(); ++i)
                delayDifference = juce::jmax (delayDifference, std::abs (shortDelay.first[i] - longDelay.first[i]));

            check (delayDifference > 0.05f,
                   "flanger: taban gecikme tarak araligini degistirir ("
                       + juce::String (delayDifference, 3) + ")");
        }

        // 5) Maksimum geri beslemede kararli.
        {
            const auto [left, right] = run ({ { Fl::feedback, 95.0f }, { Fl::depth, 100.0f },
                                              { Fl::mix, 100.0f }, { Fl::output, 12.0f } }, 24);

            bool finite = true;

            for (const auto sample : left)
                finite = finite && std::isfinite (sample);

            check (finite, "flanger: %95 geri beslemede cikis sonlu");
            check (peakOf (left) < 6.0f && peakOf (right) < 6.0f,
                   "flanger: %95 geri beslemede patlamiyor (tepe "
                       + juce::String (juce::jmax (peakOf (left), peakOf (right)), 2) + ")");
        }
    }

    // --- 27) GATE modülü --------------------------------------------------------
    {
        using Ga = phly::core::GateModule;

        constexpr double rate = 48000.0;
        constexpr int block = 512;

        const auto fillDc = [] (juce::AudioBuffer<float>& target, float amplitude)
        {
            for (int channel = 0; channel < target.getNumChannels(); ++channel)
                for (int i = 0; i < target.getNumSamples(); ++i)
                    target.setSample (channel, i, amplitude);
        };

        // 1) Range 0 dB: kapi calissa bile sinyale dokunmaz.
        {
            Ga gate;
            gate.setParam (Ga::range, 0.0f);
            gate.setParam (Ga::threshold, -20.0f);
            gate.prepare (rate, block);

            juce::AudioBuffer<float> gateBuffer (2, block);
            juce::Random noise (97531);
            std::vector<float> input;

            for (int i = 0; i < block; ++i)
            {
                const auto sample = (noise.nextFloat() * 2.0f - 1.0f) * 0.4f;
                input.push_back (sample);
                gateBuffer.setSample (0, i, sample);
                gateBuffer.setSample (1, i, sample);
            }

            gate.process (gateBuffer);

            float maxDifference = 0.0f;

            for (int i = 0; i < block; ++i)
                maxDifference = juce::jmax (maxDifference,
                                            std::abs (gateBuffer.getSample (0, i) - input[(size_t) i]));

            check (maxDifference < 1.0e-6f,
                   "gate: range 0 dB -> sinyale dokunmaz (fark "
                       + juce::String (maxDifference, 8) + ")");
        }

        // 2) Esik altinda kapanir; gosterge POZITIF azaltim verir.
        {
            Ga gate;
            gate.setParam (Ga::threshold, -20.0f);
            gate.setParam (Ga::range, -60.0f);
            gate.setParam (Ga::attack, 1.0f);
            gate.setParam (Ga::hold, 0.0f);
            gate.setParam (Ga::release, 5.0f);
            gate.prepare (rate, block);

            juce::AudioBuffer<float> gateBuffer (2, block);
            float peak = 0.0f;

            for (int b = 0; b < 10; ++b)
            {
                fillDc (gateBuffer, 0.001f); // -60 dB, esigin cok altinda
                gate.process (gateBuffer);

                if (b >= 6)
                    for (int i = 0; i < block; ++i)
                        peak = juce::jmax (peak, std::abs (gateBuffer.getSample (0, i)));
            }

            check (peak < 1.0e-4f,
                   "gate: esik altinda kapanir (tepe " + juce::String (peak, 8) + ")");
            check (gate.getGainReductionDb() > 20.0f,
                   "gate: gosterge pozitif azaltim verir ("
                       + juce::String (gate.getGainReductionDb(), 1) + " dB)");
        }

        // 3) Esik ustunde acilir; esik ustu sinyal korunur.
        {
            Ga gate;
            gate.setParam (Ga::threshold, -40.0f);
            gate.setParam (Ga::range, -80.0f);
            gate.setParam (Ga::attack, 1.0f);
            gate.setParam (Ga::hold, 50.0f);
            gate.setParam (Ga::release, 150.0f);
            gate.prepare (rate, block);

            juce::AudioBuffer<float> gateBuffer (2, block);
            float peak = 0.0f;

            for (int b = 0; b < 10; ++b)
            {
                fillDc (gateBuffer, 0.5f);
                gate.process (gateBuffer);

                if (b >= 6)
                    for (int i = 0; i < block; ++i)
                        peak = juce::jmax (peak, std::abs (gateBuffer.getSample (0, i)));
            }

            check (peak > 0.45f,
                   "gate: esik ustunde acilir (tepe " + juce::String (peak, 3) + ")");
            check (gate.getGainReductionDb() < 0.1f,
                   "gate: acikken azaltim yok (" + juce::String (gate.getGainReductionDb(), 3) + " dB)");
        }

        // 4) Hold: kisa dususlerde kapi acik kalir, sonra kapanir.
        {
            Ga gate;
            gate.setParam (Ga::threshold, -40.0f);
            gate.setParam (Ga::range, -80.0f);
            gate.setParam (Ga::attack, 1.0f);
            gate.setParam (Ga::hold, 200.0f);
            gate.setParam (Ga::release, 5.0f);
            gate.prepare (rate, block);

            juce::AudioBuffer<float> gateBuffer (2, block);
            float holdPeak = 0.0f;
            float afterPeak = 0.0f;

            for (int b = 0; b < 28; ++b)
            {
                // 0-1: yuksek sinyal; 2-4: esik alti; 5-14: sessizlik;
                // 15-27: yeniden esik alti (hold bitti, kapi kapali olmali).
                // 200 ms hold ~ 18.75 blok; kapanis ~22. blokta tamamlanir.
                const auto amplitude = b < 2 ? 0.5f
                                     : (b < 5 ? 0.0001f : (b >= 15 ? 0.0001f : 0.0f));

                fillDc (gateBuffer, amplitude);
                gate.process (gateBuffer);

                if (b >= 2 && b < 5)
                    for (int i = 0; i < block; ++i)
                        holdPeak = juce::jmax (holdPeak, std::abs (gateBuffer.getSample (0, i)));

                if (b >= 24)
                    for (int i = 0; i < block; ++i)
                        afterPeak = juce::jmax (afterPeak, std::abs (gateBuffer.getSample (0, i)));
            }

            check (holdPeak > 5.0e-5f,
                   "gate: hold kisa dususte kapiyi acik tutar (tepe "
                       + juce::String (holdPeak, 8) + ")");
            check (afterPeak < 1.0e-5f,
                   "gate: hold bitince kapanir (tepe " + juce::String (afterPeak, 8) + ")");
        }

        // 5) Stereo bagli algilama: sag kanal sessiz olsa da sol kanal acar.
        {
            Ga gate;
            gate.setParam (Ga::threshold, -30.0f);
            gate.setParam (Ga::range, -80.0f);
            gate.setParam (Ga::attack, 1.0f);
            gate.setParam (Ga::hold, 20.0f);
            gate.setParam (Ga::release, 100.0f);
            gate.prepare (rate, block);

            juce::AudioBuffer<float> gateBuffer (2, block);
            float rightPeak = 0.0f;

            for (int b = 0; b < 10; ++b)
            {
                for (int i = 0; i < block; ++i)
                {
                    gateBuffer.setSample (0, i, 0.5f);     // sol: kapiyi açar
                    gateBuffer.setSample (1, i, 0.0001f);  // sağ: zayıf ama geçmeli
                }

                gate.process (gateBuffer);

                if (b >= 6)
                    for (int i = 0; i < block; ++i)
                        rightPeak = juce::jmax (rightPeak, std::abs (gateBuffer.getSample (1, i)));
            }

            check (rightPeak > 5.0e-5f,
                   "gate: stereo bagli algilama zayif kanali da gecirir (tepe "
                       + juce::String (rightPeak, 8) + ")");
        }

        // 6) Yan zincir yuksek geciren: 40 Hz bas sizintisi kapiyi acmaz.
        {
            const auto bassPeak = [&] (float sidechainHz)
            {
                Ga gate;
                gate.setParam (Ga::threshold, -40.0f);
                gate.setParam (Ga::range, -80.0f);
                gate.setParam (Ga::attack, 1.0f);
                gate.setParam (Ga::hold, 0.0f);
                gate.setParam (Ga::release, 20.0f);
                gate.setParam (Ga::sidechain, sidechainHz);
                gate.prepare (rate, block);

                juce::AudioBuffer<float> gateBuffer (2, block);
                double phase = 0.0;
                float peak = 0.0f;

                for (int b = 0; b < 12; ++b)
                {
                    for (int i = 0; i < block; ++i)
                    {
                        const auto sample = 0.1f * (float) std::sin (phase);
                        phase += 2.0 * juce::MathConstants<double>::pi * 40.0 / rate;
                        gateBuffer.setSample (0, i, sample);
                        gateBuffer.setSample (1, i, sample);
                    }

                    gate.process (gateBuffer);

                    if (b >= 8)
                        for (int i = 0; i < block; ++i)
                            peak = juce::jmax (peak, std::abs (gateBuffer.getSample (0, i)));
                }

                return peak;
            };

            const auto openPeak = bassPeak (20.0f);    // kapalı sayılır
            const auto filteredPeak = bassPeak (2000.0f);

            check (openPeak > 0.05f,
                   "gate: yan zincir kapaliyken 40 Hz sinyal kapiyi acar (tepe "
                       + juce::String (openPeak, 3) + ")");
            check (filteredPeak < 0.01f,
                   "gate: 2 kHz yan zincir 40 Hz sizintisini engeller (tepe "
                       + juce::String (filteredPeak, 6) + ")");
        }

        // 7) Histerezis: esik ile (esik - 3 dB) arasindaki sinyal kapiyi acmaz.
        {
            Ga gate;
            gate.setParam (Ga::threshold, -40.0f);
            gate.setParam (Ga::range, -80.0f);
            gate.setParam (Ga::attack, 1.0f);
            gate.setParam (Ga::hold, 0.0f);
            gate.setParam (Ga::release, 5.0f);
            gate.prepare (rate, block);

            juce::AudioBuffer<float> gateBuffer (2, block);
            float belowPeak = 0.0f;
            float abovePeak = 0.0f;

            for (int b = 0; b < 10; ++b)
            {
                fillDc (gateBuffer, 0.0084f); // -41.5 dB: acma esiginin altinda
                gate.process (gateBuffer);

                if (b >= 6)
                    for (int i = 0; i < block; ++i)
                        belowPeak = juce::jmax (belowPeak, std::abs (gateBuffer.getSample (0, i)));
            }

            for (int b = 0; b < 10; ++b)
            {
                fillDc (gateBuffer, 0.03f); // -30 dB: acma esiginin ustunde
                gate.process (gateBuffer);

                if (b >= 6)
                    for (int i = 0; i < block; ++i)
                        abovePeak = juce::jmax (abovePeak, std::abs (gateBuffer.getSample (0, i)));
            }

            check (belowPeak < 1.0e-5f,
                   "gate: histerezis esik altindaki sinyali gecirmez (tepe "
                       + juce::String (belowPeak, 8) + ")");
            check (abovePeak > 0.025f,
                   "gate: histerezis esik ustundeki sinyali gecirir (tepe "
                       + juce::String (abovePeak, 3) + ")");
        }
    }

    // --- 28) TRANSIENT modülü --------------------------------------------------
    {
        using Tr = phly::core::TransientModule;

        constexpr double rate = 48000.0;
        constexpr int block = 512;

        const auto fillSine = [] (juce::AudioBuffer<float>& target, float frequency,
                                  float amplitude, int startSample)
        {
            for (int i = 0; i < target.getNumSamples(); ++i)
            {
                const auto value = amplitude * std::sin (juce::MathConstants<float>::twoPi
                                                         * frequency
                                                         * (float) (startSample + i) / 48000.0f);

                for (int channel = 0; channel < target.getNumChannels(); ++channel)
                    target.setSample (channel, i, value);
            }
        };

        // 1) Varsayılanlar tamamen nötr: örnek-örnek passthrough.
        {
            Tr transient;
            transient.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);
            fillSine (testBuffer, 440.0f, 0.4f, 0);

            juce::AudioBuffer<float> dry;
            dry.makeCopyOf (testBuffer);

            transient.process (testBuffer);

            float maxDifference = 0.0f;

            for (int channel = 0; channel < 2; ++channel)
                for (int i = 0; i < block; ++i)
                    maxDifference = juce::jmax (maxDifference,
                                                std::abs (testBuffer.getSample (channel, i)
                                                          - dry.getSample (channel, i)));

            check (maxDifference < 1.0e-6f,
                   "transient: varsayilan notr (fark "
                       + juce::String (maxDifference, 8) + ")");
        }

        // 2) Attack +100 transient'i büyütür, -100 küçültür.
        {
            Tr boost;
            boost.setParam (Tr::attack, 100.0f);
            boost.setParam (Tr::sensitivity, -60.0f);
            boost.prepare (rate, block);

            Tr cut;
            cut.setParam (Tr::attack, -100.0f);
            cut.setParam (Tr::sensitivity, -60.0f);
            cut.prepare (rate, block);

            juce::AudioBuffer<float> boostBuffer (2, block);
            juce::AudioBuffer<float> cutBuffer (2, block);

            float boostPeak = 0.0f;
            float cutPeak = 0.0f;

            for (int b = 0; b < 20; ++b)
            {
                fillSine (boostBuffer, 1000.0f, 0.4f, b * block);
                fillSine (cutBuffer, 1000.0f, 0.4f, b * block);

                boost.process (boostBuffer);
                cut.process (cutBuffer);

                for (int i = 0; i < block; ++i)
                {
                    boostPeak = juce::jmax (boostPeak, std::abs (boostBuffer.getSample (0, i)));
                    cutPeak   = juce::jmax (cutPeak, std::abs (cutBuffer.getSample (0, i)));
                }
            }

            check (boostPeak > cutPeak + 0.05f,
                   "transient: attack +100 tepeyi buyutur, -100 kucultur ("
                       + juce::String (boostPeak, 3) + " / "
                       + juce::String (cutPeak, 3) + ")");
            check (cutPeak < 0.4f,
                   "transient: attack -100 tepeyi kisar (tepe "
                       + juce::String (cutPeak, 3) + ")");
        }

        // 3) Sensitivity 0 dB: esik üstünde kalır, şekillendirme yok.
        {
            Tr transient;
            transient.setParam (Tr::attack, 100.0f);
            transient.setParam (Tr::sensitivity, 0.0f);
            transient.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);
            fillSine (testBuffer, 1000.0f, 0.4f, 0);

            juce::AudioBuffer<float> dry;
            dry.makeCopyOf (testBuffer);

            transient.process (testBuffer);

            float maxDifference = 0.0f;

            for (int i = 0; i < block; ++i)
                maxDifference = juce::jmax (maxDifference,
                                            std::abs (testBuffer.getSample (0, i)
                                                      - dry.getSample (0, i)));

            check (maxDifference < 1.0e-6f,
                   "transient: sensitivity 0 dB sekillendirmeyi kapatir (fark "
                       + juce::String (maxDifference, 8) + ")");
        }
    }

    // --- 29) DE-ESSER modülü ---------------------------------------------------
    {
        using De = phly::core::DeEsserModule;

        constexpr double rate = 48000.0;
        constexpr int block = 512;

        const auto fillSine = [] (juce::AudioBuffer<float>& target, float frequency,
                                  float amplitude, int startSample)
        {
            for (int i = 0; i < target.getNumSamples(); ++i)
            {
                const auto value = amplitude * std::sin (juce::MathConstants<float>::twoPi
                                                         * frequency
                                                         * (float) (startSample + i) / 48000.0f);

                for (int channel = 0; channel < target.getNumChannels(); ++channel)
                    target.setSample (channel, i, value);
            }
        };

        // 1) Range 0 dB: tamamlayıcı filtre birleşimi girişe eşit.
        {
            De deEsser;
            deEsser.setParam (De::range, 0.0f);
            deEsser.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);
            fillSine (testBuffer, 8000.0f, 0.3f, 0);

            juce::AudioBuffer<float> dry;
            dry.makeCopyOf (testBuffer);

            deEsser.process (testBuffer);

            float maxDifference = 0.0f;

            for (int i = 0; i < block; ++i)
                maxDifference = juce::jmax (maxDifference,
                                            std::abs (testBuffer.getSample (0, i)
                                                      - dry.getSample (0, i)));

            check (maxDifference < 1.0e-6f,
                   "de-esser: range 0 dB seffaf (fark "
                       + juce::String (maxDifference, 8) + ")");
        }

        // 2) Yüksek frekans eşik üstünde kısılır, gösterge pozitif dB verir.
        {
            De deEsser;
            deEsser.setParam (De::frequency, 2000.0f);
            deEsser.setParam (De::threshold, -40.0f);
            deEsser.setParam (De::range, 24.0f);
            deEsser.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);
            float peak = 0.0f;

            for (int b = 0; b < 12; ++b)
            {
                fillSine (testBuffer, 8000.0f, 0.3f, b * block);
                deEsser.process (testBuffer);

                if (b >= 8)
                    for (int i = 0; i < block; ++i)
                        peak = juce::jmax (peak, std::abs (testBuffer.getSample (0, i)));
            }

            check (peak < 0.12f,
                   "de-esser: 8 kHz esik ustunde kisilir (tepe "
                       + juce::String (peak, 3) + ")");
            check (deEsser.getGainReductionDb() > 12.0f,
                   "de-esser: gosterge pozitif azaltim verir ("
                       + juce::String (deEsser.getGainReductionDb(), 1) + " dB)");
        }

        // 3) Düşük frekans korunur: HP bandı zayıf, algılama eşiğin altında.
        {
            De deEsser;
            deEsser.setParam (De::frequency, 2000.0f);
            deEsser.setParam (De::threshold, -40.0f);
            deEsser.setParam (De::range, 24.0f);
            deEsser.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);
            float peak = 0.0f;

            for (int b = 0; b < 12; ++b)
            {
                fillSine (testBuffer, 200.0f, 0.3f, b * block);
                deEsser.process (testBuffer);

                if (b >= 8)
                    for (int i = 0; i < block; ++i)
                        peak = juce::jmax (peak, std::abs (testBuffer.getSample (0, i)));
            }

            check (peak > 0.29f && peak < 0.31f,
                   "de-esser: 200 Hz korunur (tepe " + juce::String (peak, 3) + ")");
        }
    }

    // --- 30) TAPE modülü -------------------------------------------------------
    {
        using Tp = phly::core::TapeModule;

        constexpr double rate = 48000.0;
        constexpr int block = 512;

        const auto fillSine = [] (juce::AudioBuffer<float>& target, float frequency,
                                  float amplitude, int startSample)
        {
            for (int i = 0; i < target.getNumSamples(); ++i)
            {
                const auto value = amplitude * std::sin (juce::MathConstants<float>::twoPi
                                                         * frequency
                                                         * (float) (startSample + i) / 48000.0f);

                for (int channel = 0; channel < target.getNumChannels(); ++channel)
                    target.setSample (channel, i, value);
            }
        };

        // 1) Varsayılanlar şeffaf.
        {
            Tp tape;
            tape.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);
            fillSine (testBuffer, 440.0f, 0.4f, 0);

            juce::AudioBuffer<float> dry;
            dry.makeCopyOf (testBuffer);

            tape.process (testBuffer);

            float maxDifference = 0.0f;

            for (int channel = 0; channel < 2; ++channel)
                for (int i = 0; i < block; ++i)
                    maxDifference = juce::jmax (maxDifference,
                                                std::abs (testBuffer.getSample (channel, i)
                                                          - dry.getSample (channel, i)));

            check (maxDifference < 1.0e-5f,
                   "tape: varsayilan seffaf (fark "
                       + juce::String (maxDifference, 8) + ")");
        }

        // 2) Drive sinyali sıkıştırır (tepe düşer), sonlu kalır.
        {
            Tp tape;
            tape.setParam (Tp::drive, 18.0f);
            tape.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);
            float peak = 0.0f;
            bool finite = true;

            for (int b = 0; b < 20; ++b)
            {
                fillSine (testBuffer, 1000.0f, 0.5f, b * block);
                tape.process (testBuffer);

                for (int i = 0; i < block; ++i)
                {
                    const auto sample = testBuffer.getSample (0, i);
                    finite = finite && std::isfinite (sample);
                    peak = juce::jmax (peak, std::abs (sample));
                }
            }

            check (finite, "tape: drive cikisi sonlu");
            check (peak > 0.05f && peak < 0.3f,
                   "tape: drive tepeyi sikistirir (tepe "
                       + juce::String (peak, 3) + ")");
        }

        // 3) Mix 0: drive ve wow açık olsa da tamamen kuru.
        {
            Tp tape;
            tape.setParam (Tp::drive, 24.0f);
            tape.setParam (Tp::wow, 100.0f);
            tape.setParam (Tp::mix, 0.0f);
            tape.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);
            fillSine (testBuffer, 440.0f, 0.3f, 0);

            juce::AudioBuffer<float> dry;
            dry.makeCopyOf (testBuffer);

            tape.process (testBuffer);

            float maxDifference = 0.0f;

            for (int i = 0; i < block; ++i)
                maxDifference = juce::jmax (maxDifference,
                                            std::abs (testBuffer.getSample (0, i)
                                                      - dry.getSample (0, i)));

            check (maxDifference < 1.0e-6f,
                   "tape: mix 0 tamamen kuru (fark "
                       + juce::String (maxDifference, 8) + ")");
        }

        // 4) Tone +100 tizi basa göre yükseltir.
        {
            Tp tape;
            tape.setParam (Tp::tone, 100.0f);
            tape.prepare (rate, block);

            const auto measure = [&tape] (float frequency)
            {
                juce::AudioBuffer<float> testBuffer (2, 512);
                float peak = 0.0f;

                for (int b = 0; b < 10; ++b)
                {
                    for (int i = 0; i < testBuffer.getNumSamples(); ++i)
                    {
                        const auto value = 0.05f * std::sin (juce::MathConstants<float>::twoPi
                                                             * frequency
                                                             * (float) (b * 512 + i) / 48000.0f);
                        testBuffer.setSample (0, i, value);
                        testBuffer.setSample (1, i, value);
                    }

                    tape.process (testBuffer);

                    if (b >= 7)
                        for (int i = 0; i < testBuffer.getNumSamples(); ++i)
                            peak = juce::jmax (peak, std::abs (testBuffer.getSample (0, i)));
                }

                return peak;
            };

            const auto lowGain = measure (200.0f);
            const auto highGain = measure (8000.0f);

            check (highGain > lowGain * 3.0f,
                   "tape: tone +100 tizi yukseltir (200 Hz "
                       + juce::String (lowGain, 4) + " / 8 kHz "
                       + juce::String (highGain, 4) + ")");
        }
    }

    // --- 31) PITCH modülü ------------------------------------------------------
    {
        using Pt = phly::core::PitchModule;

        constexpr double rate = 48000.0;
        constexpr int block = 512;

        const auto fillSine = [] (juce::AudioBuffer<float>& target, float frequency,
                                  float amplitude, int startSample)
        {
            for (int i = 0; i < target.getNumSamples(); ++i)
            {
                const auto value = amplitude * std::sin (juce::MathConstants<float>::twoPi
                                                         * frequency
                                                         * (float) (startSample + i) / 48000.0f);

                for (int channel = 0; channel < target.getNumChannels(); ++channel)
                    target.setSample (channel, i, value);
            }
        };

        // 1) Perde 0: tamamen şeffaf.
        {
            Pt pitch;
            pitch.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);
            fillSine (testBuffer, 440.0f, 0.3f, 0);

            juce::AudioBuffer<float> dry;
            dry.makeCopyOf (testBuffer);

            pitch.process (testBuffer);

            float maxDifference = 0.0f;

            for (int channel = 0; channel < 2; ++channel)
                for (int i = 0; i < block; ++i)
                    maxDifference = juce::jmax (maxDifference,
                                                std::abs (testBuffer.getSample (channel, i)
                                                          - dry.getSample (channel, i)));

            check (maxDifference < 1.0e-6f,
                   "pitch: perde 0 seffaf (fark "
                       + juce::String (maxDifference, 8) + ")");
        }

        // 2) +12 yarım ton: 440 Hz -> ~880 Hz.
        {
            Pt pitch;
            pitch.setParam (Pt::semitones, 12.0f);
            pitch.setParam (Pt::window, 50.0f);
            pitch.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);
            std::vector<float> output;

            for (int b = 0; b < 140; ++b) // ~1.5 s
            {
                fillSine (testBuffer, 440.0f, 0.3f, b * block);
                pitch.process (testBuffer);

                if (b >= 47) // ilk 0.5 s yerleşme
                    for (int i = 0; i < block; ++i)
                        output.push_back (testBuffer.getSample (0, i));
            }

            int crossings = 0;

            for (size_t i = 1; i < output.size(); ++i)
                if (output[i - 1] <= 0.0f && output[i] > 0.0f)
                    ++crossings;

            const auto measuredFrequency = (double) crossings
                                           / ((double) output.size() / rate);

            check (measuredFrequency > 830.0 && measuredFrequency < 930.0,
                   "pitch: +12 yarim ton ~880 Hz (olculen "
                       + juce::String (measuredFrequency, 1) + " Hz)");
        }

        // 3) Mix 0: perde açık olsa da tamamen kuru.
        {
            Pt pitch;
            pitch.setParam (Pt::semitones, 7.0f);
            pitch.setParam (Pt::mix, 0.0f);
            pitch.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);
            fillSine (testBuffer, 440.0f, 0.3f, 0);

            juce::AudioBuffer<float> dry;
            dry.makeCopyOf (testBuffer);

            pitch.process (testBuffer);

            float maxDifference = 0.0f;

            for (int i = 0; i < block; ++i)
                maxDifference = juce::jmax (maxDifference,
                                            std::abs (testBuffer.getSample (0, i)
                                                      - dry.getSample (0, i)));

            check (maxDifference < 1.0e-6f,
                   "pitch: mix 0 tamamen kuru (fark "
                       + juce::String (maxDifference, 8) + ")");
        }
    }

    // --- 32) CONVOLVE modülü ---------------------------------------------------
    {
        using Cv = phly::core::ConvolveModule;

        constexpr double rate = 48000.0;
        constexpr int block = 512;

        // 1) Mix 0: tamamen kuru.
        {
            Cv convolve;
            convolve.setParam (Cv::mix, 0.0f);
            convolve.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);
            juce::Random random (12345);

            for (int i = 0; i < block; ++i)
            {
                const auto value = random.nextFloat() * 0.4f;
                testBuffer.setSample (0, i, value);
                testBuffer.setSample (1, i, value);
            }

            juce::AudioBuffer<float> dry;
            dry.makeCopyOf (testBuffer);

            convolve.process (testBuffer);

            float maxDifference = 0.0f;

            for (int channel = 0; channel < 2; ++channel)
                for (int i = 0; i < block; ++i)
                    maxDifference = juce::jmax (maxDifference,
                                                std::abs (testBuffer.getSample (channel, i)
                                                          - dry.getSample (channel, i)));

            check (maxDifference < 1.0e-6f,
                   "convolve: mix 0 tamamen kuru (fark "
                       + juce::String (maxDifference, 8) + ")");
        }

        // 2) Dürtü yanıtı: kuyruk var, başlangıç enerjisi sonda daha yüksek.
        {
            Cv convolve;
            convolve.setParam (Cv::mix, 100.0f);
            convolve.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);
            std::vector<float> output;

            for (int b = 0; b < 30; ++b)
            {
                testBuffer.clear();

                if (b == 0)
                {
                    testBuffer.setSample (0, 0, 1.0f);
                    testBuffer.setSample (1, 0, 1.0f);
                }

                convolve.process (testBuffer);

                for (int i = 0; i < block; ++i)
                    output.push_back (testBuffer.getSample (0, i));
            }

            double earlyEnergy = 0.0;
            double lateEnergy = 0.0;

            for (size_t i = 0; i < output.size(); ++i)
            {
                const auto energy = (double) output[i] * (double) output[i];

                if (i < 6000)
                    earlyEnergy += energy;
                else
                    lateEnergy += energy;
            }

            check (earlyEnergy > 0.0 && lateEnergy > 0.0,
                   "convolve: durtu yanitinin kuyrugu var");
            check (earlyEnergy > lateEnergy * 2.0,
                   "convolve: kuyruk sonumlenir (erken "
                       + juce::String (earlyEnergy, 4) + " / gec "
                       + juce::String (lateEnergy, 4) + ")");
        }

        // 3) Pre-delay ıslak yolu geciktirir.
        {
            Cv convolve;
            convolve.setParam (Cv::mix, 100.0f);
            convolve.setParam (Cv::predelay, 50.0f);
            convolve.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);
            std::vector<float> output;

            for (int b = 0; b < 10; ++b)
            {
                testBuffer.clear();

                if (b == 0)
                {
                    testBuffer.setSample (0, 0, 1.0f);
                    testBuffer.setSample (1, 0, 1.0f);
                }

                convolve.process (testBuffer);

                for (int i = 0; i < block; ++i)
                    output.push_back (testBuffer.getSample (0, i));
            }

            check (std::abs (output[1000]) < 1.0e-4f,
                   "convolve: pre-delay oncesi sessiz ("
                       + juce::String (output[1000], 6) + ")");
            check (std::abs (output[2500]) > 1.0e-4f,
                   "convolve: pre-delay sonrasi islak sinyal ("
                       + juce::String (output[2500], 6) + ")");
        }

        // 4) Width 0: stereo ıslak yol mono'ya çöker.
        {
            Cv convolve;
            convolve.setParam (Cv::mix, 100.0f);
            convolve.setParam (Cv::width, 0.0f);
            convolve.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);
            juce::Random random (67890);
            float maxDifference = 0.0f;

            for (int b = 0; b < 20; ++b)
            {
                for (int i = 0; i < block; ++i)
                {
                    testBuffer.setSample (0, i, random.nextFloat() * 0.3f);
                    testBuffer.setSample (1, i, random.nextFloat() * 0.3f);
                }

                convolve.process (testBuffer);

                if (b >= 10)
                    for (int i = 0; i < block; ++i)
                        maxDifference = juce::jmax (maxDifference,
                                                    std::abs (testBuffer.getSample (0, i)
                                                              - testBuffer.getSample (1, i)));
            }

            check (maxDifference < 1.0e-5f,
                   "convolve: width 0 mono yapar (fark "
                       + juce::String (maxDifference, 8) + ")");
        }
    }

    // --- 33) METER modülü ------------------------------------------------------
    {
        using Mt = phly::core::MeterModule;

        constexpr double rate = 48000.0;
        constexpr int block = 512;

        // 1) Ses yolunu değiştirmez.
        {
            Mt meter;
            meter.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);
            juce::Random random (24680);

            for (int i = 0; i < block; ++i)
            {
                const auto value = random.nextFloat() * 0.8f - 0.4f;
                testBuffer.setSample (0, i, value);
                testBuffer.setSample (1, i, -value);
            }

            juce::AudioBuffer<float> dry;
            dry.makeCopyOf (testBuffer);

            meter.process (testBuffer);

            float maxDifference = 0.0f;

            for (int channel = 0; channel < 2; ++channel)
                for (int i = 0; i < block; ++i)
                    maxDifference = juce::jmax (maxDifference,
                                                std::abs (testBuffer.getSample (channel, i)
                                                          - dry.getSample (channel, i)));

            check (maxDifference < 1.0e-9f,
                   "meter: tam passthrough (fark "
                       + juce::String (maxDifference, 10) + ")");
        }

        // 2) 1 kHz, -20 dBFS, 2 s: LUFS ve tepe makul; L/R aynı -> +1.
        {
            Mt meter;
            meter.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);
            float peak = 0.0f;

            for (int b = 0; b < 188; ++b)
            {
                for (int i = 0; i < block; ++i)
                {
                    const auto value = 0.1f * std::sin (juce::MathConstants<float>::twoPi
                                                        * 1000.0f
                                                        * (float) (b * block + i) / 48000.0f);
                    testBuffer.setSample (0, i, value);
                    testBuffer.setSample (1, i, value);
                }

                meter.process (testBuffer);
                peak = juce::jmax (peak, std::abs (testBuffer.getSample (0, block - 1)));
            }

            const auto readings = meter.getReadings();

            check (std::abs (readings.peakDb + 20.0f) < 0.5f,
                   "meter: tepe ~-20 dBFS ("
                       + juce::String (readings.peakDb, 2) + ")");
            check (readings.integratedLufs > -30.0f && readings.integratedLufs < -18.0f,
                   "meter: integrated LUFS makul ("
                       + juce::String (readings.integratedLufs, 1) + ")");
            check (readings.shortTermLufs > -30.0f && readings.shortTermLufs < -18.0f,
                   "meter: short-term LUFS makul ("
                       + juce::String (readings.shortTermLufs, 1) + ")");
            check (readings.correlation > 0.95f,
                   "meter: ayni kanallar +1 korrelasyon ("
                       + juce::String (readings.correlation, 3) + ")");
        }

        // 3) Ters faz: -1 korrelasyon.
        {
            Mt meter;
            meter.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);

            for (int b = 0; b < 40; ++b)
            {
                for (int i = 0; i < block; ++i)
                {
                    const auto value = 0.1f * std::sin (juce::MathConstants<float>::twoPi
                                                        * 1000.0f
                                                        * (float) (b * block + i) / 48000.0f);
                    testBuffer.setSample (0, i, value);
                    testBuffer.setSample (1, i, -value);
                }

                meter.process (testBuffer);
            }

            check (meter.getReadings().correlation < -0.95f,
                   "meter: ters faz -1 korrelasyon ("
                       + juce::String (meter.getReadings().correlation, 3) + ")");
        }

        // 4) Sıfırlama: sessizlikte göstergeler -120'ye döner.
        {
            Mt meter;
            meter.prepare (rate, block);

            juce::AudioBuffer<float> testBuffer (2, block);

            for (int i = 0; i < block; ++i)
            {
                testBuffer.setSample (0, i, 0.2f);
                testBuffer.setSample (1, i, 0.2f);
            }

            meter.process (testBuffer);
            meter.resetMetering();
            testBuffer.clear();
            meter.process (testBuffer);

            const auto readings = meter.getReadings();

            check (readings.peakDb < -100.0f && readings.integratedLufs < -100.0f,
                   "meter: sifirlama gostergeleri temizler");
        }
    }

    // --- 27) ModuleRandomizer: her modul icin fikir ureteci ----------------------
    {
        using Randomizer = phly::core::ModuleRandomizer;

        constexpr double rate = 48000.0;
        constexpr int block = 512;

        int typesChecked = 0;
        bool allInRange = true;
        bool allFinite = true;
        bool outputUntouched = true;
        bool allAudible = true;
        bool allBounded = true;

        juce::String quietest, loudestName;
        float quietestPeak = 10.0f, loudestPeak = 0.0f;

        for (const auto& type : phly::core::allModuleTypes())
        {
            ++typesChecked;

            for (int attempt = 0; attempt < 6; ++attempt)
            {
                juce::Random seed (5000 + typesChecked * 31 + attempt);
                const auto values = Randomizer::generate (type, {},
                                                          Randomizer::Mode::randomize, 1.0f, seed);

                // 1) Cikis kazancina dokunulmaz.
                if (values.count ("output") > 0)
                    outputUntouched = false;

                auto module = phly::core::createModule (type.typeId);

                if (module == nullptr)
                    continue;

                for (const auto& [id, value] : values)
                {
                    const auto index = type.indexOf (id);

                    if (index < 0)
                        continue;

                    const auto& descriptor = type.params[(size_t) index];

                    // 2) Degerler kendi araliginda.
                    if (value < descriptor.range.start - 0.001f || value > descriptor.range.end + 0.001f)
                        allInRange = false;

                    module->setParam (index, value);
                }

                // 3) Uretilen ayar SESI OLDURMEMELI ve PATLATMAMALI.
                module->prepare (rate, block);

                juce::AudioBuffer<float> buffer (2, block);
                float peak = 0.0f;
                double phase = 0.0;
                const auto increment = juce::MathConstants<double>::twoPi * 220.0 / rate;

                for (int b = 0; b < 24; ++b)
                {
                    for (int i = 0; i < block; ++i)
                    {
                        const auto sample = 0.4f * (float) std::sin (phase);
                        phase += increment;

                        for (int channel = 0; channel < 2; ++channel)
                            buffer.setSample (channel, i, sample);
                    }

                    module->process (buffer);

                    if (b >= 16)
                        peak = juce::jmax (peak, buffer.getMagnitude (0, block));
                }

                allFinite = allFinite && std::isfinite (peak);

                if (peak < quietestPeak) { quietestPeak = peak; quietest = type.typeId; }
                if (peak > loudestPeak)  { loudestPeak = peak;  loudestName = type.typeId; }

                // Kapi/expander gibi modullerde sessizlik mesru bir sonuctur
                // (esigin altinda kalan sinyal); onlar disinda ses duyulmali.
                const auto mayMute = type.typeId == "gate";

                if (! mayMute && peak < 0.004f)
                    allAudible = false;

                if (peak > 8.0f)
                    allBounded = false;
            }
        }

        std::printf ("  (%d modul x 6 ayar: en sessiz %s %.4f, en gur %s %.2f)\n",
                     typesChecked, quietest.toRawUTF8(), quietestPeak,
                     loudestName.toRawUTF8(), loudestPeak);

        check (typesChecked >= 10, "randomizer: tum modul turleri denendi ("
                                       + juce::String (typesChecked) + ")");
        check (allInRange, "randomizer: degerler parametre araliginda");
        check (outputUntouched, "randomizer: cikis kazancina dokunmaz");
        check (allFinite, "randomizer: cikis sonlu");
        check (allAudible, "randomizer: uretilen ayar sesi oldurmez");
        check (allBounded, "randomizer: uretilen ayar patlamaz");

        // 4) vary: dar sapma + ayni tohum ayni sonuc.
        {
            const auto& type = phly::core::allModuleTypes().front();

            std::map<juce::String, float> current;

            for (const auto& descriptor : type.params)
                current[descriptor.id] = descriptor.defaultValue;

            juce::Random a (77), b (77);
            const auto first = Randomizer::generate (type, current, Randomizer::Mode::vary, 0.2f, a);
            const auto second = Randomizer::generate (type, current, Randomizer::Mode::vary, 0.2f, b);

            check (first == second, "randomizer: ayni tohum ayni sonuc");

            bool narrow = true;

            for (const auto& [id, value] : first)
            {
                const auto index = type.indexOf (id);

                if (index < 0)
                    continue;

                const auto& descriptor = type.params[(size_t) index];

                if (descriptor.kind != phly::core::ParamKind::Knob)
                    continue;

                const auto base = descriptor.range.convertTo0to1 (current.at (id));
                const auto moved = descriptor.range.convertTo0to1 (value);

                if (std::abs (moved - base) > 0.18f * 0.2f + 0.01f)
                    narrow = false;
            }

            check (narrow, "randomizer: vary dar sapmada kalir");
        }

        // 5) Dislama: isaretlenen parametre hic yazilmaz.
        {
            const auto& type = phly::core::allModuleTypes().front();
            juce::Random seed (123);
            auto values = Randomizer::generate (type, {}, Randomizer::Mode::randomize, 1.0f, seed);

            const std::set<juce::String> excluded { type.params.front().id };
            Randomizer::removeExcluded (values, excluded);

            check (values.count (type.params.front().id) == 0,
                   "randomizer: dislanan parametre yazilmaz");
        }
    }

    // --- Özet ------------------------------------------------------------------
    std::printf ("\n%d kontrol, %d basarisiz\n", checkCount, failCount);
    std::printf (failCount == 0 ? "SONUC: GECTI\n" : "SONUC: BASARISIZ\n");

    return failCount == 0 ? 0 : 1;
}
