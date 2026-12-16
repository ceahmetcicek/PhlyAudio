#pragma once

#include <vector>

#include "PresetManager.h"

//==============================================================================
/**
    PhlySynth fabrika presetleri.

    Tümü APVTS değerlerinden üretilir (`PresetManager::buildApvtsState`):
    yalnızca varsayılandan farklı parametreler yazılır, gerisi Init
    değerlerinde kalır. İlk preset "Init"tir (marka standardı).

    Kategoriler (liste sırası):
      - Analog Core: Triple Saw, Sub Bass, Dual Filter Pad, Notch Motion
      - Klasikler : Warm Saw, Detuned Wide, Pluck, Acid, Pad, Bass, Soft Keys
      - Bass      : Deep Sub, Reese, Rubber, Growl, Pick, Wobble
      - Lead      : Saw, Square, Octave, Portamento, Screamer, Whistle,
                    Pulse, Hard
      - Pad       : Warm, Glass, String, Choir, Drone, Shimmer, Dark, Motion
      - Keys      : Bell, Organ, Clav, Electric, Toy Piano, Music Box
      - Pluck     : Kalimba, Marimba, Harp, Muted, Ping
      - Brass     : Stab, Horn Section, Fanfare, Soft Brass
      - FX        : Riser, Siren, Laser Zap, Wind Noise, Alarm, Impact Drop,
                    Noise Sweep, Radio Static
      - Sequence  : Pulse Sequence, Bubble Seq, Pulse Steps, Octave Runner,
                    Seq Bass, Glass Steps
*/
std::vector<phly::core::PresetManager::Factory>
    createSynthFactoryPresets (juce::AudioProcessorValueTreeState& state);
