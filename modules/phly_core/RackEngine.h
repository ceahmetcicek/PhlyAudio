#pragma once

#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_events/juce_events.h>

#include "Modulation.h"
#include "PhlyModule.h"

namespace phly::core
{
//==============================================================================
/** Bir slotun ses motoruna bakan tarifi (mesaj iş parçacığı üretir).

    Bu liste, durum ağacındaki (bkz. PluginProcessor) SLOT düğümlerinin ses
    tarafındaki izdüşümüdür: yapı her değiştiğinde yeniden üretilir. */
struct SlotRecipe
{
    int uid = 0;                     // slot kimliği (durum ağacıyla eşleşir)
    juce::String typeId;             // "gain" / "width" / "filter"
    bool bypassed = false;
    std::vector<float> paramValues;  // modül tanımındaki sırayla
};

/** Bir frekans bandının tarifi: üst kenar (crossover) + solo/mute + zinciri.
    Bantlar alçaktan yükseğe sıralıdır; son bandın `splitHz` değeri
    kullanılmaz (üst kenarı spektrumun sonudur). */
struct BandRecipe
{
    int uid = 0;                     // bant kimliği (durum ağacıyla eşleşir)
    float splitHz = 1000.0f;         // üst kenar: bu bant ile bir sonraki arası
    bool solo = false;
    bool mute = false;
    float gainDb = 0.0f;             // bandın çıkış kazancı (v0.5)
    std::vector<SlotRecipe> slots;   // bandın seri zinciri
};

//==============================================================================
/**
    RackEngine — PhlyNest'in ses motoru (Aşama 7b; çok bantlı: v0.2).

    Görev: sinyali en fazla 5 frekans bandına ayırmak (Multipass tarzı), her
    bandı kendi seri zincirinde (modül sayısı sınırsız) işlemek ve bantları
    yeniden toplamak; yapı değişimlerini (ekle / çıkar / sırala / bypass /
    bant ekle-sil) çalarken TIK YAPMADAN uygulamak.

    Bant ayırma: Linkwitz-Riley 4. derece (24 dB/oct) crossover'lar. Her alt
    banda, üstündeki crossover'ların allpass eşleniği de uygulanır; böylece
    bantlar işlenmeden toplandığında genlik tepkisi DÜZDÜR (yalnızca faz
    döner). Tek bantlı yapı crossover kullanmaz: v0.1'deki seri rack ile
    örnek-örnek aynıdır.

    Nasıl çalışır (büyük resim):
      - Önceden ayrılmış bir "yapı tamponları" havuzu vardır. Ses iş
        parçacığı ASLA bellek ayırmaz ve kilit kullanmaz.
      - Yapı değişince MESAJ iş parçacığı boş bir tamponda yeni yapıyı
        (bantlar + modül örnekleri + crossover'lar) sessizce kurar ve
        `pendingIdx` ile yayınlar.
      - Ses iş parçacığı bekleyeni yalnızca SÜREN BİR GEÇİŞ YOKKEN devralır;
        eski yapıdan yeni yapıya 20 ms DOĞRUSAL crossfade yapar. Eski yapı
        fade bitince serbest bırakılır.
      - Ara istekler kendiliğinden birleşir: yalnızca en son tarif çalınır.
        Böylece hızlı art arda düzenlemelerde bile geçişler üst üste binemez:
        tık oluşamaz.

    Yapı SAYILMAYAN canlı değerler (atomik; ses tarafında 20 ms yumuşatılır):
      - modül parametreleri (`setSlotParam`, modülün kendi yumuşatıcısı),
      - crossover frekansları (`setBandSplit`, çarpımsal yumuşatma),
      - bant solo/mute ve çıkış kazancı (`setBandSoloMute`, `setBandGain`;
        bant kazancı yumuşatması).
    Bekleyen bir yeniden kurma, en güncel değerleri `lastBands` üzerinden alır.

    İş parçacığı sözleşmesi:
      - prepare / setBands / setRecipes / setSlotParam / setBandSplit /
        setBandSoloMute: mesaj iş parçacığı (host prepare'ı processBlock ile
        eşzamanlı çağırmaz).
      - process: ses iş parçacığı.
*/
class RackEngine final : private juce::Timer
{
public:
    // Bant başına modül sayısı sınırsızdır: zincirler mesaj iş parçacığında
    // kurulur, ses tarafı yalnızca hazır listeyi okur (bellek ayırmaz).
    static constexpr int maxBands = 5;

    /** Crossover sınırları: kenar frekansları ve komşu crossover'lar
        arası en küçük oran (1 oktav). İşlemci bu sınırlara kırpar. */
    static constexpr float minSplitHz   = 30.0f;
    static constexpr float maxSplitHz   = 15000.0f;
    static constexpr float minSplitRatio = 2.0f;

