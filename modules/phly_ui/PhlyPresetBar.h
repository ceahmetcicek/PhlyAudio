#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "PresetManager.h"

namespace phly::ui
{
//==============================================================================
/**
    PhlyPresetBar — marka satırındaki preset çubuğu.

        [◀]  [ Gentle Bus Glue *        ▾ ]  [▶]

    - ◀ / ▶: listede önceki / sonraki preset (fabrika + kullanıcı; sarar).
    - Ada tıkla: menü — fabrika presetleri, kullanıcı presetleri, Save
      (mevcut kullanıcı presetinin üzerine), Save As…, Delete, klasörü aç.
    - "*": yüklenen presetten sonra bir ayar değişti (4 Hz yoklanır).
    - Preset seçili değilse "Default" yazar.

    PresetManager'a bağlıdır (phly_core); preset yükleme, plugin'in kendi
    geri yükleme yolundan geçer (APVTS: tıksız; PhlyNest: tek geri alma adımı).
*/
class PhlyPresetBar final : public juce::Component,
                            public juce::SettableTooltipClient,
                            private juce::Timer
{
public:
    explicit PhlyPresetBar (phly::core::PresetManager& manager);
    ~PhlyPresetBar() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void showMenu();
    void askSaveAs();
    void confirmDelete();
    void refresh();

    juce::Rectangle<int> nameArea() const;

    phly::core::PresetManager& presets;

    juce::TextButton previousButton, nextButton;
    juce::String shownName;
    bool shownModified = false;
    bool hovered = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyPresetBar)
};
} // namespace phly::ui
