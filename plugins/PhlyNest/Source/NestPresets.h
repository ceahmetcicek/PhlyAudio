#pragma once

#include <vector>

#include "PresetManager.h"

//==============================================================================
/**
    PhlyNest fabrika presetleri (v0.8): hazır rack yapıları.

    Her preset bir "RACK" ağacı üretir (bantlar + slotlar + değerler); preset
    yükleme işlemcinin `loadRackPreset` yolundan geçer (tek geri alma adımı,
    20 ms crossfade ile tıksız).

    Kategoriler (liste sırası):
      - Klasikler   : Init (3 Bands), Multiband Glue, Wide Highs/Mono Lows,
                      Tone Shaper
      - Kanal       : Channel Strip, Vocal Chain, Drum Bus, Master Polish,
                      Bass Management, Wide & Air
      - Uzamsal     : Dub Chamber, Tape Echo Rack, Lo-Fi Chain, Radio Voice,
                      Night Drive
      - Bus/master  : EDM Master, Acoustic Glue, Synth Wide, Piano Room,
                      Guitar Bus, Choir Space, Mid/Side Master
*/
std::vector<phly::core::PresetManager::Factory> createNestFactoryPresets();