    /** Crossfade süresi (saniye) — marka standardı: 20 ms yumuşatma. */
    static constexpr double crossfadeSeconds = 0.02;

    RackEngine();
    ~RackEngine() override;

    //--- Mesaj iş parçacığı ---------------------------------------------------

    /** prepareToPlay'den: scratch tamponlarını ayırır ve son tarifi geçişsiz
        (fade'siz) kurar; host bu çağrı sırasında ses işlemez. */
    void prepare (double sampleRate, int maxBlockSize, int maxChannels);

    /** Bant yapısını günceller. Bir fade ya da okunmamış bir bekleyen
        sürüyorsa kısa süre sonra kendiliğinden yeniden denenir; o arada
        gelen istekler birleşir (son istek kazanır). */
    void setBands (std::vector<BandRecipe> newBands);

    /** Tek bantlı kısayol (v0.1 seri rack davranışı; testler bunu kullanır). */
    void setRecipes (std::vector<SlotRecipe> newRecipes);

    /** Slot parametresini canlıya yazar (yapı DEĞİL). uid ile eşleşen tüm
        modül örneklerine atomik yazılır; bekleyen tarif de güncellenir. */
    void setSlotParam (int uid, int paramIndex, float value);

    /** Slot parametresini YALNIZCA çalan/solan yapıya yazar (ses iş parçacığı).
        DAW otomasyonu her blokta çağırır: tarif listesine dokunmaz, bellek
        ayırmaz. Yeniden kurma sürerken yeni yapı ağaçtan değerleri alır. */
    void setSlotParamLive (int uid, int paramIndex, float value) noexcept;

    /** Bandın üst kenarını (crossover) canlıya yazar (yapı DEĞİL). */
    void setBandSplit (int bandUid, float splitHz);

    /** Bandın solo/mute durumunu canlıya yazar (yapı DEĞİL; tıksız). */
    void setBandSoloMute (int bandUid, bool solo, bool mute);

    /** Bandın çıkış kazancını (dB) canlıya yazar (yapı DEĞİL; tıksız). */
    void setBandGain (int bandUid, float gainDb);

    /** PhlyMotion durumunu yayınlar (mesaj iş parçacığı). Ses tarafı bir
        sonraki blokta devralır; route silme 20 ms'de sıfıra iner. */
    void setModulationState (const phly::core::ModulationState& state);

    /** Host transport bilgisi (ses iş parçacığı bloğun başında çağırır). */
    void setTransport (double bpm, double ppq, bool isPlaying) noexcept;

    /** PhlyMotion motoru (makro değerleri, test gözlemi). */
    phly::core::ModulationEngine& getModulationEngine() noexcept { return modulation; }
    const phly::core::ModulationEngine& getModulationEngine() const noexcept { return modulation; }

    /** Slotun kazanç azaltımı göstergesi (dB, pozitif; arayüz için). Çalan
        ve (fade sırasında) solan yapılardaki örneklerin en büyüğü. */
    float getSlotGainReduction (int uid) const;

    /** Tanı: okunmamış bir bekleyen ya da süren bir fade var mı? */
    bool isTransitionActive() const noexcept;

    //--- Ses iş parçacığı -----------------------------------------------------

    void process (juce::AudioBuffer<float>& buffer);

private:
    //==========================================================================
    // Havuz boyu: aynı anda en fazla {çalan} + {fade kaynağı} + {yayınlanmış
    // bekleyen} + {kurulmakta olan} = 4 tampon meşgul olabilir; 1 emniyet payı.
    static constexpr int numBuffers = 5;

    // Crossover frekansı bu aralıkla (örnek) güncellenir; arada sabit kalır.
    static constexpr int splitUpdateInterval = 32;

    // PhlyMotion kontrolü bu kuantumda uygulanır (1.33 ms @ 48 kHz).
    static constexpr int modulationQuantum = 64;

    // Bant çıkış kazancı aralığı (dB); modülasyon normalize edilir.
    static constexpr float minBandGainDb = -24.0f;
    static constexpr float maxBandGainDb = 12.0f;

    using Crossover4 = juce::dsp::LinkwitzRileyFilter<float>;

    struct Slot
    {
        int uid = 0;
        std::unique_ptr<phly::core::Module> module;
        bool bypassed = false;
    };

    struct Band
    {
        int uid = 0;
        std::vector<Slot> slots; // seri zincir sırası

        // Canlı değerler (mesaj yazar, ses okur):
        std::atomic<float> splitHz { 1000.0f };
        std::atomic<bool> solo { false };
        std::atomic<bool> mute { false };
        std::atomic<float> gainDb { 0.0f };
        std::atomic<float> modOffsetNormalized { 0.0f }; // PhlyMotion (-1..+1)

