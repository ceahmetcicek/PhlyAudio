#pragma once

#include <cmath>

#include <juce_core/juce_core.h>

#include "PhlyFilterDsp.h"

//==============================================================================
/**
    PhlySynth'in analog karakterli filtresi (v0.5).

    Neden ayrı bir başlık?
      `phly::filter_dsp` bir MİKSAJ aracının filtresidir: tam doğrusal, şeffaf,
      ölçülebilir. PhlyFilter ve PhlyNest bunu kullanır ve böyle kalmalıdır.
      Enstrüman filtresi ise başka bir iş yapar: ANALOG DEVRE gibi davranmalı —
      rezonans tepesi kendi kendini sınırlamalı, yüksek seviyede sıkışmalı,
      sürüldükçe karakter kazanmalıdır. Bu yüzden synth kendi filtresini
      kullanır; miksaj modülleri etkilenmez.

    Fark tek bir yerde: rezonans yolu (bant-geçiren durum değişkeni) yumuşak
    doyuma girer.

      - Küçük sinyalde doyum eğrisi neredeyse DOĞRUSALDIR: sessiz çalarken
        filtre eskisi gibi temiz ve ölçülebilir kalır.
      - Durum büyüdükçe (yüksek rezonans, yüksek giriş, drive) eğri bükülür:
        rezonans tepesi patlamak yerine sıkışır, "squelch" hissi çıkar.
      - Doyum ÇİFT YÖNLÜ ve monotondur: katlanma (foldover) yok, kararlılık
        TPT topolojisinden gelir — yüksek rezonansta bile ıslık/patlama yok.

    `nonlinearity = 0` verildiğinde çıkış, doğrusal filtreyle ÖRNEK-ÖRNEK
    aynıdır (regresyon testi bunu doğrular).
*/
namespace phly::core::synth_filter
{
//==============================================================================
/** Tek kanalın durumu (doğrusal çekirdekle aynı alanlar). */
struct Channel
{
    float ic1eq = 0.0f;
    float ic2eq = 0.0f;

    void clear() noexcept { ic1eq = 0.0f; ic2eq = 0.0f; }
};

using Coefficients = phly::filter_dsp::Coefficients;
using Response     = phly::filter_dsp::Response;

//==============================================================================
/** Yumuşak doyum: tanh'ın Padé yaklaşımı (ses iş parçacığı için ucuz).

    |x| <= 3 aralığında tanh'a çok yakındır ve tam 1.0'da doyar; giriş bu
    aralığa kırpılır, böylece eğri her zaman monoton kalır (katlanma yok). */
inline float softSaturate (float x) noexcept
{
    const auto c = juce::jlimit (-3.0f, 3.0f, x);
    return c * (27.0f + c * c) / (27.0f + 9.0f * c * c);
}

//==============================================================================
/** Tek örnek; `nonlinearity` 0 (tamamen doğrusal) … 1 (tam analog karakter). */
inline Response process (float x, Channel& state, const Coefficients& c,
                         float nonlinearity) noexcept
{
    const auto v3 = x - state.ic2eq;
    const auto v1 = c.a1 * state.ic1eq + c.a2 * v3;
    const auto v2 = state.ic2eq + c.a2 * state.ic1eq + c.a3 * v3;

    const auto next1 = 2.0f * v1 - state.ic1eq;

    // Rezonans yolu doyar: tepe kendi kendini sınırlar (analog davranış).
    state.ic1eq = next1 + (softSaturate (next1) - next1) * nonlinearity;
    state.ic2eq = 2.0f * v2 - state.ic2eq;

    const auto high = x - c.k * v1 - v2;
    return { v2, high, v1, v2 + high };
}
} // namespace phly::core::synth_filter
