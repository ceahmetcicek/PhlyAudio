#pragma once

#include <array>
#include <cstdint>

#include <juce_audio_basics/juce_audio_basics.h>

#include "AnalogEnvelope.h"
#include "PhlyFilterDsp.h"
#include "SynthFilterDsp.h"
#include "PhlySynthOsc.h"

namespace phly::core
{
class SynthEngine;

//==============================================================================
/**
    PhlySynth'in tek sesi (nota).

    Her ses kendi osilatör katmanlarını, zarflarını, LFO'larını ve filtresini
    taşır. Unison, aynı sesin içinde 1–4 osilatör katmanı olarak çalışır; bu
    sayede 8 notalık polifoni korunur. Parametreler blok başında bir kez
    okunur; ses içi geçişler örnek başına yumuşatılır (tık yok).
*/
class SynthVoice final : public juce::SynthesiserVoice
{
public:
    /** `voiceIndex`: ses kartı numarası. Analog bir polysynth'te her ses
        kartı biraz farklı akortlanır ve filtresi biraz kayıktır; bu sabit
        sapmalar akorların "geniş ve canlı" duyulmasının asıl sebebidir.
        İndeks, o sapmaların tohumudur (her açılışta aynı). */
    SynthVoice (SynthEngine& engineToUse, int voiceIndex);

    //==========================================================================
    bool canPlaySound (juce::SynthesiserSound*) override;

    void setCurrentPlaybackSampleRate (double newRate) override;

    void startNote (int midiNoteNumber, float velocity,
                    juce::SynthesiserSound*, int currentPitchWheelPosition) override;

    void stopNote (float velocity, bool allowTailOff) override;

    void pitchWheelMoved (int newPitchWheelValue) override;

    void controllerMoved (int controllerNumber, int newControllerValue) override;

    void aftertouchChanged (int newAftertouchValue) override;

    void channelPressureChanged (int newChannelPressureValue) override;

    void renderNextBlock (juce::AudioBuffer<float>& outputBuffer,
                          int startSample, int numSamples) override;

    bool isVoiceActive() const override { return active; }

    //==========================================================================
    // Mono/legato yolu için doğrudan nota yönetimi (SynthEngine kullanır).
    void startNoteManaged (int midiNoteNumber, float velocity, int pitchWheelPosition);

    /** Legato: zarfları yeniden başlatmadan yeni notaya geçer. */
    void changeNoteManaged (int midiNoteNumber, float velocity, int pitchWheelPosition);

    void stopNoteManaged (bool allowTailOff);

    /** Mono yeniden tetiklemede eski sesi kısa ve tıksız söndürür. */
    void fadeOutForRetrigger (float seconds = 0.005f);

    int getMidiNote() const noexcept { return currentMidiNote; }

private:
    //==========================================================================
    /** Filtrenin dört mod çıkışı (LP/HP 24 dB, BP/Notch 12 dB). */
    struct Filter24Outputs
    {
        float lp = 0.0f;
        float hp = 0.0f;
        float bp = 0.0f;
        float notch = 0.0f;
    };

    /** Bir filtrenin bağımsız durumları (LP/HP için 2., BP/Notch için 1. kademe).

        Durum tipi synth'e özel ANALOG çekirdektendir (bkz. SynthFilterDsp.h):
        rezonans yolu yumuşak doyar. Miksaj modülleri (PhlyFilter/PhlyNest)
        doğrusal çekirdeği kullanmaya devam eder. */
    struct Filter24State
    {
        phly::core::synth_filter::Channel stage1;
        phly::core::synth_filter::Channel stage2Lp;
        phly::core::synth_filter::Channel stage2Hp;

        void clear() noexcept
        {
            stage1 = {};
            stage2Lp = {};
            stage2Hp = {};
        }
    };

    /** Tek kutuplu DC engelleyici (5 Hz).

        Dar pulse (%5) dalgasının ortalaması -0.9'dur; bu ofset filtreye ve
        çıkışa girer, headroom yer ve PWM sırasında thump üretir. 5 Hz,
        duyulur bandın çok altında: 20 Hz'de kayıp ~0.1 dB, ton değişmez.
        Katman toplamına, zarf ve filtre öncesi uygulanır; böylece zarf
        kapandığında çıkış tam sıfırdır (kuyruk kalmaz). */
    struct DcBlocker
    {
        float coefficient = 0.999f;
        float lastInput = 0.0f;
        float lastOutput = 0.0f;

        void prepare (double sampleRate) noexcept
        {
            constexpr double cutoffHz = 5.0;
            coefficient = static_cast<float> (
                std::exp (-juce::MathConstants<double>::twoPi * cutoffHz
                          / juce::jmax (1.0, sampleRate)));
        }

        void reset() noexcept
        {
            lastInput = 0.0f;
            lastOutput = 0.0f;
        }

        float process (float x) noexcept
        {
            const auto y = x - lastInput + coefficient * lastOutput;
            lastInput = x;
            lastOutput = y;
            return y;
        }
    };

    /** Bir unison katmanı: osilatörler ve filtre durumları bağımsızdır. */
    struct Layer
    {
        phly::synth_dsp::PolyBlepOscillator osc1, osc2, osc3, subOsc;
        Filter24State filterA, filterBSerial, filterBParallel;
        juce::SmoothedValue<float> gain;
        juce::SmoothedValue<float> detuneCents;