        // Ses tarafı: solo/mute + çıkış kazancı (20 ms doğrusal yumuşatma).
        juce::SmoothedValue<float> gain { 1.0f };
    };

    /** Bant j ile j+1 arasındaki ayırıcı + alt bantların faz eşleyicileri. */
    struct Crossover
    {
        Crossover4 split;                              // alçak/yüksek ayırıcı
        std::array<Crossover4, maxBands - 1> allpass;  // [k]: bant k (< j) için
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> frequency { 1000.0f };
    };

    /** Tek bir yapı: bantlar + crossover'lar (havuzdaki bir tampon). */
    struct Layout
    {
        int numBands = 0; // 0 = boş yapı (kuru geçiş)
        std::array<Band, maxBands> bands;
        std::array<Crossover, maxBands - 1> crossovers;
    };

    /** PhlyMotion'un son kuantumda yazdığı hedef (yalnızca ses tarafı). */
    struct ModulationTarget
    {
        int uid = 0;
        int paramIndex = 0;
        bool bandGain = false;
    };

    //--- Ses tarafı -----------------------------------------------------------
    void processChunk (juce::AudioBuffer<float>& buffer, int startSample, int numSamples);
    void processLayoutInto (int layoutIndex, const juce::AudioBuffer<float>& source,
                            juce::AudioBuffer<float>& dest);
    void splitIntoBands (Layout& layout, const juce::AudioBuffer<float>& source, int numChannels);
    void captureEnvelopeInput (const juce::AudioBuffer<float>& bandAudio, int numSamples) noexcept;
    static void processChain (Band& band, juce::AudioBuffer<float>& audio);
    static void updateBandGainTargets (Layout& layout);
    void applyModulation (int numSamples, double bpm, double ppq, bool isPlaying,
                          const float* envelopeInput);
    void clearAppliedModulationTargets() noexcept;
    void consumePending();
    void finishFade();

    //--- Mesaj tarafı ---------------------------------------------------------
    bool tryApplyPendingBands(); // uygulandıysa true
    int  pickFreeBuffer();
    void buildLayout (int bufferIndex, const std::vector<BandRecipe>& recipes);
    void timerCallback() override;

    //==========================================================================
    // Yapı havuzu: yalnızca mesaj tarafı kurar/yıkar; ses tarafı okur.
    std::array<Layout, numBuffers> layouts;
    std::array<std::atomic<bool>, numBuffers> busy {};

    // Yayın kanalı (mesaj -> ses): hazır yapının indeksi; -1 = bekleyen yok.
    std::atomic<int> pendingIdx { -1 };

    // Ses tarafı referansları (yalnızca ses iş parçacığı yazar):
    int  currentIdx = -1;   // çalan yapı
    int  fadeFromIdx = -1;  // crossfade kaynağı (-1 = kuru / passthrough)
    int  fadePos = 0;       // crossfade ilerlemesi (örnek)
    int  fadeLength = 1;    // crossfade uzunluğu (örnek)
    bool fadeActive = false;

    // Geçiş durumu (ses yazar, mesaj okur; tanı amaçlı).
    std::atomic<bool> fadeRunning { false };

    // Mesaj tarafı durumu:
    std::vector<BandRecipe> lastBands;
    bool bandsDirty = false;

    // Hazırlık bilgisi (mesaj tarafı yazar/okur; yapı kurma bunu kullanır):
    std::atomic<double> preparedSampleRate { 0.0 };
    std::atomic<int> preparedBlockSize { 0 };
    std::atomic<int> preparedChannels { 0 };

    // PhlyMotion: LFO/envelope/makro + route değerlendiricisi.
    phly::core::ModulationEngine modulation;

    // Önceki kuantumda yazılan hedefler: yalnızca bunlar sıfırlanır.
    std::array<ModulationTarget, phly::core::maxModulationRoutes> appliedModulationTargets {};
    int numAppliedModulationTargets = 0;

    // Host transport (ses iş parçacığı bloğun başında okur).
    std::atomic<double> transportBpm { 120.0 };
    std::atomic<double> transportPpq { 0.0 };
    std::atomic<bool> transportPlaying { false };

    // Scratch tamponları: yalnızca prepare'da ayrılır; ses tarafı yazar/okur.
    juce::AudioBuffer<float> scratchA, scratchB;
    juce::AudioBuffer<float> envelopeScratch; // mono envelope girişi
    std::array<juce::AudioBuffer<float>, maxBands> bandScratch;
    int scratchCapacity = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RackEngine)
};
} // namespace phly::core
