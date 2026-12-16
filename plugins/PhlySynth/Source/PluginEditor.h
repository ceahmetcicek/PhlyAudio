#pragma once

#include <array>
#include <complex>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "FxChainWidgets.h"
#include "PhlyEditorBase.h"
#include "PhlyKnob.h"
#include "SpectrumTap.h"

class PhlySynthProcessor;

//==============================================================================
/**
    PhlySynth'in görsel arayüzü (v0.2 geliştirme).

    Tasarım: "Carbon & Ember" — geniş, canlı bir çıkış osiloskobu (ana sahne),
    altında üç kontrol sütunu, en altta ekran klavyesi.

      Sol     : OSC 1/2/3 + SUB + NOISE
      Orta    : FILTER A/B + AMP ENV + FILTER ENV
      Sağ     : LFO + OUT + ses bilgisi
      Alt     : 5 oktavlık MIDI klavyesi (standalone test için)

    Knob'lar parametre tanımlarından üretilir; değer biçimleri tek kaynaktan
    (`SynthEngine::getParamType`) gelir.
*/
class PhlySynthEditor final : public phly::ui::PhlyEditorBase,
                              public juce::DragAndDropContainer
{
public:
    explicit PhlySynthEditor (PhlySynthProcessor& processorToControl);
    ~PhlySynthEditor() override;

private:
    //==========================================================================
    /** Canlı çıkış osiloskobu: SpectrumTap'i 30 Hz'de boşaltır, dalga çizer. */
    class ScopeDisplay final : public juce::Component,
                               private juce::Timer
    {
    public:
        explicit ScopeDisplay (phly::core::SpectrumTap& tapToRead);

        void paint (juce::Graphics& g) override;

    private:
        void timerCallback() override;

        phly::core::SpectrumTap& tap;
        std::vector<float> scratch;
        std::vector<float> history;

        static constexpr int historySize = 4096;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScopeDisplay)
    };

    //==========================================================================
    /** Tek seçim parametresini bir dizi düğmeyle temsil eder (radio gibi). */
    class ChoiceRow final : public juce::Component
    {
    public:
        ChoiceRow (juce::AudioProcessorValueTreeState& state,
                   const juce::String& paramId, juce::StringArray labels);

        void resized() override;

    private:
        void updateButtons (float value);

        juce::OwnedArray<juce::TextButton> buttons;
        juce::ParameterAttachment attachment;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChoiceRow)
    };

    //==========================================================================
    /** Sol tık normal, sağ tık menü açan düğme. (`juce::TextButton`'ın sağ
        tık geri çağrısı yoktur; RANDOM/VARY'nin kapsam menüsü için gerekli.) */
    class MenuButton final : public juce::TextButton
    {
    public:
        using juce::TextButton::TextButton;

        std::function<void()> onPopupMenu;

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu() && onPopupMenu != nullptr)
            {
                onPopupMenu();
                return;
            }

            juce::TextButton::mouseDown (e);
        }
    };

    //==========================================================================
    /** Filtre tepki eğrisi: iki filtrenin BİRLİKTE ne yaptığını gösterir.

        Seri bağlamada tepkiler çarpılır, paralelde toplanır (karmaşık
        sayılarla, yani faz da hesaba katılır). Kullanıcı knob'ları
        çevirirken bandın gerçekten nerede olduğunu görür — özellikle
        iki filtre ve dört mod varken kulakla tahmin zor. */
    class FilterCurveDisplay final : public juce::Component,
                                     private juce::Timer
    {
    public:
        explicit FilterCurveDisplay (juce::AudioProcessorValueTreeState& stateToRead);

        void paint (juce::Graphics& g) override;

    private:
        void timerCallback() override;

        /** Tek filtrenin (12/24 dB) karmaşık tepkisi. */
        static std::complex<float> response (float frequency, float cutoff, float resonance01,
                                             int mode, double sampleRate);

        juce::AudioProcessorValueTreeState& state;
        std::array<float, 10> lastValues {};

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilterCurveDisplay)
    };

    //==========================================================================
    /** Arp nota göstergesi (basit piano roll): son 64 adım, perde = dikey,
        zaman = yatay. Motordan yalnızca OKUR (yarış zararsızdır). */
    class ArpStepDisplay final : public juce::Component
    {
    public:
        explicit ArpStepDisplay (PhlySynthProcessor& processorToRead);

        void paint (juce::Graphics& g) override;

    private:
        PhlySynthProcessor& processor;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ArpStepDisplay)
    };

    //==========================================================================
    /** Step sequencer: 16 adım (2 x 8). Dikey sürükle = yarım ton, alttaki
        düğme = adımı aç/kapat. Değerler APVTS'te; bu bileşen yalnızca bağlar. */
    class SeqGrid final : public juce::Component
    {
    public:
        explicit SeqGrid (juce::AudioProcessorValueTreeState& state);

        void resized() override;

    private:
        struct Step
        {
            juce::Slider note;
            juce::TextButton on;
            std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> noteAttachment;
            std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAttachment;
        };

        std::array<Step, 16> steps;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SeqGrid)
    };

    //==========================================================================
    /** Kompakt seçim kutusu: mod matrisi gibi uzun listeler için. */
    class ComboRow final : public juce::Component
    {
    public:
        ComboRow (juce::AudioProcessorValueTreeState& state,
                  const juce::String& paramId, juce::StringArray labels);

        void resized() override;

        juce::ComboBox combo;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };

    //==========================================================================
    /** Bir knob + parametre bağlantısı + yerleşim/etiket bilgisi. */
    struct KnobSlot
    {
        juce::String paramId;
        juce::String label;
        PhlyKnob knob;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        juce::Rectangle<int> bounds;
        int page = 0;
    };

    KnobSlot& addKnob (const juce::String& paramId, const juce::String& label,
                       juce::Component* page = nullptr);
    KnobSlot& knobFor (const juce::String& paramId);
    void placeKnob (const juce::String& paramId, int centreX, int top, int size);
    void setActivePage (int page);

    //==========================================================================
    void paintContent (juce::Graphics& g) override;
    void layoutContent() override;
    void timerTick() override;

    /** PhlySynth'in arayüz ölçeği KENDİNE AİTTİR: burada %150 demek diğer
        PhlyAudio pencerelerini değiştirmez (bkz. ayar düğmesi). */
    juce::String uiScaleKeyName() const override { return "uiScale.PhlySynth"; }

    //==========================================================================
    /** Ayar menüsü: arayüz boyutu (ileride başka tercihler de buraya). */
    void showSettingsMenu();

    //==========================================================================
    /** Fikir üreteci: yeni patch (`randomize`) veya mevcut dokunun sapması. */
    void randomizePatch (bool vary);

    /** RANDOM/VARY sağ tık: hangi bölümler rastgelelensin. */
    void showRandomScopeMenu();

    /** Knob sağ tık menüsü: değer girişi + Random/Vary'den çıkarma. */
    void showKnobMenu (const juce::String& paramId);

    /** FX sekmesi: palet + zincir kartları (ortak phly_ui bileşenleri). */
    void rebuildFxCards();

    /** Sürükleme bağlamında silme/ekleme: bir sonraki olay turunda kur. */
    void requestFxRebuild();

    void drawSection (juce::Graphics& g, juce::Rectangle<int> bounds,
                      const juce::String& title) const;
    void drawKnobLabels (juce::Graphics& g) const;

    //==========================================================================
    PhlySynthProcessor& processor;

    std::vector<std::unique_ptr<KnobSlot>> knobSlots;

    std::unique_ptr<ChoiceRow> osc1Wave;
    std::unique_ptr<ChoiceRow> osc2Wave;
    std::unique_ptr<ChoiceRow> osc3Wave;
    std::unique_ptr<ChoiceRow> subWave;
    std::unique_ptr<ChoiceRow> subOctave;
    std::unique_ptr<ChoiceRow> filterMode;
    std::unique_ptr<ChoiceRow> filterBOn;
    std::unique_ptr<ChoiceRow> filterBMode;
    std::unique_ptr<ChoiceRow> filterRouting;
    std::unique_ptr<ChoiceRow> lfoWave;
    std::unique_ptr<ChoiceRow> lfoSync;
    std::unique_ptr<ChoiceRow> lfoPolarity;
    std::unique_ptr<ComboRow> lfoDivision;
    std::unique_ptr<ChoiceRow> lfo2Sync;
    std::unique_ptr<ChoiceRow> lfo2Polarity;
    std::unique_ptr<ComboRow> lfo2Division;

    std::unique_ptr<ChoiceRow> lfo2Wave;
    std::unique_ptr<ChoiceRow> lfo2Retrigger;
    std::unique_ptr<ChoiceRow> unisonCount;
    std::unique_ptr<ChoiceRow> voiceMode;
    std::unique_ptr<ChoiceRow> syncOsc2;
    std::unique_ptr<ChoiceRow> syncOsc3;

    std::array<std::unique_ptr<ComboRow>, 8> modSourceBoxes;
    std::array<std::unique_ptr<ComboRow>, 8> modDestBoxes;

    juce::Component synthPage;
    juce::Component modPage;
    juce::Component arpPage;
    juce::Component fxPage;
    juce::TextButton synthTab { "SYNTH" };
    juce::TextButton modTab { "MOD" };
    juce::TextButton arpTab { "ARP" };
    juce::TextButton fxTab { "FX" };
    juce::TextButton settingsButton { juce::String::charToString ((juce::juce_wchar) 0x2699) }; // dişli
    MenuButton randomButton { "RANDOM" };

    /** VARY sapma genişliği: sürüklenebilir küçük değer kutusu (%5…%100).
        Ses parametresi olmadığı için knob/APVTS değil; marka satırında
        yer kısıtlı olduğundan kompakt bir kutu. */
    class VaryAmountBox final : public juce::Component,
                                public juce::SettableTooltipClient
    {
    public:
        explicit VaryAmountBox (PhlySynthProcessor& processorToEdit);

        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseDoubleClick (const juce::MouseEvent& e) override;

    private:
        PhlySynthProcessor& processor;
        float dragStartAmount = 0.5f;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VaryAmountBox)
    };

    std::unique_ptr<VaryAmountBox> varyAmountBox;
    MenuButton varyButton { "VARY" };

    //--- ARP sekmesi ---------------------------------------------------------
    std::unique_ptr<ChoiceRow> arpOn;
    std::unique_ptr<ChoiceRow> arpMode;
    std::unique_ptr<ChoiceRow> arpRate;
    std::unique_ptr<ChoiceRow> arpOctaves;
    std::unique_ptr<ChoiceRow> arpHold;
    std::unique_ptr<ArpStepDisplay> arpSteps;
    std::unique_ptr<SeqGrid> seqGrid;
    std::unique_ptr<ChoiceRow> seqOn;
    std::unique_ptr<FilterCurveDisplay> filterCurve;

    //--- FX sekmesi ----------------------------------------------------------
    juce::OwnedArray<ModulePaletteChip> paletteChips;
    juce::OwnedArray<ModuleCard> fxCards;
    RackChainArea fxChainArea;
    juce::Viewport fxViewport;

    int lastFxVersion = -1;

    /** Dışlama listesinin son imzası: proje yüklemesi editörü bilgilendirmez,
        rozetler zamanlayıcıda bu karşılaştırmayla tazelenir. */
    juce::String lastRandomSig;
    bool fxScrollToEndPending = false;

    ScopeDisplay scope;
    juce::MidiKeyboardComponent keyboard;

    int activePage = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlySynthEditor)
};