        float driftPhase = 0.0f;
        float driftRate = 0.1f;
        std::uint32_t noiseState = 0x9e3779b9u;
        bool active = false;

        void clearFilters() noexcept
        {
            filterA.clear();
            filterBSerial.clear();
            filterBParallel.clear();
        }
    };

    struct ModSlot
    {
        int source = 0;
        int destination = 0;
        float amount = 0.0f;
    };

    //==========================================================================
    /** Beyaz gürültü (xorshift); deterministik ve hızlı. */
    static float nextNoise (std::uint32_t& state) noexcept;

    /** LFO dalga biçimi (-1…+1). S&H, hold değerini günceller. */
    static float lfoValue (int shape, float phase, float& hold, bool wrapped) noexcept;

    /** 24 dB filtreyi işler; dört modun çıkışını birlikte üretir. */
    static Filter24Outputs processFilter24 (float input, Filter24State& state,
                                            const phly::filter_dsp::Coefficients& coefficients,
                                            float nonlinearity) noexcept;

    /** Dört mod çıkışını yumuşatılmış mod değerine göre harmanlar. */
    static float blendModes (const Filter24Outputs& outputs, float mode) noexcept;

    /** Unison katmanının merkezden sapması (cent). */
    static float unisonDetune (int layerIndex, int count, float spreadCents) noexcept;

    /** Unison katmanının stereo konumu (-1 sol … +1 sağ). */
    static float unisonPanPosition (int layerIndex, int count) noexcept;

    /** Bir katmanı nota başlangıcı için hazırlar. */
    void initialiseLayer (int layerIndex);

    /** Blok başında unison sayısı / detune hedeflerini günceller. */
    void updateLayerTargets();

    /** Mod matrisi slotlarını parametrelerden okur. */
    void updateModSlots();

    /** Mod kaynağının o anki değeri (-1…+1; zarflar/velocity 0…1). */
    float modSourceValue (int source, float lfo1, float lfo2,
                          float ampEnvValue, float filterEnvValue, float modEnvValue) const noexcept;

    /** Filtre durumlarını sıfırlar (nota başlangıcı / sert kesme). */
    void clearFilterState() noexcept;

    //==========================================================================
    SynthEngine& engine;

    std::array<Layer, 4> layers;
    std::array<DcBlocker, 4> dcBlockers;

    // Analog zarflar (üstel kademeler); API juce::ADSR ile aynı.
    AnalogEnvelope ampEnv, filterEnv, modEnv;

    juce::SmoothedValue<float> level1, level2, level3, subLevel, noiseLevel;
    juce::SmoothedValue<float> pulseWidth1, pulseWidth2, pulseWidth3;
    juce::SmoothedValue<float> cutoffSmoothed, cutoffBSmoothed;
    juce::SmoothedValue<float> resonanceA01, resonanceB01;
    juce::SmoothedValue<float> modeSmoothed, modeBSmoothed;
    // Ses kartı toleransı (sabit, ses başına): akort sapması (cent) ve
    // filtre kesim sapması (oran). Küçük bir taban her zaman vardır;
    // DRIFT knob'u bunu büyütür.
    float voiceTuningCents = 0.0f;
    float voiceCutoffRatio = 1.0f;

    // Ses başına sabit stereo konumu (-1…+1): akorlar stereo yayılımla
    // açıldığında sesler üst üste binmesin diye indeksten türetilir.
    float voicePanOffset = 0.0f;

    // Stereo yayılım miktarı (0…1); ses içi geçiş yumuşatılır (tık yok).
    juce::SmoothedValue<float> spreadSmoothed;

    // Klavye takibi: nota başına sabit kesim çarpanı (nota başlangıcında
    // hesaplanır; nota boyunca değişmez).
    float keyTrackRatio = 1.0f;

    // Velocity -> kesim çarpanı (nota başında hesaplanır).
    float velocityCutoffRatio = 1.0f;

    juce::SmoothedValue<float> filterEnvAmountSmoothed, filterBEnvAmountSmoothed;
    juce::SmoothedValue<float> filterBOnSmoothed, filterRoutingSmoothed, filterDriveSmoothed;
    juce::SmoothedValue<float> lfoToCutoffSmoothed, lfoToPitchSmoothed;

    std::array<ModSlot, 8> modSlots;

    double glideCurrent = 440.0;
    double glideTarget  = 440.0;

    int currentMidiNote = -1;
    int pitchWheelValue = 8192;

    float velocity01 = 0.0f;
    float velocityGain = 1.0f;
    float pitchBendSemitones = 0.0f;

    float lfo1Phase = 0.0f;
    float lfo2Phase = 0.0f;
    float lfo1Hold = 0.0f;
    float lfo2Hold = 0.0f;
    float lfo2FadeProgress = 1.0f;

    float modWheel01 = 0.0f;
    float aftertouch01 = 0.0f;

    float monoFadeGain = 1.0f;
    float monoFadeStep = 0.0f;
    bool monoFading = false;

    int lastUnisonCount = 1;
    bool active = false;

    /** Ses başına temel kazanç: çok sesli toplamda soft limit devreye girer. */
    static constexpr float voiceGain = 0.35f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthVoice)
};
} // namespace phly::core
