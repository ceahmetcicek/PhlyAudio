#pragma once

#include <array>
#include <atomic>
#include <cstdint>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

//==============================================================================
/**
    PhlyMotion çekirdeği (Aşama A1).

    Görev: PhlyNest rack'indeki parametreleri ve bant çıkış kazançlarını
    hareket ettiren kaynakları (4 LFO, 1 envelope follower, 4 makro) ve
    bunların route'larını ses iş parçacığında kilitsizce değerlendirmek.

    Tasarım sınırları:
      - Durum sabit boyutludur (en fazla 32 route); ses tarafında ayırma yok.
      - Mesaj iş parçacığı yeni bir `ModulationState` yayınlar; ses iş
        parçacığı blok başında `SpinLock` ile **try-lock** yapar. Kilit doluysa
        bir blok eski snapshot ile çalışır; ses iş parçacığı ASLA beklemez.
      - Route ofsetleri 20 ms yumuşatılır. Kaynaklar 16 örnekte bir (control
        rate) hesaplanır; modüllerin kendi 20 ms yumuşatması devrededir.

    Kaynak kimlikleri (durum dosyalarında kalıcı):
      1..4  : LFO 1..4
      5     : Envelope follower
      6..9  : Macro 1..4

    Route çıktısı **normalize** bir ofsettir (-1..+1). Hedef parametrenin
    gerçek birimine çevirmek RackEngine'in işidir: taban normalize değere
    ofset eklenir, `NormalisableRange` ile geri çevrilir. Böylece logaritmik
    frekans knob'ları da doğru davranır.
*/
namespace phly::core
{
//==============================================================================
constexpr int numLfos = 4;
constexpr int numMacros = 4;
constexpr int maxModulationRoutes = 32;
constexpr int envelopeSourceId = 5;
constexpr int firstMacroSourceId = 6;
constexpr int maxModulationSources = firstMacroSourceId + numMacros - 1;
constexpr int modulationControlInterval = 16;
constexpr double modulationSmoothingSeconds = 0.02;

constexpr float minLfoRateHz = 0.01f;
constexpr float maxLfoRateHz = 20.0f;
constexpr float minDepth = -1.0f;
constexpr float maxDepth = 1.0f;

/** LFO dalga biçimi. Değerler durum dosyasında kalıcıdır. */
enum class LfoShape : int
{
    sine = 0,
    triangle = 1,
    sawUp = 2,
    sawDown = 3,
    square = 4,
    sampleHold = 5
};

/** Tempo senkron bölünmesi: bir LFO turunun kaç vuruş (1/4) sürdüğü. */
enum class SyncDivision : int
{
    quarter = 0,           // 1/4   -> 1 vuruş
    eighth = 1,            // 1/8   -> 1/2 vuruş
    eighthTriplet = 2,     // 1/8T  -> 1/3 vuruş
    sixteenth = 3,         // 1/16  -> 1/4 vuruş
    half = 4,              // 1/2   -> 2 vuruş
    bar = 5,               // 1 bar -> 4 vuruş
    quarterTriplet = 6,    // 1/4T  -> 2/3 vuruş
    sixteenthTriplet = 7   // 1/16T -> 1/6 vuruş
};

/** Bir senkron bölünmesinin vuruş cinsinden uzunluğu. */
float syncDivisionBeats (SyncDivision division) noexcept;

/** Kaynağın görünen adı: "LFO 1" … "LFO 4", "ENV", "MACRO 1" … "MACRO 4". */
inline juce::String sourceName (int sourceId)
{
    if (sourceId >= 1 && sourceId <= numLfos)
        return "LFO " + juce::String (sourceId);

    if (sourceId == envelopeSourceId)
        return "ENV";

    if (sourceId >= firstMacroSourceId && sourceId < firstMacroSourceId + numMacros)
        return "MACRO " + juce::String (sourceId - firstMacroSourceId + 1);

    return {};
}

inline bool isValidModulationSource (int sourceId) noexcept
{
    return sourceId >= 1 && sourceId <= maxModulationSources;
}

inline int lfoSourceId (int index) noexcept { return index + 1; }
inline int macroSourceId (int index) noexcept { return firstMacroSourceId + index; }

//==============================================================================
struct LfoSettings
{
    LfoShape shape = LfoShape::sine;
    float rateHz = 0.5f;            // serbest mod
    bool sync = false;
    SyncDivision division = SyncDivision::quarter;
    float phase = 0.0f;             // 0..1
    float fadeInSeconds = 0.0f;     // 0..5
    bool bipolar = true;            // false: 0..1
};

struct EnvelopeSettings
{
    int bandUid = 0;                // hangi bandın girişi (0 = global/ilk)
    float attackMs = 10.0f;         // 0.1..200
    float releaseMs = 200.0f;       // 1..2000
    float sensitivityDb = 0.0f;     // -24..+24
    float gain = 1.0f;              // 0..4
};

struct ModulationRoute
{
    int sourceId = 1;               // 1..9
    int targetUid = 0;              // slot uid veya band uid
    int paramIndex = 0;             // slot parametresi; band gain için -1
    bool targetIsBandGain = false;
    float depth = 0.0f;             // -1..+1
    bool invert = false;
    bool exponential = false;

