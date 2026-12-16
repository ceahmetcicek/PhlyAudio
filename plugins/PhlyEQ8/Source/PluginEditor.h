#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "Eq8Panel.h"
#include "PhlyEditorBase.h"
#include "RandomBar.h"

class PhlyEQ8Processor;

//==============================================================================
/**
    PhlyEQ8'in görsel arayüzü (v0.1).

    İskelet: phly::ui::PhlyEditorBase (ölçekleme, film greni, marka başlığı).
    İçerik: phly::ui::Eq8Panel — büyük tepki eğrisi + sürüklenebilir bant
    noktaları + seçili bant satırı + arkada canlı giriş/çıkış spektrumu
    (v0.2). Aynı panel PhlyNest'te EQ8 kartıdır (orada spektrum yok; bant
    şeridi rack spektrumunu gösterir).

    Panel APVTS'e `ApvtsParamAccess` ile bağlanır: bir sürükleme birden çok
    parametreyi değiştirse bile (frekans + kazanç + açma) her parametre için
    tek bir DAW otomasyon jesti açılır ve sürükleme bitince kapanır.
*/
class PhlyEQ8Editor final : public phly::ui::PhlyEditorBase
{
public:
    explicit PhlyEQ8Editor (PhlyEQ8Processor& processorToControl);
    ~PhlyEQ8Editor() override = default;

private:
    void paintContent (juce::Graphics& g) override;
    void layoutContent() override;

    PhlyEQ8Processor& processor;
    phly::ui::Eq8Panel panel;

    /** Fikir ureteci cubugu (sahibi taban sinif). */
    phly::ui::RandomBar* randomBar = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyEQ8Editor)
};
