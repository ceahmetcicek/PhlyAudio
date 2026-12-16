#include "WaveTable.h"

namespace phly::wave_dsp
{
//==============================================================================
const WavetableBank& WavetableBank::getInstance()
{
    static const WavetableBank bank;
    return bank;
}

juce::StringArray WavetableBank::getFrameNames()
{
    return { "Sine", "Triangle", "Saw", "Square",
             "Hollow", "Vocal", "Metallic", "Glass" };
}

WavetableBank::WavetableBank()
{
    for (int frame = 0; frame < numFrames; ++frame)
        buildFrame (frame);
}

double WavetableBank::harmonicAmplitude (int frame, int harmonic) noexcept
{
    if (harmonic <= 0)
        return 0.0;

    const auto h = (double) harmonic;
    const auto odd = (harmonic % 2) == 1;

    switch (frame)
    {
        case 0: // Sine
            return harmonic == 1 ? 1.0 : 0.0;

        case 1: // Triangle: tek harmonikler, 1/n^2, işaret dönüşümlü
            if (! odd)
                return 0.0;
            return (((harmonic - 1) / 2) % 2 == 0 ? 1.0 : -1.0) / (h * h);

        case 2: // Saw: tüm harmonikler, 1/n
            return (odd ? 1.0 : -1.0) / h;

        case 3: // Square: tek harmonikler, 1/n
            return odd ? 1.0 / h : 0.0;

        case 4: // Hollow: 3. ve 5. harmonik öne çıkar (içi boş tını)
        {
            if (! odd)
                return 0.0;

            const auto boost = harmonic == 3 ? 1.8 : (harmonic == 5 ? 0.9 : 1.0);
            return boost / h;
        }

        case 5: // Vocal: iki formant tepesi (h=3 ve h=8) + ince taban
        {
            const auto f1 = std::exp (-std::pow ((h - 3.0) / 1.2, 2.0));
            const auto f2 = 0.65 * std::exp (-std::pow ((h - 8.0) / 1.8, 2.0));
            return f1 + f2 + 0.12 / h;
        }

        case 6: // Metallic: seyrek, hafif uyumsuz his veren kısmi seri
        {
            static constexpr int partials[] = { 1, 2, 5, 7, 11, 13, 17, 19, 23, 29, 37 };

            for (int partial : partials)
                if (partial == harmonic)
                    return (((harmonic / 2) % 2) == 0 ? 1.0 : -1.0) / std::pow (h, 0.65);

            return 0.0;
        }

        case 7: // Glass: parlak, çan benzeri kısmi seri
        {
            static constexpr int partials[] = { 1, 3, 4, 7, 9, 11, 13, 17 };

            for (int partial : partials)
                if (partial == harmonic)
                    return (((harmonic - 1) / 2) % 2 == 0 ? 1.0 : -1.0) / std::pow (h, 0.8);

            return 0.0;
        }

        default:
            return 0.0;
    }
}

void WavetableBank::buildFrame (int frame)
{
    for (int level = 0; level < numLevels; ++level)
    {
        auto& table = tables[(size_t) frame][(size_t) level];
        table.fill (0.0f);

        const auto maxHarmonic = juce::jmax (1, baseMaxHarmonic >> level);

        // Additive sentez: a_h * sin(2*pi*h*n/N). Seviye düştükçe harmonik
        // sayısı yarıya iner; böylece her oktav için band-limitli tablo olur.
        for (int h = 1; h <= maxHarmonic; ++h)
        {
            const auto amplitude = harmonicAmplitude (frame, h);

            if (std::abs (amplitude) < 1.0e-9)
                continue;

            const auto step = juce::MathConstants<double>::twoPi * (double) h / (double) tableSize;

            for (int n = 0; n < tableSize; ++n)
                table[(size_t) n] += (float) (amplitude * std::sin (step * (double) n));
        }

        // Tepe normalizasyonu: kareler/seviyeler arasında seviye atlaması olmasın.
        float peak = 0.0f;

        for (int n = 0; n < tableSize; ++n)
            peak = juce::jmax (peak, std::abs (table[(size_t) n]));

        if (peak > 0.0f)
        {
            const auto scale = 0.9f / peak;

            for (int n = 0; n < tableSize; ++n)
                table[(size_t) n] *= scale;
        }

        // Sarmal örnek: interpolasyon tablo sonunda güvenli okusun.
        table[(size_t) tableSize] = table[0];
        table[(size_t) tableSize + 1] = table[1];
    }
}
} // namespace phly::wave_dsp