    /** Kaynak/hedef kimliği: depth değişince smoother korunur. */
    bool sameIdentity (const ModulationRoute& other) const noexcept
    {
        return sourceId == other.sourceId
            && targetUid == other.targetUid
            && paramIndex == other.paramIndex
            && targetIsBandGain == other.targetIsBandGain;
    }
};

/** Mesaj iş parçacığının yayınladığı sabit boyutlu durum. */
struct ModulationState
{
    std::array<LfoSettings, numLfos> lfos {};
    EnvelopeSettings envelope {};
    std::array<ModulationRoute, maxModulationRoutes> routes {};
    int numRoutes = 0;
    int version = 1;

    /** Aralık dışı değerleri kırpar; geçersiz route'ları atar. */
    ModulationState sanitised() const;
};

/** Ses iş parçacığının RackEngine'e sunduğu aktif route görünümü. */
struct ActiveModulationRoute
{
    int sourceId = 0;
    int targetUid = 0;
    int paramIndex = 0;
    bool targetIsBandGain = false;
    float offset = 0.0f;            // normalize (-1..+1)
};

//==============================================================================
/**
    ModulationEngine — kaynakları ilerletir ve route ofsetlerini yayınlar.

    İş parçacığı sözleşmesi:
      - prepare / reset / setState / setMacroValue / getState: mesaj iş
        parçacığı (prepare host tarafından processBlock ile eşzamanlı
        çağrılmaz).
      - process / copyActiveRoutes / getSourceValue / getRouteOffset: ses iş
        parçacığı. `getSourceValue` ve `getRouteOffset` atomiktir; UI de
        okuyabilir.
*/
class ModulationEngine
{
public:
    ModulationEngine();
    ~ModulationEngine() = default;

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    /** Yeni snapshot yayınlar; aralık dışı değerler kırpılır. */
    void setState (const ModulationState& newState);

    /** Son yayınlanan snapshot'ın kopyası (mesaj iş parçacığı). */
    ModulationState getState() const;

    void setMacroValue (int index, float value01) noexcept;
    float getMacroValue (int index) const noexcept;

    /** Ses iş parçacığı: blok başına bir kez. `envelopeInput` mono ve
        `numSamples` uzunluğundadır; null ise sessizlik kabul edilir. */
    void process (int numSamples, double bpm, double ppq, bool isPlaying,
                  const float* envelopeInput = nullptr) noexcept;

    /** Ses iş parçacığı: envelope follower'ın dinlediği bant uid'si
        (0 = global rack girişi). RackEngine pre-chain girişini seçer. */
    int getEnvelopeBandUid() const noexcept { return envelopeBandUid; }

    /** UI göstergesi: kaynak değeri (LFO bipolar -1..1, diğerleri 0..1). */
    float getSourceValue (int sourceId) const noexcept;

    /** UI göstergesi: route ofseti (normalize). */
    float getRouteOffset (int routeIndex) const noexcept;

    /** Ses iş parçacığı: silinmekte olan route'lar sıfıra inene kadar dahil
        edilir. `dest` en az `capacity` eleman tutmalıdır. */
    int copyActiveRoutes (ActiveModulationRoute* dest, int capacity) const noexcept;

private:
    struct LfoRuntime
    {
        double phase = 0.0;
        double elapsedSamples = 0.0;
    };

    struct EnvelopeRuntime
    {
        float value = 0.0f;
        float attackCoeff = 0.99f;
        float releaseCoeff = 0.999f;
    };

    struct RouteRuntime
    {
        bool active = false;
        bool releasing = false;
        bool metadataValid = false;
        int sourceId = 0;
        int targetUid = 0;
        int paramIndex = 0;
        bool targetIsBandGain = false;
        juce::SmoothedValue<float> smoother;
    };

    void syncState (const ModulationState& state) noexcept;
    void resetTransport (const ModulationState& state, double ppq) noexcept;
    float evaluateLfo (const LfoSettings& settings, LfoRuntime& runtime, int lfoIndex,
                       double bpm, double ppq, int sampleOffset, bool isPlaying) noexcept;
    void advanceLfo (const LfoSettings& settings, LfoRuntime& runtime,
                     int numSamples, double bpm) noexcept;
    float shapeValue (LfoShape shape, float wrappedPhase, double absolutePhase,
                      int lfoIndex) const noexcept;
    void updateEnvelope (const EnvelopeSettings& settings, const float* input,
                         int numSamples) noexcept;

    double sampleRate = 48000.0;
    int maxBlockSize = 512;

    mutable juce::SpinLock stateLock;
    ModulationState sharedState;   // mesaj yazar, ses try-lock ile kopyalar
    ModulationState currentState;  // ses tarafının son kullandığı kopya

    std::array<LfoRuntime, numLfos> lfoRuntime {};
    EnvelopeRuntime envelopeRuntime {};
    int envelopeBandUid = 0;
    std::array<RouteRuntime, maxModulationRoutes> routeRuntime {};
    bool wasPlaying = false;

    std::array<std::atomic<float>, maxModulationSources + 1> sourceValues {};
    std::array<std::atomic<float>, maxModulationRoutes> routeOffsets {};
    std::array<std::atomic<float>, numMacros> macroValues {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModulationEngine)
};
} // namespace phly::core
