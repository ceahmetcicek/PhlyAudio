#pragma once

#include <vector>

#include <juce_dsp/juce_dsp.h>

#include "SpectrumTap.h"

namespace phly::core
{
//==============================================================================
/**
    SpectrumAnalyzer — canlı spektrum (PhlyNest bant şeridi v0.4; PhlyEQ8
    ekranı v0.2). phly_core'dadır: GUI'den bağımsızdır (yalnızca juce_dsp).

    Mesaj iş parçacığında çalışır (editör zamanlayıcısı `update` çağırır):
      1) SpectrumTap'ten yeni örnekleri çeker; son 8192 örneği tutar.
      2) Hann penceresi + FFT (8192 nokta; 48 kHz'de bin ≈ 5.9 Hz — bas
         bölgesi de ayrışır) -> genlik.
      3) Genliği logaritmik eksende (20 Hz – 20 kHz) `numPoints` noktaya
         örnekler: aralığı birden çok bin kapsayan nokta en güçlü bini alır;
         bir binden dar noktalar (bas) komşu binler arasında enterpole edilir.
      4) dBFS'e çevirir + 4.5 dB/oktav eğim (1 kHz'de sıfır): müzik
         görselde düz okunur (analizörlerde yaygın "pembe" dengeleme).
      5) Balistik: yükselişte anında, düşüşte `fallDbPerSecond`.

    Yeni örnek gelmezse (çalma durdu) eğri yavaşça tabana iner.
*/
class SpectrumAnalyzer
{
public:
    static constexpr int fftOrder = 13;               // 8192 nokta
    static constexpr int fftSize = 1 << fftOrder;
    static constexpr int numPoints = 240;             // görsel çözünürlük
    static constexpr float floorDb = -90.0f;          // gösterim tabanı
    static constexpr float tiltDbPerOctave = 4.5f;
    static constexpr float fallDbPerSecond = 48.0f;

    SpectrumAnalyzer();

    /** Yeni örnekleri işler; görüntü değiştiyse true. */
    bool update (SpectrumTap& tap, double sampleRate, float elapsedSeconds);

    /** Nokta i'nin frekansı (Hz; logaritmik eksen). */
    static float frequencyForPoint (int index) noexcept;

    /** Noktaların seviyeleri (dB, eğimli; `floorDb` ... ~0). */
    const std::vector<float>& getLevelsDb() const noexcept { return levelsDb; }

    /** Hiç sinyal görülmedi mi (eğri çizilmesin)? */
    bool isSilent() const noexcept;

private:
    void computeSpectrum (double sampleRate);

    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };

    std::vector<float> history;   // son fftSize örnek (dairesel)
    int historyWrite = 0;
    std::vector<float> fftData;   // 2 x fftSize (JUCE FFT çalışma alanı)
    std::vector<float> pullBuffer;
    std::vector<float> levelsDb;
    std::vector<float> targetDb;
};
} // namespace phly::core
