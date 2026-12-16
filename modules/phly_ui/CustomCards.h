#pragma once

#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "FxRackHost.h"

//==============================================================================
/**
    Özel kart gövdeleri (v0.7).

    Çoğu modülün kartı parametre tanımlarından ÜRETİLİR (knob / toggle /
    seçici). Bazı modüller ise kendi paneline ihtiyaç duyar — ör. EQ8'in 41
    parametresi knob ızgarasına sığmaz; tepki eğrisi + sürüklenebilir
    noktalar gerekir. Bu fonksiyon, böyle bir modül için ortak panelin
    (phly_ui) slot'a bağlı bir örneğini üretir; diğer türlerde nullptr döner
    ve kart her zamanki gibi üretilir.

    Slot köprüsü kalıcı kimlik (uid) üzerinden yazar; panel jestleri
    işlemcinin düzenleme jestine bağlanır (bir sürükleme = bir geri alma
    adımı).
*/
std::unique_ptr<juce::Component> createCustomCardBody (phly::ui::FxRackHost& processor,
                                                       int slotUid,
                                                       const juce::String& typeId);
