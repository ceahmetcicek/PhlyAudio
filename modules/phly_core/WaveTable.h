#pragma once

#include <array>
#include <cmath>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

//==============================================================================
/**
    PhlyWave'in wavetable çekirdeği (v0.1).

    Neden mipmap'li tablo?
      Tek bir testere tablosu yüksek notalarda Nyquist'i aşan harmonikler
      üretir (metalik aliasing). Bu yüzden her kare, oktav başına bir "mip"
      olacak şekilde band-limitli saklanır: hangi notada çalınırsa çalınsın
      yalnızca Nyquist'in altındaki harmonikler okunur.

    Yapı:
      - 8 kare (frame): Sine -> Triangle -> Saw -> Square -> Hollow ->
        Vocal -> Metallic -> Glass. `position` parametresi bu zincirde
        yumuşakça gezer (kareler arası çapraz geçiş).
      - Her kare için 11 seviye: 512, 256, ... 1 harmonik.
      - Tablo boyu 2048; lineer interpolasyon; seviye, frekansa göre seçilir.

    Banka süreçte tekildir (static): tüm plugin örnekleri ve sesler aynı
    tabloları paylaşır; ~0.7 MB.
*/
namespace phly::wave_dsp
{
//==============================================================================
class WavetableBank
{
public:
    static constexpr int tableSize = 2048;
    static constexpr int numFrames = 8;
    static constexpr int numLevels = 11;
    static constexpr int baseMaxHarmonic = 512;

    /** Bankayı (gerekirse ilk çağrıda kurar) döndürür. */
    static const WavetableBank& getInstance();

    /** Kare adları — arayüz ve testler aynı kaynaktan okur. */
    static juce::StringArray getFrameNames();

    /** Tek örnek okur. phase: 0…1; level: 0…numLevels-1. */
    float sampleFrame (int frame, int level, float phase) const noexcept
    {
        const auto& table = tables[(size_t) juce::jlimit (0, numFrames - 1, frame)]
                                   [(size_t) juce::jlimit (0, numLevels - 1, level)];

        const auto x = juce::jlimit (0.0f, (float) (tableSize - 1), phase * (float) tableSize);
        const auto index = (int) x;
        const auto fraction = x - (float) index;

        const auto a = table[(size_t) index];
        const auto b = table[(size_t) index + 1];
        return a + (b - a) * fraction;
    }

    /** Verilen frekans/örnekleme oranı için güvenli mip seviyesi. */
    static int levelForFrequency (double frequencyHz, double sampleRate) noexcept
    {
        const auto required = (0.45 * sampleRate) / juce::jmax (1.0, frequencyHz);

        int level = 0;
        int maxHarmonic = baseMaxHarmonic;

        while (level < numLevels - 1 && (double) maxHarmonic > required)
        {
            maxHarmonic /= 2;
            ++level;
        }

        return level;
    }

private:
    //==========================================================================
    using Table = std::array<float, tableSize + 2>; // +2: sarmal örnek + interpolasyon

    WavetableBank();

    /** Kareyi tüm seviyelerde üretir (her seviye 0.9 tepeye normalize edilir). */
    void buildFrame (int frame);

    /** Kare + harmonik numarası için genlik (0 = harmonik yok). */
    static double harmonicAmplitude (int frame, int harmonic) noexcept;

    std::array<std::array<Table, numLevels>, numFrames> tables {};

    JUCE_DECLARE_NON_COPYABLE (WavetableBank)
};

//==============================================================================
/**
    Tek bir wavetable osilatörü.

    - Faz [0,1) aralığında kalır; örnek başına frekans değişimi desteklenir
      (glide / LFO / pitch bend).
    - `position` 20 ms yumuşatılır: kare değişimi tık yapmaz.
    - Mip seviyesi yalnızca frekans anlamlı biçimde değişince yeniden
      hesaplanır (ses iş parçacığında maliyet düşük kalır).
*/
class WavetableOscillator
{
public:
    void setSampleRate (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
        position.reset (sampleRate, smoothingSeconds);
        frequencyInitialised = false; // yeni oranda artis yeniden hesaplanmali
        setFrequency (frequency);
    }

    void reset (double startPhase = 0.0) noexcept
    {
        phase = startPhase - std::floor (startPhase);
    }

    void setFrequency (double newFrequencyHz) noexcept
    {
        const auto maxFrequency = 0.45 * sampleRate;
        const auto clamped = juce::jlimit (0.01, maxFrequency, newFrequencyHz);

        // Seviye yalnızca anlamlı değişimde yeniden hesaplanır. İlk atama her
        // zaman uygulanır: aksi hâlde frekans varsayılana (440 Hz) yakın bir
        // notada artış 0 kalır ve osilatör susar.
        if (! frequencyInitialised
            || std::abs (clamped - frequency) > frequency * 0.002)
        {
            frequencyInitialised = true;
            frequency = clamped;
            increment = frequency / sampleRate;
            level = WavetableBank::levelForFrequency (frequency, sampleRate);
        }
    }

    void setPosition (float position01) noexcept
    {
        position.setTargetValue (juce::jlimit (0.0f, 1.0f, position01));
    }

    float getNextSample() noexcept
    {
        const auto& bank = WavetableBank::getInstance();

        const auto p = position.getNextValue();
        const auto scaled = p * (float) (WavetableBank::numFrames - 1);
        const auto frameA = juce::jmin ((int) scaled, WavetableBank::numFrames - 1);
        const auto frameB = juce::jmin (frameA + 1, WavetableBank::numFrames - 1);
        const auto mix = scaled - (float) frameA;

        const auto t = (float) phase;
        const auto a = bank.sampleFrame (frameA, level, t);
        const auto b = bank.sampleFrame (frameB, level, t);
        const auto value = a + (b - a) * mix;

        phase += increment;

        if (phase >= 1.0)
            phase -= std::floor (phase);

        return value;
    }

private:
    static constexpr double smoothingSeconds = 0.02;

    double phase = 0.0;
    double increment = 0.0;
    double frequency = 440.0;
    double sampleRate = 44100.0;
    int level = 0;
    bool frequencyInitialised = false;

    juce::SmoothedValue<float> position { 0.0f };
};
} // namespace phly::wave_dsp
