#pragma once

#include <vector>

#include "PresetManager.h"

//==============================================================================
/**
    PhlyWave fabrika presetleri.

    Tümü APVTS değerlerinden üretilir (`PresetManager::buildApvtsState`):
    yalnızca varsayılandan farklı parametreler yazılır, gerisi Init
    değerlerinde kalır. İlk preset "Init"tir (marka standardı).

    Kategoriler (24 preset):
      - Pad   : Wavetable Pad, Metal Pad, Hollow Poly, Evolving Glass,
                Choir Cloud, Frozen Lake
      - Keys  : Glass Keys, Bell Toy, Tine Piano, Wave Organ
      - Bass  : Morph Bass, Square Sub, Digital Growl, Sub Pulse
      - Lead  : Vocal Lead, Formant Lead, Saw Stack
      - Pluck : Digital Pluck, Kalimba, Glass Harp
      - FX    : Noise Sweep, Riser, Deep Space
*/
std::vector<phly::core::PresetManager::Factory>
    createWaveFactoryPresets (juce::AudioProcessorValueTreeState& state);
