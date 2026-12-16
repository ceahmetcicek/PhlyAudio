#include "SpectrumAnalyzer.h"

#include <cmath>

namespace phly::core
{
namespace
{
    constexpr float lowHz  = 20.0f;
    constexpr float highHz = 20000.0f;
}

//==============================================================================
SpectrumAnalyzer::SpectrumAnalyzer()
    : history ((size_t) fftSize, 0.0f),
      fftData ((size_t) fftSize * 2, 0.0f),
      pullBuffer ((size_t) SpectrumTap::capacity, 0.0f),
      levelsDb ((size_t) numPoints, floorDb),
      targetDb ((size_t) numPoints, floorDb)
{
}

float SpectrumAnalyzer::frequencyForPoint (int index) noexcept
{
    const auto t = (float) index / (float) (numPoints - 1);
    return lowHz * std::pow (highHz / lowHz, t);
}

bool SpectrumAnalyzer::isSilent() const noexcept
{
    for (const auto level : levelsDb)
        if (level > floorDb + 0.5f)
            return false;

    return true;
}

//==============================================================================
bool SpectrumAnalyzer::update (SpectrumTap& tap, double sampleRate, float elapsedSeconds)
{
    // 1) Yeni örnekler: dairesel geçmişe yaz (yalnızca son fftSize önemli).
    const int received = tap.pull (pullBuffer.data(), (int) pullBuffer.size());

    for (int i = juce::jmax (0, received - fftSize); i < received; ++i)
    {
        history[(size_t) historyWrite] = pullBuffer[(size_t) i];
        historyWrite = (historyWrite + 1) % fftSize;
    }

    if (received > 0 && sampleRate > 0.0)
        computeSpectrum (sampleRate);
    else
        std::fill (targetDb.begin(), targetDb.end(), floorDb); // çalma durdu: tabana in

    // 5) Balistik.
    const auto fall = fallDbPerSecond * elapsedSeconds;
    bool changed = false;

    for (int p = 0; p < numPoints; ++p)
    {
        auto& level = levelsDb[(size_t) p];
        const auto next = juce::jmax (targetDb[(size_t) p], level - fall);

        if (std::abs (next - level) > 0.05f)
        {
            level = next;
            changed = true;
        }
    }

    return changed;
}

//==============================================================================
void SpectrumAnalyzer::computeSpectrum (double sampleRate)
{
    // 2) Pencere + FFT: geçmiş, en eski örnekten başlayarak sıralanır.
    for (int i = 0; i < fftSize; ++i)
        fftData[(size_t) i] = history[(size_t) ((historyWrite + i) % fftSize)];

    std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);

    window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
    fft.performFrequencyOnlyForwardTransform (fftData.data(), true);

    // Genlik ölçeği: tam ölçekli sinüs ~0 dBFS. JUCE pencereyi varsayılan
    // olarak normalize eder (bakım kazancı 1): tepe bin = A x N / 2.
    const auto amplitudeScale = 2.0f / (float) fftSize;
    const auto binHz = (float) sampleRate / (float) fftSize;
    const int maxBin = fftSize / 2;

    // 3–4) Logaritmik noktalar: her nokta kendi aralığındaki en güçlü bin.
    for (int p = 0; p < numPoints; ++p)
    {
        const auto centre = frequencyForPoint (p);
        const auto halfStep = std::pow (highHz / lowHz, 0.5f / (float) (numPoints - 1));

        const auto lowBin  = centre / halfStep / binHz;
        const auto highBin = centre * halfStep / binHz;

        float magnitude = 0.0f;

        if (highBin - lowBin < 1.0f)
        {
            // Nokta bir binden dar (bas bölgesi): komşu binler arası doğrusal
            // enterpolasyon — basamaklı görüntü yerine pürüzsüz eğri.
            const auto exact = juce::jlimit (1.0f, (float) (maxBin - 1), centre / binHz);
            const int below = (int) exact;
            const auto fraction = exact - (float) below;
            magnitude = fftData[(size_t) below] + (fftData[(size_t) below + 1] - fftData[(size_t) below]) * fraction;
        }
        else
        {
            const int firstBin = juce::jlimit (1, maxBin, (int) std::floor (lowBin));
            const int lastBin  = juce::jlimit (firstBin, maxBin, (int) std::ceil (highBin));

            for (int bin = firstBin; bin <= lastBin; ++bin)
                magnitude = juce::jmax (magnitude, fftData[(size_t) bin]);
        }

        // Eğim (tilt) GÜRÜLTÜ TABANINA uygulanmamalı: dönüşüm tabanı gösterim
        // tabanının çok altında tutulur, eğim eklenir, sonra gösterim tabanına
        // kırpılır. Aksi hâlde sessizlikte bile 1 kHz üstü yükselir (20 kHz'de
        // -90 + 19.4 = -70.6 dB) ve ekranda yukarı tırmanan bir çizgi görünür.
        constexpr float conversionFloorDb = -240.0f;

        const auto db = juce::Decibels::gainToDecibels (magnitude * amplitudeScale, conversionFloorDb)
                        + tiltDbPerOctave * std::log2 (centre / 1000.0f);

        targetDb[(size_t) p] = juce::jmax (floorDb, db);
    }
}
} // namespace phly::core
