// ==============================================================================
// ModulationTest — PhlyMotion çekirdeğinin (Aşama A1) başsız doğrulaması.
//
// Ne kanıtlar?
//   1) LFO dalga biçimleri, bipolar/unipolar, fade-in ve 1 Hz aralığı.
//   2) Tempo senkronu (1/4, 1/8) ve transport durunca serbest akış.
//   3) Envelope follower attack/release, sensitivity ve gain.
//   4) Makro kaynakları; route depth, invert, exponential eğri.
//   5) Snapshot sanitizasyonu, 32 route sınırı, geçersiz route atma.
//   6) Route ekleme/silme ve depth değişiminde 20 ms yumuşatma (tık yok).
//   7) NaN/Inf güvenliği ve reset davranışı.
// ==============================================================================

#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <vector>

#include "Modulation.h"

namespace
{
using namespace phly::core;

constexpr double testSampleRate = 48000.0;
constexpr int    testBlockSize  = 512;

int checkCount = 0;
int failCount  = 0;

void check (bool ok, const juce::String& what)
{
    ++checkCount;
    std::printf ("  [%s] %s\n", ok ? "OK  " : "FAIL", what.toRawUTF8());

    if (! ok)
        ++failCount;
}

bool near (float value, float expected, float tolerance = 0.01f)
{
    return std::abs (value - expected) <= tolerance;
}

ModulationState makeLfoState (LfoShape shape, float phase, float rateHz = 0.01f,
                              bool bipolar = true)
{
    ModulationState state;
    state.lfos[0].shape = shape;
    state.lfos[0].phase = phase;
    state.lfos[0].rateHz = rateHz;
    state.lfos[0].bipolar = bipolar;
    state.lfos[0].fadeInSeconds = 0.0f;
    return state;
}

void addRoute (ModulationState& state, int sourceId, int targetUid, int paramIndex,
               float depth, bool invert = false, bool exponential = false,
               bool bandGain = false)
{
    auto& route = state.routes[(size_t) state.numRoutes++];
    route.sourceId = sourceId;
    route.targetUid = targetUid;
    route.paramIndex = bandGain ? -1 : paramIndex;
    route.depth = depth;
    route.invert = invert;
    route.exponential = exponential;
    route.targetIsBandGain = bandGain;
}

/** Blokları host gibi işler; transport çalıyorsa ppq'yu ilerletir. */
void processBlocks (ModulationEngine& engine, int totalSamples,
                    double bpm = 120.0, double ppq = 0.0, bool playing = false,
                    const float* input = nullptr)
{
    int processed = 0;

    while (processed < totalSamples)
    {
        const int length = juce::jmin (testBlockSize, totalSamples - processed);

        engine.process (length, bpm, ppq, playing,
                        input != nullptr ? input + processed : nullptr);

        if (playing)
            ppq += ((double) length / testSampleRate) * (bpm / 60.0);

        processed += length;
    }
}

float sourceAfter (const ModulationState& state, int numSamples = 16)
{
    ModulationEngine engine;
    engine.prepare (testSampleRate, testBlockSize);
    engine.setState (state);
    engine.process (numSamples, 120.0, 0.0, false);
    return engine.getSourceValue (lfoSourceId (0));
}

//==============================================================================
void testSanitise()
{
    std::printf ("\nSanitizasyon / kaynak kimlikleri\n");

    ModulationState state;
    auto clean = state.sanitised();

    check (clean.numRoutes == 0, "varsayilan durumda route yok");
    check (near (clean.lfos[0].rateHz, 0.5f), "varsayilan LFO hizi 0.5 Hz");

    state.lfos[0].rateHz = 1000.0f;
    state.lfos[0].phase = -0.25f;
    state.lfos[0].fadeInSeconds = 10.0f;
    state.envelope.attackMs = 0.0f;
    state.envelope.releaseMs = 5000.0f;
    state.envelope.gain = 9.0f;
    state.routes[0].sourceId = 99;
    state.routes[0].targetUid = 1;
    state.numRoutes = 1;

    clean = state.sanitised();

    check (near (clean.lfos[0].rateHz, 20.0f), "LFO hizi 20 Hz'e kirpilir");
    check (near (clean.lfos[0].phase, 0.75f), "negatif faz 0..1 araligina sarilir");
    check (near (clean.lfos[0].fadeInSeconds, 5.0f), "fade-in 5 s'ye kirpilir");
    check (near (clean.envelope.attackMs, 0.1f), "attack 0.1 ms'ye kirpilir");
    check (near (clean.envelope.releaseMs, 2000.0f), "release 2000 ms'ye kirpilir");
    check (near (clean.envelope.gain, 4.0f), "envelope gain 4'e kirpilir");
    check (clean.numRoutes == 0, "gecersiz kaynakli route atilir");

    state.routes[0].sourceId = 1;
    state.routes[0].targetUid = 0;
    clean = state.sanitised();
    check (clean.numRoutes == 0, "hedefi olmayan route atilir");

    state.routes[0].targetUid = 7;
    state.routes[0].depth = 5.0f;
    clean = state.sanitised();
    check (clean.numRoutes == 1 && near (clean.routes[0].depth, 1.0f),
           "route depth +1'e kirpilir");

    check (lfoSourceId (0) == 1 && lfoSourceId (3) == 4, "LFO kaynak kimlikleri 1..4");
    check (macroSourceId (0) == 6 && macroSourceId (3) == 9, "makro kimlikleri 6..9");
    check (isValidModulationSource (envelopeSourceId), "envelope kimligi 5 gecerli");
    check (! isValidModulationSource (0) && ! isValidModulationSource (10),
           "0 ve 10 gecersiz kaynak");
}

//==============================================================================
void testWaveforms()
{
    std::printf ("\nLFO dalga bicimleri\n");

    check (near (sourceAfter (makeLfoState (LfoShape::sine, 0.25f)), 1.0f),
           "sine 0.25 fazinda +1");
    check (near (sourceAfter (makeLfoState (LfoShape::sine, 0.5f)), 0.0f),
           "sine 0.5 fazinda 0");
    check (near (sourceAfter (makeLfoState (LfoShape::sine, 0.75f)), -1.0f),
           "sine 0.75 fazinda -1");

    check (near (sourceAfter (makeLfoState (LfoShape::sine, 0.25f, 0.01f, false)), 1.0f),
           "unipolar sine 0.25 fazinda 1");
    check (near (sourceAfter (makeLfoState (LfoShape::sine, 0.75f, 0.01f, false)), 0.0f),
           "unipolar sine 0.75 fazinda 0");

    check (near (sourceAfter (makeLfoState (LfoShape::triangle, 0.0f)), -1.0f),
           "triangle 0 fazinda -1");
    check (near (sourceAfter (makeLfoState (LfoShape::triangle, 0.5f)), 1.0f),
           "triangle 0.5 fazinda +1");
    check (near (sourceAfter (makeLfoState (LfoShape::triangle, 0.25f)), 0.0f),
           "triangle 0.25 fazinda 0");

    check (near (sourceAfter (makeLfoState (LfoShape::sawUp, 0.0f)), -1.0f),
           "saw up 0 fazinda -1");
    check (near (sourceAfter (makeLfoState (LfoShape::sawUp, 0.5f)), 0.0f),
           "saw up 0.5 fazinda 0");
    check (near (sourceAfter (makeLfoState (LfoShape::sawDown, 0.0f)), 1.0f),
           "saw down 0 fazinda +1");
    check (near (sourceAfter (makeLfoState (LfoShape::square, 0.0f)), 1.0f),
           "square ilk yarida +1");
    check (near (sourceAfter (makeLfoState (LfoShape::square, 0.6f)), -1.0f),
           "square ikinci yarida -1");

    ModulationEngine engine;
    engine.prepare (testSampleRate, testBlockSize);
    engine.setState (makeLfoState (LfoShape::sine, 0.0f, 1.0f));

    float minimum = 1.0f;
    float maximum = -1.0f;

    for (int i = 0; i < 3000; ++i)
    {
        engine.process (16, 120.0, 0.0, false);
        const float value = engine.getSourceValue (lfoSourceId (0));
        minimum = juce::jmin (minimum, value);
        maximum = juce::jmax (maximum, value);
    }

    check (minimum < -0.97f && maximum > 0.97f,
           "1 Hz sine tam -1..+1 araligini tarar");
    check (std::isfinite (minimum) && std::isfinite (maximum),
           "LFO cikisi NaN/Inf degil");
}

void testSampleHold()
{
    std::printf ("\nSample & hold\n");

    ModulationEngine engine;
    engine.prepare (testSampleRate, testBlockSize);
    engine.setState (makeLfoState (LfoShape::sampleHold, 0.0f, 1.0f));

    engine.process (16, 120.0, 0.0, false);
    const float first = engine.getSourceValue (lfoSourceId (0));

    processBlocks (engine, 52800, 120.0, 0.0, false);
    const float second = engine.getSourceValue (lfoSourceId (0));

    check (std::abs (first) <= 1.0f && std::abs (second) <= 1.0f,
           "sample & hold -1..+1 araliginda");
    check (std::abs (second - first) > 1.0e-4f,
           "sample & hold her turda yeni deger uretir");
}

//==============================================================================
void testTempoSync()
{
    std::printf ("\nTempo senkronu\n");

    auto quarter = makeLfoState (LfoShape::sine, 0.0f);
    quarter.lfos[0].sync = true;
    quarter.lfos[0].division = SyncDivision::quarter;

    ModulationEngine engine;
    engine.prepare (testSampleRate, testBlockSize);
    engine.setState (quarter);
    engine.process (6000, 120.0, 0.0, true);

    check (engine.getSourceValue (lfoSourceId (0)) > 0.97f,
           "120 BPM 1/4 = 2 Hz (0.125 s'de tepe)");

    auto eighth = makeLfoState (LfoShape::sine, 0.0f);
    eighth.lfos[0].sync = true;
    eighth.lfos[0].division = SyncDivision::eighth;

    ModulationEngine engine2;
    engine2.prepare (testSampleRate, testBlockSize);
    engine2.setState (eighth);
    engine2.process (3000, 120.0, 0.0, true);

    check (engine2.getSourceValue (lfoSourceId (0)) > 0.97f,
           "120 BPM 1/8 = 4 Hz (0.0625 s'de tepe)");

    ModulationEngine engine3;
    engine3.prepare (testSampleRate, testBlockSize);
    engine3.setState (quarter);
    engine3.process (6000, 120.0, 0.0, false);

    check (engine3.getSourceValue (lfoSourceId (0)) > 0.97f,
           "transport durunca senkron LFO serbest akar");
}

void testFadeIn()
{
    std::printf ("\nLFO fade-in\n");

    auto state = makeLfoState (LfoShape::sine, 0.25f);
    state.lfos[0].fadeInSeconds = 1.0f;

    ModulationEngine engine;
    engine.prepare (testSampleRate, testBlockSize);
    engine.setState (state);

    engine.process (16, 120.0, 0.0, false);
    check (std::abs (engine.getSourceValue (lfoSourceId (0))) < 0.001f,
           "fade-in basinda kaynak sifir");

    engine.process (23984, 120.0, 0.0, false);
    check (near (engine.getSourceValue (lfoSourceId (0)), 0.5f, 0.02f),
           "1 s fade-in yarisinda kaynak ~0.5");

    engine.process (24000, 120.0, 0.0, false);
    check (near (engine.getSourceValue (lfoSourceId (0)), 1.0f, 0.01f),
           "fade-in sonunda kaynak tam");
}

//==============================================================================
void testEnvelope()
{
    std::printf ("\nEnvelope follower\n");

    ModulationState state;
    state.envelope.attackMs = 10.0f;
    state.envelope.releaseMs = 100.0f;
    state.envelope.sensitivityDb = 0.0f;
    state.envelope.gain = 1.0f;

    std::vector<float> ones (9600, 1.0f);
    std::vector<float> silence (9600, 0.0f);

    ModulationEngine engine;
    engine.prepare (testSampleRate, testBlockSize);
    engine.setState (state);
    engine.process (480, 120.0, 0.0, false, ones.data());
    engine.process (16, 120.0, 0.0, false, ones.data() + 480);

    check (near (engine.getSourceValue (envelopeSourceId), 0.632f, 0.07f),
           "10 ms attack sonrasi ~%63");

    ModulationEngine releaseEngine;
    releaseEngine.prepare (testSampleRate, testBlockSize);
    releaseEngine.setState (state);
    releaseEngine.process (9600, 120.0, 0.0, false, ones.data());
    releaseEngine.process (4800, 120.0, 0.0, false, silence.data());
    releaseEngine.process (16, 120.0, 0.0, false, silence.data() + 4800);

    check (near (releaseEngine.getSourceValue (envelopeSourceId), 0.368f, 0.08f),
           "100 ms release sonrasi ~%37");

    auto sensitive = state;
    sensitive.envelope.attackMs = 1.0f;
    sensitive.envelope.sensitivityDb = 20.0f;

    std::vector<float> quiet (4800, 0.1f);
    ModulationEngine sensitiveEngine;
    sensitiveEngine.prepare (testSampleRate, testBlockSize);
    sensitiveEngine.setState (sensitive);
    sensitiveEngine.process (4800, 120.0, 0.0, false, quiet.data());

    check (sensitiveEngine.getSourceValue (envelopeSourceId) > 0.95f,
           "+20 dB sensitivity 0.1 girisi ~1 yapar");

    auto muted = state;
    muted.envelope.gain = 0.0f;

    ModulationEngine mutedEngine;
    mutedEngine.prepare (testSampleRate, testBlockSize);
    mutedEngine.setState (muted);
    mutedEngine.process (4800, 120.0, 0.0, false, ones.data());

    check (near (mutedEngine.getSourceValue (envelopeSourceId), 0.0f),
           "envelope gain 0 kaynagi sifirlar");
}

//==============================================================================
void testRoutes()
{
    std::printf ("\nMakro ve route'lar\n");

    ModulationEngine macroEngine;
    macroEngine.prepare (testSampleRate, testBlockSize);
    macroEngine.setMacroValue (0, 0.75f);

    check (near (macroEngine.getSourceValue (macroSourceId (0)), 0.75f),
           "makro degeri kaynak olarak okunur");

    auto state = makeLfoState (LfoShape::sine, 0.25f);
    addRoute (state, 1, 42, 3, 0.5f);

    ModulationEngine engine;
    engine.prepare (testSampleRate, testBlockSize);
    engine.setState (state);
    processBlocks (engine, 4800);

    check (near (engine.getRouteOffset (0), 0.5f, 0.02f),
           "depth 0.5 route ofseti ~0.5");

    state.numRoutes = 0;
    addRoute (state, 1, 42, 3, 0.0f);
    engine.setState (state);
    processBlocks (engine, 4800);
    check (near (engine.getRouteOffset (0), 0.0f), "depth 0 ofseti sifir");

    state.routes[0].depth = 0.5f;
    state.routes[0].invert = true;
    engine.setState (state);
    processBlocks (engine, 4800);
    check (near (engine.getRouteOffset (0), -0.5f, 0.02f), "invert isareti cevirir");

    ModulationState expState;
    addRoute (expState, macroSourceId (0), 9, 1, 1.0f, false, true);
    ModulationEngine expEngine;
    expEngine.prepare (testSampleRate, testBlockSize);
    expEngine.setMacroValue (0, 0.5f);
    expEngine.setState (expState);
    processBlocks (expEngine, 4800);

    check (near (expEngine.getRouteOffset (0), 0.25f, 0.02f),
           "exponential egri 0.5 -> 0.25");

    ModulationState two = makeLfoState (LfoShape::sine, 0.25f);
    addRoute (two, 1, 42, 3, 0.3f);
    addRoute (two, 1, 43, 4, 0.2f);

    ModulationEngine twoEngine;
    twoEngine.prepare (testSampleRate, testBlockSize);
    twoEngine.setState (two);
    processBlocks (twoEngine, 4800);

    check (near (twoEngine.getRouteOffset (0), 0.3f, 0.02f)
           && near (twoEngine.getRouteOffset (1), 0.2f, 0.02f),
           "iki route bagimsiz ofset uretir");

    ActiveModulationRoute active[4] {};
    const int activeCount = twoEngine.copyActiveRoutes (active, 4);

    check (activeCount == 2, "copyActiveRoutes iki route verir");
    check (active[0].targetUid == 42 && active[0].paramIndex == 3,
           "aktif route hedefi dogru");
    check (near (active[0].offset, 0.3f, 0.02f), "aktif route ofseti dogru");

    ModulationState full;
    for (int i = 0; i < maxModulationRoutes; ++i)
        addRoute (full, 1, 100 + i, 0, 0.5f);

    const auto fullClean = full.sanitised();
    check (fullClean.numRoutes == maxModulationRoutes,
           "32 route siniri korunur");

    full.routes[0].depth = 9.0f;
    const auto clamped = full.sanitised();
    check (near (clamped.routes[0].depth, 1.0f), "route depth siniri uygulanir");
}

void testRouteSmoothingAndRemoval()
{
    std::printf ("\nRoute yumusatma / silme\n");

    ModulationState state = makeLfoState (LfoShape::sine, 0.25f);
    addRoute (state, 1, 42, 3, 0.5f);

    ModulationEngine engine;
    engine.prepare (testSampleRate, testBlockSize);
    engine.setState (state);
    processBlocks (engine, 4800);

    check (near (engine.getRouteOffset (0), 0.5f, 0.02f),
           "route 20 ms icinde hedefe oturur");

    state.routes[0].depth = -0.5f;
    engine.setState (state);
    engine.process (1, 120.0, 0.0, false);

    check (engine.getRouteOffset (0) > 0.45f,
           "depth isaret degisiminde tek ornekte sicrama yok");

    processBlocks (engine, 4800);
    check (near (engine.getRouteOffset (0), -0.5f, 0.02f),
           "depth degisimi sonunda yeni hedefe oturur");

    ModulationState empty;
    engine.setState (empty);
    processBlocks (engine, 960);

    check (std::abs (engine.getRouteOffset (0)) < 0.02f,
           "route silinince 20 ms'de sifira iner");

    ActiveModulationRoute active[4] {};
    check (engine.copyActiveRoutes (active, 4) == 0,
           "silinen route yayindan cikar");
}

//==============================================================================
void testTransportReset()
{
    std::printf ("\nTransport baslangici / reset\n");

    ModulationEngine engine;
    engine.prepare (testSampleRate, testBlockSize);
    engine.setState (makeLfoState (LfoShape::sine, 0.0f, 1.0f));

    processBlocks (engine, 12000, 120.0, 0.0, false);
    check (engine.getSourceValue (lfoSourceId (0)) > 0.9f,
           "serbest LFO 0.25 s'de tepeye yaklasir");

    engine.process (16, 120.0, 0.0, true);
    check (std::abs (engine.getSourceValue (lfoSourceId (0))) < 0.01f,
           "transport baslayinca faz sifirlanir");

    ModulationState state = makeLfoState (LfoShape::sine, 0.25f);
    addRoute (state, 1, 42, 3, 0.5f);

    ModulationEngine routeEngine;
    routeEngine.prepare (testSampleRate, testBlockSize);
    routeEngine.setState (state);
    processBlocks (routeEngine, 4800);
    routeEngine.reset();

    check (near (routeEngine.getRouteOffset (0), 0.0f),
           "reset route ofsetini sifirlar");
    check (near (routeEngine.getSourceValue (lfoSourceId (0)), 0.0f),
           "reset LFO kaynagini sifirlar");
}

void testMacrosAndState()
{
    std::printf ("\nMakro / snapshot\n");

    ModulationState state = makeLfoState (LfoShape::triangle, 0.25f);
    addRoute (state, 1, 77, 2, 0.4f);

    ModulationEngine engine;
    engine.prepare (testSampleRate, testBlockSize);
    engine.setState (state);

    const auto readback = engine.getState();
    check (readback.numRoutes == 1, "getState route sayisini korur");
    check (readback.routes[0].targetUid == 77, "getState hedef uid'yi korur");
    check (readback.lfos[0].shape == LfoShape::triangle, "getState LFO seklini korur");

    engine.setMacroValue (0, 1.5f);
    check (near (engine.getMacroValue (0), 1.0f), "makro 1'e kirpilir");

    engine.setMacroValue (0, std::numeric_limits<float>::quiet_NaN());
    check (near (engine.getMacroValue (0), 0.0f), "NaN makro sifira cevrilir");

    check (near (engine.getSourceValue (999), 0.0f), "gecersiz kaynak sifir");
    check (near (engine.getRouteOffset (-1), 0.0f), "gecersiz route indeksi sifir");
}

void testSafety()
{
    std::printf ("\nGuvenlik\n");

    ModulationState state;
    state.envelope.attackMs = 10.0f;
    state.lfos[0].rateHz = std::numeric_limits<float>::quiet_NaN();

    std::vector<float> bad (16, std::numeric_limits<float>::quiet_NaN());

    ModulationEngine engine;
    engine.prepare (testSampleRate, testBlockSize);
    engine.setState (state);
    engine.process (16, 120.0, 0.0, false, bad.data());

    check (std::isfinite (engine.getSourceValue (envelopeSourceId)),
           "NaN envelope girisi kaynagi bozmaz");
    check (near (engine.getState().lfos[0].rateHz, 0.5f),
           "NaN LFO hizi varsayilana doner");
}
} // namespace

//==============================================================================
int main()
{
    std::printf ("PhlyMotion ModulationTest — A1 cekirdek dogrulamasi\n");

    testSanitise();
    testWaveforms();
    testSampleHold();
    testTempoSync();
    testFadeIn();
    testEnvelope();
    testRoutes();
    testRouteSmoothingAndRemoval();
    testTransportReset();
    testMacrosAndState();
    testSafety();

    std::printf ("\n%d kontrol, %d basarisiz\n", checkCount, failCount);
    std::printf ("SONUC: %s\n", failCount == 0 ? "GECTI" : "BASARISIZ");

    return failCount == 0 ? 0 : 1;
}
